#include "server/net/held_players.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/place.h"
#include "server/login/consul.h"

namespace nanommo {

namespace {

// The lease TTL is 10 s, which leaves room for failed renewals.
constexpr std::chrono::seconds kRenewEvery{1};

bool OnlyMoved(Progress& now, const Progress& saved) {
  // In place, since a copy of the skills and quests costs more.
  const Coordinate x = std::exchange(now.x, saved.x);
  const Coordinate z = std::exchange(now.z, saved.z);
  const bool same = now == saved;
  now.x = x;
  now.z = z;
  return same;
}

}  // namespace

Progress ProgressOf(const Player& player, const Return* back) {
  const Position at = InLand(player.land, FeetOf(player));
  Progress progress{.x = at.x,
                    .z = at.z,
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
    const Position outside = InLand(out.to, PositionOf(Arrival(out, 0.0f)));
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

HeldPlayers::HeldPlayers(std::string world, PlayerCache& players,
                         Tokens& tokens, Copies& copies, Clients& clients,
                         Metrics& metrics)
    : world_(std::move(world)),
      players_(players),
      tokens_(tokens),
      copies_(copies),
      clients_(clients),
      metrics_(metrics) {}

void HeldPlayers::Add(uint32_t id, const Player& loaded, std::string lease,
                      const std::optional<Return>& back) {
  if (back) {
    returns_[id] = *back;
  }
  saved_[id] = ProgressOf(loaded, ReturnOf(id));
  leases_[id] = std::move(lease);
}

void HeldPlayers::Release(uint32_t id) {
  if (const auto lease = leases_.find(id); lease != leases_.end()) {
    const absl::Status released = players_.Release(world_, id, lease->second);
    if (!released.ok()) {
      LOG(ERROR) << "couldn't release player " << id
                 << "'s lease: " << released;
    }
    leases_.erase(lease);
  }
  saved_.erase(id);
  returns_.erase(id);
}

bool HeldPlayers::BeginFounding(uint32_t id) {
  return Holds(id) && founding_.try_emplace(id).second;
}

bool HeldPlayers::DeferLeave(uint32_t id, std::function<void()> leave) {
  const auto pending = founding_.find(id);
  if (pending == founding_.end()) {
    return false;
  }
  pending->second = std::move(leave);
  return true;
}

void HeldPlayers::EndFounding(uint32_t id) {
  auto pending = founding_.extract(id);
  if (!pending.empty() && pending.mapped()) {
    pending.mapped()();
  }
}

std::vector<uint32_t> HeldPlayers::Ids() const {
  std::vector<uint32_t> ids;
  ids.reserve(leases_.size());
  for (const auto& [id, lease] : leases_) {
    ids.push_back(id);
  }
  return ids;
}

void HeldPlayers::SaveTick(const std::vector<WarKill>& kills) {
  ++tick_;
  SaveEveryone(Places::kInTurn, kills);
}

void HeldPlayers::SaveAll() { SaveEveryone(Places::kNow, {}); }

void HeldPlayers::SaveEveryone(Places places,
                               const std::vector<WarKill>& kills) {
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
           SaveIf(places, everyone, std::nullopt, kills);
       lost.ok() && !lost->empty();
       lost = SaveIf(places, everyone, std::nullopt, kills)) {
    for (const uint32_t id : *lost) {
      Drop(id, "lease", "their lease isn't this instance's any more");
    }
    std::erase_if(everyone,
                  [&lost](uint32_t id) { return lost->contains(id); });
  }
  metrics_.ObserveSave(std::chrono::steady_clock::now() - start);
}

void HeldPlayers::RenewLeases() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - renewed_ < kRenewEvery) {
    return;
  }
  renewed_ = now;
  // One round trip for all leases, since it blocks the tick.
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Renew(world_, leases_);
  if (!lost.ok()) {
    LOG(ERROR) << "couldn't renew " << leases_.size()
               << " leases: " << lost.status();
    return;
  }
  // Another instance holds these leases and saves the players from here on.
  for (const uint32_t id : *lost) {
    LOG(WARNING) << copies_.PlayerOf(id).name << "'s lease isn't "
                 << leases_.at(id) << " any more";
    Drop(id, "lease", "their lease isn't this instance's any more");
  }
}

