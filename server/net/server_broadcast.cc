#include <algorithm>
#include <array>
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
#include "server/net/server.h"
#include "server/net/shown.h"
#include "server/world/field.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

// Ticks between full snapshots. 1 s.
constexpr int kFullEvery = 20;

}  // namespace

void Server::SendDrops() {
  ZoneScoped;
  const std::map<uint32_t, std::vector<DropChange>> changes =
      copies_.TakeDropChanges();
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto session = sessions_.find(id);
      if (session == sessions_.end() || !take_drops_.contains(id)) {
        continue;
      }
      std::optional<protocol::Drops> news =
          DropNews(copy.world, copy_id, CellOf(player.x, player.z),
                   changes.at(copy_id), told_drops_[id]);
      if (!news) {
        continue;
      }
      protocol::World message;
      *message.mutable_drops() = *std::move(news);
      std::string frame = Frame(message);
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
    }
  }
}

void Server::Broadcast() {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  // NPCs go out once per second, and when they turn or stop. Clients keep them
  // in between.
  const bool full = broadcasts_ == 0;
  broadcasts_ = (broadcasts_ + 1) % kFullEvery;
  protocol::Battle battle;
  const int64_t now = UnixMs() / 1000;
  if (const int64_t left = closes() - now; left > 0) {
    battle.set_left(static_cast<uint32_t>(left));
    if (const int64_t fights = this->fights(); fights != 0) {
      battle.set_lobby(
          static_cast<uint32_t>(std::max<int64_t>(fights - now, 0)));
    }
    const std::map<uint32_t, uint32_t> waiting = copies_.Waiting();
    battle.mutable_waiting()->insert(waiting.begin(), waiting.end());
    battle.mutable_kills()->insert(kills_.begin(), kills_.end());
    if (const Field* field = copies_.field(); field != nullptr) {
      battle.mutable_points()->insert(field->holders().begin(),
                                      field->holders().end());
      battle.mutable_score()->insert(field->score().begin(),
                                     field->score().end());
      const std::map<uint32_t, uint32_t> towers = field->Standing();
      battle.mutable_towers()->insert(towers.begin(), towers.end());
    }
  }
  std::chrono::nanoseconds delta{0};
  Tally tally;
  for (const auto& [id, copy] : copies_.all()) {
    delta += BroadcastCopy(id, copy, full, battle, tally);
  }
  metrics_.ObserveBroadcast(std::chrono::steady_clock::now() - start, delta);
  metrics_.AddPieces(tally.whole, tally.moved, tally.still, tally.held);
}

std::chrono::nanoseconds Server::BroadcastCopy(uint32_t copy_id,
                                               const Copy& copy, bool full,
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
      const auto member = members_.find(id);
      units.emplace(
          id, Serialize(id, player,
                        member != members_.end() ? member->second.name : ""));
    }
    for (const auto& [id, monster] : land.monsters()) {
      units.emplace(kMonsterKeys + id, Serialize(id, monster));
    }
    // Field units are sent as monsters and share their id space.
    if (const Field* field = land.field(); field != nullptr) {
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
    for (const auto& [id, npc] : land.npcs()) {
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
  const protocol::Sky sky = SkyAt(copy.land, UnixMs(), skies_[copy.land]);
  std::chrono::nanoseconds delta{0};
  {
    ZoneScopedN("views");
    views_.Fill(land.players(), land.monsters(), copy.npc_cells, field_cells_);
  }
  for (const auto& [cell, view] : views_) {
    const std::vector<const Serialized*> in_view = UnitsIn(view, units);
    for (const uint32_t id : view.here) {
      ZoneScopedN("client");
      const auto session = sessions_.find(id);
      if (session == sessions_.end()) {
        continue;
      }
      std::vector<std::string> ground;
      const Player& player = land.players().at(id);
      // Position offsets within the view fit in 2-byte varints.
      const Position middle = MiddleOf(cell);
      const Origin origin{.x_cm = middle.x.centimetres(),
                          .z_cm = middle.z.centimetres()};
      const bool game_master = game_masters_.contains(player.name);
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
            take_drops_.contains(id) ? std::vector<protocol::GroundItem>()
                                     : land.GroundNear(id);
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
                                  copy.land, inputs_.acked(id), middle);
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
      const auto udp = udp_clients_.find(id);
      if (udp != udp_clients_.end()) {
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
        session->second->Send(whole, std::move(own));
      }
      metrics_.AddBytesSent(world);
      metrics_.ObserveWorld(world);
    }
  }
  return delta;
}

Chosen Server::Delta(uint32_t id, uint32_t copy_id,
                     std::span<const Serialized* const> units,
                     const Player& player, Origin origin, int64_t sent,
                     Tally& tally) {
  ZoneScoped;
  Remembered& remembered = remembered_[id];
  remembered.Start(sent, copy_id);
  return Choose(remembered, units, id, player, origin, kBudget,
                take_changes_.contains(id), tally);
}

void Server::SendBags() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const uint32_t revision = player.inventory.revision();
      const auto session = sessions_.find(id);
      // Over TCP, since a bag is sent once per change.
      if (session == sessions_.end() || sent_bags_[id] == revision) {
        continue;
      }
      std::string frame = Frame(BagOf(player));
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
      sent_bags_[id] = revision;
    }
  }
}

void Server::SendQuests() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto session = sessions_.find(id);
      const auto sent = sent_quests_.find(id);
      // Revisions restart at 0 on login, so an empty quest list is sent too.
      if (session == sessions_.end() ||
          (sent != sent_quests_.end() &&
           sent->second == player.quests_revision)) {
        continue;
      }
      std::string frame = Frame(QuestsOf(player));
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
      sent_quests_[id] = player.quests_revision;
    }
  }
}

void Server::SendTrades() {
  ZoneScoped;
  // An empty Trade ends the trade on the client.
  for (const uint32_t id : copies_.TakeTradeNews()) {
    const auto session = sessions_.find(id);
    const World* land = WorldOf(id);
    if (session == sessions_.end() || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_trade() = land->TradeOf(id);
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
}

void Server::SendDuels() {
  ZoneScoped;
  // An empty Duel ends the duel on the client.
  for (const uint32_t id : copies_.TakeDuelNews()) {
    const auto session = sessions_.find(id);
    const World* land = WorldOf(id);
    if (session == sessions_.end() || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_duel() = land->DuelOf(id);
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
}

void Server::SendTo(const asio::ip::udp::endpoint& client,
                    std::shared_ptr<const std::string> part, std::string own) {
  auto tail = std::make_shared<const std::string>(std::move(own));
  const std::array buffers{asio::buffer(*part), asio::buffer(*tail)};
  // The handler owns the buffers until the send completes.
  udp_.async_send_to(buffers, client,
                     [part = std::move(part), tail = std::move(tail)](
                         std::error_code, std::size_t) {});
}

}  // namespace nanommo
