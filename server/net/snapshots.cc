#include "server/net/snapshots.h"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "asio/buffer.hpp"
#include "tracy/Tracy.hpp"

#include "common/protocol/clock.h"
#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/net/interest.h"
#include "server/net/shown.h"
#include "server/world/field.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

// Ticks between full snapshots. 1 s.
constexpr int kFullEvery = 20;

}  // namespace

Snapshots::Snapshots(uint32_t seed, Copies& copies, Clients& clients,
                     Sources sources, asio::ip::udp::socket& udp,
                     Metrics& metrics)
    : seed_(seed),
      copies_(copies),
      clients_(clients),
      sources_(sources),
      udp_(udp),
      metrics_(metrics) {}

void Snapshots::Add(uint32_t id, bool changes) {
  // Force a full snapshot, which carries the NPCs and designs.
  ticks_ = 0;
  if (changes) {
    take_changes_.insert(id);
  }
}

void Snapshots::Remove(uint32_t id) {
  remembered_.erase(id);
  take_changes_.erase(id);
  addresses_.erase(id);
}

void Snapshots::Heard(uint32_t id, const protocol::Input& input) {
  Remembered& remembered = remembered_[id];
  remembered.Heard(input.seen());
  for (const uint32_t before : input.seen_before()) {
    remembered.Heard(input.seen() - before);
  }
}

void Snapshots::SetAddress(uint32_t id,
                           const asio::ip::udp::endpoint& address) {
  addresses_[id] = address;
}

void Snapshots::Send() {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  // NPCs go out once per second, and when they turn or stop. Clients keep them
  // in between.
  const bool full = ticks_ == 0;
  ticks_ = (ticks_ + 1) % kFullEvery;
  const protocol::Battle battle = sources_.campus.Shown();
  std::chrono::nanoseconds delta{0};
  Tally tally;
  for (const auto& [id, copy] : copies_.all()) {
    delta += SendCopy(id, copy, full, battle, tally);
  }
  metrics_.ObserveBroadcast(std::chrono::steady_clock::now() - start, delta);
  metrics_.AddPieces(tally.whole, tally.moved, tally.still, tally.held);
}

