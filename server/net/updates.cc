#include "server/net/updates.h"

#include <map>
#include <utility>
#include <vector>

#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/shown.h"
#include "server/world/cells.h"

namespace nanommo {

void Updates::Add(uint32_t id, bool drops, bool harvests) {
  if (drops) {
    take_drops_.insert(id);
  }
  if (harvests) {
    told_harvests_[id].reset();
  }
}

void Updates::Remove(uint32_t id) {
  take_drops_.erase(id);
  told_drops_.erase(id);
  told_harvests_.erase(id);
  sent_bags_.erase(id);
  sent_quests_.erase(id);
}

void Updates::SendEvents(const std::vector<Event>& happened) {
  ZoneScoped;
  std::map<uint32_t, protocol::World> shown;
  for (const Event& event : happened) {
    const std::optional<protocol::Event> for_players = ForPlayers(event);
    const auto copy = copies_.all().find(event.copy);
    if (!for_players || copy == copies_.all().end()) {
      continue;
    }
    const protocol::Event& seen = *for_players;
    const Cell cell = CellOf(event.x, event.z);
    for (const auto& [id, player] : copy->second.world.players()) {
      const bool meant =
          event.kind != Event::Kind::kDeath || id == event.player_id;
      if (meant && clients_.Has(id) && Near(CellOf(player.x, player.z), cell)) {
        protocol::Event& added = *shown[id].add_events();
        added = seen;
        if (id != event.player_id) {
          added.clear_roll();
        }
      }
    }
  }
  for (const auto& [id, events] : shown) {
    clients_.Send(id, events);
  }
}

void Updates::SendDrops() {
  ZoneScoped;
  const std::map<uint32_t, std::vector<DropChange>> changes =
      copies_.TakeDropChanges();
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (!clients_.Has(id) || !take_drops_.contains(id)) {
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
      clients_.Send(id, message);
    }
  }
}

void Updates::SendHarvests() {
  ZoneScoped;
  const std::map<uint32_t, std::vector<HarvestChange>> changes =
      copies_.TakeHarvestChanges();
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto told = told_harvests_.find(id);
      if (!clients_.Has(id) || told == told_harvests_.end()) {
        continue;
      }
      std::optional<protocol::Harvests> news =
          HarvestNews(copy.world, copy_id, changes.at(copy_id), told->second);
      if (!news) {
        continue;
      }
      protocol::World message;
      *message.mutable_harvests() = *std::move(news);
      clients_.Send(id, message);
    }
  }
}

void Updates::SendBags() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const uint32_t revision = player.inventory.revision();
      // Over TCP, since a bag is sent once per change.
      if (!clients_.Has(id) || sent_bags_[id] == revision) {
        continue;
      }
      clients_.Send(id, BagOf(player));
      sent_bags_[id] = revision;
    }
  }
}

void Updates::SendQuests() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto sent = sent_quests_.find(id);
      // Revisions restart at 0 on login, so an empty quest list is sent too.
      if (!clients_.Has(id) || (sent != sent_quests_.end() &&
                                sent->second == player.quests_revision)) {
        continue;
      }
      clients_.Send(id, QuestsOf(player));
      sent_quests_[id] = player.quests_revision;
    }
  }
}

void Updates::SendTrades() {
  ZoneScoped;
  // An empty Trade ends the trade on the client.
  for (const uint32_t id : copies_.TakeTradeNews()) {
    const World* land = copies_.WorldOf(id);
    if (!clients_.Has(id) || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_trade() = land->trading().Of(id);
    clients_.Send(id, news);
  }
}

void Updates::SendDuels() {
  ZoneScoped;
  // An empty Duel ends the duel on the client.
  for (const uint32_t id : copies_.TakeDuelNews()) {
    const World* land = copies_.WorldOf(id);
    if (!clients_.Has(id) || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_duel() = land->dueling().Of(id);
    clients_.Send(id, news);
  }
}

}  // namespace nanommo
