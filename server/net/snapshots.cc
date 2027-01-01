#include "server/net/snapshots.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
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

// nullopt for an open land.
std::optional<protocol::Dungeon> DungeonOf(const Copy& copy) {
  std::optional<protocol::Dungeon> dungeon = copy.world.delve().Shown();
  if (copy.left) {
    dungeon = dungeon.value_or(protocol::Dungeon());
    dungeon->set_left(static_cast<uint32_t>(
        std::chrono::ceil<std::chrono::seconds>(*copy.left).count()));
  }
  return dungeon;
}

// Blights of all lands in the copy, as World fields.
std::string BlightsOf(const World& land) {
  protocol::World grounds;
  for (const Blights& blights : land.blights()) {
    for (const Blighted& patch : blights.patches()) {
      *grounds.add_blights() = ToProtocol(patch);
    }
  }
  return grounds.SerializeAsString();
}

// Without the invisible game masters, but for `you`.
std::vector<const Serialized*> Seen(std::span<const Serialized* const> units,
                                    const absl::flat_hash_set<uint64_t>& unseen,
                                    uint32_t you) {
  std::vector<const Serialized*> seen;
  seen.reserve(units.size());
  std::ranges::copy_if(
      units, std::back_inserter(seen), [&](const Serialized* unit) {
        return unit->key() == you || !unseen.contains(unit->key());
      });
  return seen;
}

// Adds the loot and the player's designs. The pieces are views into `bytes`.
void AddGround(std::span<const protocol::GroundItem> lying,
               const Player& player, std::vector<std::string>& bytes,
               std::vector<Piece>& pieces) {
  // A reallocation would move the bytes away from under the pieces.
  bytes.reserve(lying.size() + 1);
  for (const protocol::GroundItem& item : lying) {
    pieces.push_back(Placed(item, bytes.emplace_back(Unplaced(item))));
  }
  if (!player.designs.empty()) {
    protocol::World designs;
    designs.mutable_designs()->insert(player.designs.begin(),
                                      player.designs.end());
    pieces.push_back(
        {.bytes = bytes.emplace_back(designs.SerializeAsString())});
  }
}

}  // namespace

// What the clients of a copy share in a tick, serialized and hashed once.
struct Snapshots::Shared {
  uint32_t copy_id = 0;
  const Copy& copy;
  const protocol::Battle& battle;
  std::optional<protocol::Dungeon> dungeon;
  // Once a second, with all NPCs, the blights, the loot and the designs.
  bool full = false;
  // World.sent in microseconds, and the clock of the sky in milliseconds.
  int64_t sent = 0;
  int64_t clock = 0;
  Units units;
  // The news of this tick, or all of them.
  std::map<uint32_t, std::pair<protocol::Npc, std::string>> npcs;
  std::string blights;
  // Invisible game masters, left out for other players.
  absl::flat_hash_set<uint64_t> unseen;
  // By land, which a joined world has several of.
  std::map<int, protocol::Sky> skies;
};

// The client that a snapshot is for.
struct Snapshots::Viewer {
  uint32_t id = 0;
  const Player& player;
  // Of their cell. Offsets from there to what is in view fit in varints of 2
  // bytes.
  Position middle;
  bool game_master = false;

  Origin origin() const {
    return {.x_cm = middle.x.centimetres(), .z_cm = middle.z.centimetres()};
  }
};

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
  Tally tally;
  for (const auto& [id, copy] : copies_.all()) {
    if (!copy.world.players().empty()) {
      SendCopy(id, copy, full, battle, tally);
    }
  }
  metrics_.ObserveBroadcast(std::chrono::steady_clock::now() - start,
                            tally.choosing);
  metrics_.AddPieces(tally.whole, tally.moved, tally.still, tally.held);
}

void Snapshots::SendCopy(uint32_t copy_id, const Copy& copy, bool full,
                         const protocol::Battle& battle, Tally& tally) {
  ZoneScoped;
  Shared shared = Share(copy_id, copy, full, battle);
  {
    ZoneScopedN("views");
    views_.Fill(copy.world.players(), copy.world.monsters(), copy.npc_cells,
                field_cells_);
  }
  for (const auto& [cell, view] : views_) {
    const std::vector<const Serialized*> units = UnitsIn(view, shared.units);
    for (const uint32_t id : view.here) {
      if (!clients_.Has(id)) {
        continue;
      }
      const Player& player = copy.world.players().at(id);
      SendView({.id = id,
                .player = player,
                .middle = MiddleOf(cell),
                .game_master = sources_.game_masters.Contains(player.name)},
               view, units, shared, tally);
    }
  }
}

Snapshots::Shared Snapshots::Share(uint32_t copy_id, const Copy& copy,
                                   bool full, const protocol::Battle& battle) {
  ZoneScopedN("serialize");
  const World& land = copy.world;
  Shared shared{.copy_id = copy_id,
                .copy = copy,
                .battle = battle,
                .dungeon = DungeonOf(copy),
                .full = full};
  shared.units.reserve(land.players().size() + land.monsters().size());
  for (const auto& [id, player] : land.players()) {
    if (player.unseen) {
      shared.unseen.insert(id);
    }
    const Membership* member = sources_.guilds.Of(id);
    shared.units.emplace(
        id, Serialize(id, player, member != nullptr ? member->name : ""));
  }
  for (const auto& [id, monster] : land.monsters()) {
    shared.units.emplace(kMonsterKeys + id, Serialize(id, monster));
  }
  field_cells_.clear();
  if (const Field* field = land.battlefield().field(); field != nullptr) {
    ShareField(*field, shared.units);
  }
  for (const auto& [id, npc] : land.townsfolk().all()) {
    if (full || npc.news) {
      protocol::Npc entry = ToProtocol(id, npc);
      entry.set_tells_stories(npc.talks && sources_.stories);
      shared.npcs.emplace(id, std::pair(entry, Unplaced(entry)));
    }
  }
  if (full) {
    shared.blights = BlightsOf(land);
  }
  shared.sent = NowMicros();
  shared.clock = UnixMs();
  return shared;
}