std::chrono::nanoseconds Snapshots::SendCopy(uint32_t copy_id, const Copy& copy,
                                             bool full,
                                             const protocol::Battle& battle,
                                             Tally& tally) {
  const World& land = copy.world;
  if (land.players().empty()) {
    return {};
  }
  ZoneScoped;
  // Serialized and hashed once per tick, shared by all clients.
  Units units;
  std::map<uint32_t, std::pair<protocol::Npc, std::string>> npcs;
  std::string blights;
  // Invisible game masters, filtered out for other players.
  absl::flat_hash_set<uint64_t> unseen;
  field_cells_.clear();
  units.reserve(land.players().size() + land.monsters().size());
  {
    ZoneScopedN("serialize");
    for (const auto& [id, player] : land.players()) {
      if (player.unseen) {
        unseen.insert(id);
      }
      const Membership* member = sources_.guilds.Of(id);
      units.emplace(
          id, Serialize(id, player, member != nullptr ? member->name : ""));
    }
    for (const auto& [id, monster] : land.monsters()) {
      units.emplace(kMonsterKeys + id, Serialize(id, monster));
    }
    // Field units are sent as monsters and share their id space.
    if (const Field* field = land.battlefield().field(); field != nullptr) {
      const entt::registry& fighting = field->units();
      fighting.view<const Unit, const Monster, const Side>().each(
          [&](const Unit& unit, const Monster& boss, const Side& side) {
            units.emplace(kMonsterKeys + unit.id,
                          Serialize(unit.id, boss, side.faction));
            field_cells_[CellOf(boss.x, boss.z)].push_back(unit.id);
          });
      fighting.view<const Unit, const Tower, const Side>().each(
          [&](entt::entity entity, const Unit& unit, const Tower& tower,
              const Side& side) {
            protocol::Monster entry =
                ToProtocol(unit.id, tower, fighting.all_of<Razed>(entity));
            entry.set_faction(side.faction);
            units.emplace(
                kMonsterKeys + unit.id,
                Serialize(std::move(entry), {.x = tower.x, .z = tower.z}));
            field_cells_[CellOf(tower.x, tower.z)].push_back(unit.id);
          });
    }
    for (const auto& [id, npc] : land.townsfolk().all()) {
      if (full || npc.news) {
        const protocol::Npc entry = ToProtocol(id, npc);
        npcs.emplace(id, std::pair(entry, Unplaced(entry)));
      }
    }
    if (full) {
      protocol::World grounds;
      for (const Blighted& patch : land.blights().patches()) {
        *grounds.add_blights() = ToProtocol(patch);
      }
      blights = grounds.SerializeAsString();
    }
  }
  const int64_t sent = NowMicros();
  const protocol::Sky sky =
      SkyAt(copy.land, UnixMs(), sources_.game_masters.SkyOf(copy.land));
  std::chrono::nanoseconds delta{0};
  {
    ZoneScopedN("views");
    views_.Fill(land.players(), land.monsters(), copy.npc_cells, field_cells_);
  }
  for (const auto& [cell, view] : views_) {
    const std::vector<const Serialized*> in_view = UnitsIn(view, units);
    for (const uint32_t id : view.here) {
      ZoneScopedN("client");
      if (!clients_.Has(id)) {
        continue;
      }
      std::vector<std::string> ground;
      const Player& player = land.players().at(id);
      // Position offsets within the view fit in 2-byte varints.
      const Position middle = MiddleOf(cell);
      const Origin origin{.x_cm = middle.x.centimetres(),
                          .z_cm = middle.z.centimetres()};
      const bool game_master = sources_.game_masters.Contains(player.name);
      // The view is shared by the cell, so copy it to remove hidden units.
      std::span<const Serialized* const> seen = in_view;
      std::vector<const Serialized*> hiding;
      if (!unseen.empty() && !game_master) {
        hiding = in_view;
        std::erase_if(hiding, [&](const Serialized* other) {
          return other->key() != id && unseen.contains(other->key());
        });
        seen = hiding;
      }
      const auto found = std::chrono::steady_clock::now();
      Chosen chosen = Delta(id, copy_id, seen, player, origin, sent, tally);
      std::vector<Piece>& pieces = chosen.pieces;
      delta += std::chrono::steady_clock::now() - found;
      if (!npcs.empty()) {
        for (const uint32_t npc : view.npcs) {
          if (const auto told = npcs.find(npc); told != npcs.end()) {
            const auto& [entry, bytes] = told->second;
            pieces.push_back(Placed(entry, bytes));
          }
        }
      }
      if (full) {
        if (!blights.empty()) {
          pieces.push_back({.bytes = blights});
        }
        // Piece holds views into ground, so fill it first. windows.h defines
        // near.
        const std::vector<protocol::GroundItem> lying =
            sources_.updates.TakesDrops(id)
                ? std::vector<protocol::GroundItem>()
                : land.bags().Near(id);
        ground.reserve(lying.size() + 1);
        for (const protocol::GroundItem& item : lying) {
          ground.push_back(Unplaced(item));
        }
        if (!player.designs.empty()) {
          protocol::World designs;
          designs.mutable_designs()->insert(player.designs.begin(),
                                            player.designs.end());
          ground.push_back(designs.SerializeAsString());
        }
        for (std::size_t i = 0; i < lying.size(); ++i) {
          pieces.push_back(Placed(lying[i], ground[i]));
        }
        if (ground.size() > lying.size()) {
          pieces.push_back({.bytes = ground.back()});
        }
      }
      protocol::World you = YouIn(id, player, seed_ + Lands()[copy.land].seed,
                                  copy.land, sources_.inputs.acked(id), middle);
      if (game_master) {
        you.mutable_game_master()->set_invisible(player.unseen);
        you.mutable_game_master()->set_invincible(player.invincible);
      }
      you.set_changes(chosen.changes);
      *you.mutable_sky() = sky;
      if (battle.left() > 0) {
        *you.mutable_battle() = battle;
      }
      std::string own = you.SerializeAsString();
      // The own part is repeated in each datagram and counted each time.
      std::size_t world = 0;
      const auto udp = addresses_.find(id);
      if (udp != addresses_.end()) {
        std::vector<std::string> parts;
        {
          ZoneScopedN("split");
          parts = Split(pieces, origin, sent, own.size());
        }
        ZoneScopedN("send");
        // Datagrams keep message boundaries, so there is no length prefix.
        for (std::string& part : parts) {
          const auto bytes =
              std::make_shared<const std::string>(std::move(part));
          world += bytes->size() + own.size();
          SendTo(udp->second, bytes, own);
        }
        metrics_.AddBytesSent(world);
      } else {
        ZoneScopedN("send");
        protocol::World stamp;
        stamp.set_sent(sent);
        std::string bytes = stamp.SerializeAsString();
        for (const Piece& piece : pieces) {
          AppendTo(bytes, piece, origin);
        }
        const auto whole =
            std::make_shared<const std::string>(std::move(bytes));
        world = kHeaderSize + whole->size() + own.size();
        clients_.Send(id, whole, std::move(own));
      }
      metrics_.ObserveWorld(world);
    }
  }
  return delta;
}

Chosen Snapshots::Delta(uint32_t id, uint32_t copy_id,
                        std::span<const Serialized* const> units,
                        const Player& player, Origin origin, int64_t sent,
                        Tally& tally) {
  ZoneScoped;
  Remembered& remembered = remembered_[id];
  remembered.Start(sent, copy_id);
  return Choose(remembered, units, id, player, origin, kBudget,
                take_changes_.contains(id), tally);
}

void Snapshots::SendTo(const asio::ip::udp::endpoint& client,
                       std::shared_ptr<const std::string> part,
                       std::string own) {
  auto tail = std::make_shared<const std::string>(std::move(own));
  const std::array buffers{asio::buffer(*part), asio::buffer(*tail)};
  // The handler owns the buffers until the send completes.
  udp_.async_send_to(buffers, client,
                     [part = std::move(part), tail = std::move(tail)](
                         std::error_code, std::size_t) {});
}

}  // namespace nanommo