absl::StatusOr<std::set<uint32_t>> HeldPlayers::Save(
    const std::vector<uint32_t>& ids, const std::optional<Traded>& traded,
    const std::vector<WarKill>& kills) {
  return SaveIf(Places::kNow, ids, traded, kills);
}

absl::StatusOr<std::set<uint32_t>> HeldPlayers::SaveIf(
    Places places, const std::vector<uint32_t>& ids,
    const std::optional<Traded>& traded, const std::vector<WarKill>& kills) {
  std::map<uint32_t, Progress> changed;
  std::map<uint32_t, protocol::Inventory> bags;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    const Player& player = copies_.PlayerOf(id);
    const Progress& saved = saved_[id];
    Progress progress = ProgressOf(player, ReturnOf(id));
    const bool waits =
        places == Places::kInTurn && (tick_ + id) % kPlaceTicks != 0;
    if (progress == saved || (waits && OnlyMoved(progress, saved))) {
      continue;
    }
    // Skip the bag unless the revision changed.
    if (progress.items_revision != saved.items_revision) {
      bags[id] = player.inventory.items();
    }
    changed[id] = std::move(progress);
    leases[id] = lease->second;
  }
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Save(world_, changed, bags, leases, traded, kills);
  if (!lost.ok()) {
    LOG(ERROR) << "couldn't save " << changed.size()
               << " players: " << lost.status();
    return lost.status();
  }
  for (const uint32_t id : *lost) {
    LOG(ERROR) << "couldn't save " << copies_.PlayerOf(id).name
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

void HeldPlayers::Drop(uint32_t id, const char* kind, std::string_view why) {
  LOG(WARNING) << "dropped " << copies_.PlayerOf(id).name
               << " without saving them, as " << why;
  metrics_.AddDropped(kind);
  copies_.BagLost(id);
  // Erase the lease first, so that Leave skips the save.
  if (const auto lease = leases_.find(id); lease != leases_.end()) {
    players_.Release(world_, id, lease->second).IgnoreError();
    leases_.erase(lease);
  }
  clients_.Close(id);
}

const Return* HeldPlayers::ReturnOf(uint32_t id) const {
  const auto back = returns_.find(id);
  return back != returns_.end() ? &back->second : nullptr;
}

int HeldPlayers::Move(const std::vector<uint32_t>& ids, const std::string& host,
                      uint16_t port) {
  if (!Save(ids).ok()) {
    return 0;
  }
  // Tokens before leases, so a failure leaves the players here.
  std::map<uint32_t, std::string> tokens;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    if (const auto pending = founding_.find(id); pending != founding_.end()) {
      if (!pending->second) {
        pending->second = [this, id, host, port] { Move({id}, host, port); };
      }
      continue;
    }
    absl::StatusOr<std::string> token = tokens_.Issue(id);
    if (!token.ok()) {
      LOG(ERROR) << "couldn't move player " << id << ": " << token.status();
      continue;
    }
    tokens[id] = *std::move(token);
    leases[id] = lease->second;
  }
  // The next instance rejects a Hello while the lease names this one.
  const absl::StatusOr<std::set<uint32_t>> passed =
      players_.Pass(world_, leases, InstanceId({.name = world_, .port = port}));
  if (!passed.ok()) {
    LOG(ERROR) << "couldn't pass the leases on: " << passed.status();
    return 0;
  }
  int told = 0;
  for (const auto& [id, token] : tokens) {
    if (!passed->contains(id)) {
      LOG(ERROR) << "couldn't move player " << id
                 << ": their lease isn't this instance's";
      continue;
    }
    // Held by the next instance now, so Leave must not release it.
    leases_.erase(id);
    protocol::World move;
    move.mutable_move()->set_host(host);
    move.mutable_move()->set_port(port);
    move.mutable_move()->set_token(token);
    clients_.Send(id, move);
    ++told;
  }
  return told;
}

}  // namespace nanommo