void Snapshots::ShareField(const Field& field, Units& units) {
  const entt::registry& fighting = field.units();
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

void Snapshots::SendView(const Viewer& viewer, const View& view,
                         std::span<const Serialized* const> units,
                         Shared& shared, Tally& tally) {
  ZoneScopedN("client");
  // The units are shared by the cell, which takes a copy to leave some out.
  std::vector<const Serialized*> seen;
  if (!shared.unseen.empty() && !viewer.game_master) {
    seen = Seen(units, shared.unseen, viewer.id);
    units = seen;
  }
  Chosen chosen = Delta(viewer, units, shared, tally);
  std::vector<Piece>& pieces = chosen.pieces;
  if (!shared.npcs.empty()) {
    for (const uint32_t id : view.npcs) {
      if (const auto npc = shared.npcs.find(id); npc != shared.npcs.end()) {
        const auto& [entry, bytes] = npc->second;
        pieces.push_back(Placed(entry, bytes));
      }
    }
  }
  if (!shared.blights.empty()) {
    pieces.push_back({.bytes = shared.blights});
  }
  std::vector<std::string> ground;
  if (shared.full) {
    AddGround(sources_.updates.TakesDrops(viewer.id)
                  ? std::vector<protocol::GroundItem>()
                  : shared.copy.world.bags().Near(viewer.id),
              viewer.player, ground, pieces);
  }
  std::string own = OwnPart(viewer, chosen.changes, shared).SerializeAsString();
  const auto udp = addresses_.find(viewer.id);
  metrics_.ObserveWorld(udp != addresses_.end()
                            ? SendDatagrams(udp->second, pieces,
                                            viewer.origin(), shared.sent, own)
                            : SendFramed(viewer.id, pieces, viewer.origin(),
                                         shared.sent, std::move(own)));
}

Chosen Snapshots::Delta(const Viewer& viewer,
                        std::span<const Serialized* const> units,
                        const Shared& shared, Tally& tally) {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  Remembered& remembered = remembered_[viewer.id];
  remembered.Start(shared.sent, shared.copy_id);
  Chosen chosen =
      Choose(remembered, units, viewer.id, viewer.player, viewer.origin(),
             kBudget, take_changes_.contains(viewer.id), tally);
  tally.choosing += std::chrono::steady_clock::now() - start;
  return chosen;
}

protocol::World Snapshots::OwnPart(const Viewer& viewer, bool changes,
                                   Shared& shared) {
  const Player& player = viewer.player;
  const Land& here = Lands()[player.land];
  protocol::World you = YouIn(viewer.id, player, seed_ + here.seed, player.land,
                              sources_.inputs.acked(viewer.id), viewer.middle);
  you.set_joined(here.joined);
  if (viewer.game_master) {
    you.mutable_game_master()->set_invisible(player.unseen);
    you.mutable_game_master()->set_invincible(player.invincible);
  }
  you.set_changes(changes);
  const auto [sky, added] = shared.skies.try_emplace(player.land);
  if (added) {
    sky->second = SkyAt(player.land, shared.clock,
                        sources_.game_masters.SkyOf(player.land));
  }
  *you.mutable_sky() = sky->second;
  if (shared.battle.left() > 0) {
    *you.mutable_battle() = shared.battle;
  }
  if (shared.dungeon) {
    *you.mutable_dungeon() = *shared.dungeon;
  }
  return you;
}

std::size_t Snapshots::SendDatagrams(const asio::ip::udp::endpoint& client,
                                     const std::vector<Piece>& pieces,
                                     Origin origin, int64_t sent,
                                     const std::string& own) {
  std::vector<std::string> parts;
  {
    ZoneScopedN("split");
    parts = Split(pieces, origin, sent, own.size());
  }
  ZoneScopedN("send");
  std::size_t size = 0;
  for (std::string& part : parts) {
    size += part.size() + own.size();
    // The handler owns the buffers until the send completes. Datagrams keep
    // the bounds of a message, which saves the length prefix.
    auto head = std::make_shared<const std::string>(std::move(part));
    auto tail = std::make_shared<const std::string>(own);
    const std::array buffers{asio::buffer(*head), asio::buffer(*tail)};
    udp_.async_send_to(buffers, client,
                       [head = std::move(head), tail = std::move(tail)](
                           std::error_code, std::size_t) {});
  }
  metrics_.AddBytesSent(size);
  return size;
}

std::size_t Snapshots::SendFramed(uint32_t id, const std::vector<Piece>& pieces,
                                  Origin origin, int64_t sent,
                                  std::string own) {
  ZoneScopedN("send");
  protocol::World stamp;
  stamp.set_sent(sent);
  std::string bytes = stamp.SerializeAsString();
  for (const Piece& piece : pieces) {
    AppendTo(bytes, piece, origin);
  }
  const std::size_t size = kHeaderSize + bytes.size() + own.size();
  clients_.Send(id, std::make_shared<const std::string>(std::move(bytes)),
                std::move(own));
  return size;
}

}  // namespace nanommo
