#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/interest.h"
#include "server/net/server.h"
#include "server/net/shown.h"
#include "server/telemetry/tracing.h"

namespace nanommo {

namespace {

// The lease TTL is 10 s, which leaves room for failed renewals.
constexpr std::chrono::seconds kRenewEvery{1};

}  // namespace

Progress ProgressOf(const Player& player, const Return* back) {
  Progress progress{.x = player.x,
                    .z = player.z,
                    .experience = player.experience,
                    .health = player.health,
                    .land = player.land,
                    .weapon = MainHandOf(player),
                    .skills = player.skills,
                    .designs = player.designs,
                    .items_revision = player.inventory.revision(),
                    .quests = player.quests,
                    .quests_done = player.quests_done,
                    .flags = player.flags,
                    .professions = player.professions,
                    .quests_revision = player.quests_revision,
                    .faction = player.faction};
  // Save dead players as respawned, at the center of the land with full health.
  if (player.motion == Motion::kDead) {
    progress.x = 0.0f;
    progress.z = 0.0f;
    progress.health = MaxHealthOf(player);
  }
  // Save outside the entrance, since dungeon copies are temporary.
  if (Lands()[player.land].dungeon) {
    const Gate& out = WayOut(player.land);
    const Place outside = Arrival(out, 0.0f);
    progress.x = outside.x;
    progress.z = outside.z;
    progress.land = out.to;
  }
  // Save Campus Martius players at the position they came from.
  if (player.fights_at != 0) {
    progress.health = HealthOffTheField(player, progress.health);
  }
  if (Lands()[player.land].battle && back != nullptr) {
    progress.land = back->land;
    progress.x = back->x;
    progress.z = back->z;
  }
  return progress;
}

void Server::SaveChanged(const std::vector<WarKill>& kills) {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  std::vector<uint32_t> everyone;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      everyone.push_back(id);
    }
  }
  // Save writes nothing if a lease is lost. Drop those players and retry.
  for (absl::StatusOr<std::set<uint32_t>> lost =
           Save(everyone, std::nullopt, kills);
       lost.ok() && !lost->empty();
       lost = Save(everyone, std::nullopt, kills)) {
    for (const uint32_t id : *lost) {
      Drop(id, "lease", "their lease isn't this instance's any more");
    }
    std::erase_if(everyone,
                  [&lost](uint32_t id) { return lost->contains(id); });
  }
  metrics_.ObserveSave(std::chrono::steady_clock::now() - start);
}

void Server::RenewLeases() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - renewed_ < kRenewEvery) {
    return;
  }
  renewed_ = now;
  // One round trip for all leases, since it blocks the tick.
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Renew(name_, leases_);
  if (!lost.ok()) {
    LOG(ERROR) << "couldn't renew " << leases_.size()
               << " leases: " << lost.status();
    return;
  }
  // Another instance holds these leases and saves the players from here on.
  for (const uint32_t id : *lost) {
    LOG(WARNING) << WorldOf(id)->players().at(id).name << "'s lease isn't "
                 << leases_.at(id) << " any more";
    Drop(id, "lease", "their lease isn't this instance's any more");
  }
}

absl::StatusOr<std::set<uint32_t>> Server::Save(
    const std::vector<uint32_t>& ids, const std::optional<Traded>& traded,
    const std::vector<WarKill>& kills) {
  std::map<uint32_t, Progress> changed;
  std::map<uint32_t, protocol::Inventory> bags;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    const Player& player = WorldOf(id)->players().at(id);
    const Progress progress = ProgressOf(player, ReturnOf(id));
    if (progress != saved_[id]) {
      // Skip the bag unless its revision changed.
      if (progress.items_revision != saved_[id].items_revision) {
        bags[id] = player.inventory.items();
      }
      changed[id] = progress;
      leases[id] = lease->second;
    }
  }
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Save(name_, changed, bags, leases, traded, kills);
  if (!lost.ok()) {
    LOG(ERROR) << "couldn't save " << changed.size()
               << " players: " << lost.status();
    return lost.status();
  }
  for (const uint32_t id : *lost) {
    LOG(ERROR) << "couldn't save " << WorldOf(id)->players().at(id).name
               << ", as their lease isn't " << leases.at(id) << " any more";
  }
  if (lost->empty()) {
    for (const auto& [id, progress] : changed) {
      saved_[id] = progress;
    }
    for (const auto& [id, bag] : bags) {
      copies_.BagSaved(id);
    }
  }
  return *lost;
}

void Server::Drop(uint32_t id, const char* kind, std::string_view why) {
  LOG(WARNING) << "dropped " << WorldOf(id)->players().at(id).name
               << " without saving them, as " << why;
  metrics_.AddDropped(kind);
  copies_.BagLost(id);
  // Erase the lease first, so that Leave skips the save.
  if (const auto lease = leases_.find(id); lease != leases_.end()) {
    players_.Release(name_, id, lease->second).IgnoreError();
    leases_.erase(lease);
  }
  sessions_.at(id)->Close();
}

void Server::RecordEvents(const std::vector<Event>& happened) {
  ZoneScoped;
  if (happened.empty()) {
    return;
  }
  const absl::Time now = absl::Now();
  std::vector<std::string> rows;
  rows.reserve(happened.size());
  for (const Event& event : happened) {
    if (ForAnalytics(event.kind)) {
      rows.push_back(Row(event, copies_.content(), name_, now));
    }
  }
  if (rows.empty()) {
    return;
  }
  const absl::Status added = events_.Add(rows);
  if (!added.ok()) {
    LOG(ERROR) << "couldn't record " << rows.size() << " events: " << added;
  }
}

void Server::ShowEvents(const std::vector<Event>& happened) {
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
      if (sessions_.contains(id) && Near(CellOf(player.x, player.z), cell)) {
        *shown[id].add_events() = seen;
      }
    }
  }
  for (const auto& [id, events] : shown) {
    std::string frame = Frame(events);
    metrics_.AddBytesSent(frame.size());
    sessions_.at(id)->Send(std::move(frame));
  }
}

}  // namespace nanommo
