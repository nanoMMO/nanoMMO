#include "server/world/townsfolk.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <utility>

#include "common/content/items.h"
#include "common/protocol/messages.h"
#include "server/world/cells.h"
#include "server/world/levels.h"
#include "server/world/strolls.h"
#include "server/world/world_helpers.h"

namespace nanommo {

uint32_t Townsfolk::Spawn(Npc npc) {
  const uint32_t id = next_++;
  npcs_[id] = std::move(npc);
  return id;
}

void Townsfolk::Attend(uint32_t id, uint32_t npc) {
  const auto player = scene_.players().find(id);
  const auto found = npcs_.find(npc);
  if (player == scene_.players().end() || found == npcs_.end() ||
      !scene_.Reaches(At(player->second), At(found->second), kTalkReach)) {
    return;
  }
  Npc& asked = found->second;
  if (asked.with == 0 || asked.with == id) {
    asked.with = id;
    asked.stays = kStays;
  }
}

uint32_t Townsfolk::AnimalBeside(const Player& player) const {
  uint32_t nearest = 0;
  float least = kStrokeReach;
  for (const auto& [id, npc] : npcs_) {
    const auto kind = scene_.content().npcs.kinds.find(npc.kind);
    const float away = Distance(player, At(npc));
    if (npc.storey == player.storey && away <= least &&
        kind != scene_.content().npcs.kinds.end() &&
        IsAnimal(kind->second.look(), scene_.content().monsters)) {
      nearest = id;
      least = away;
    }
  }
  return nearest;
}

absl::Status Townsfolk::Learn(uint32_t id, uint32_t npc, uint32_t skill) {
  const auto player = scene_.players().find(id);
  const auto trainer = npcs_.find(npc);
  const auto taught = scene_.content().skills.by_id.find(skill);
  if (player == scene_.players().end() || trainer == npcs_.end() ||
      !trainer->second.teaches.contains(skill) ||
      taught == scene_.content().skills.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here teaches that."));
  }
  if (!scene_.Reaches(At(player->second), At(trainer->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to learn from the $0.", Of(trainer->second)));
  }
  const uint32_t level = taught->second.level();
  if (LevelFor(player->second.experience).number < static_cast<int>(level)) {
    return Refusal(
        absl::StatusCode::kFailedPrecondition,
        Msg("You can learn $0 from level $1.", Of(taught->second), level));
  }
  if (player->second.skills.contains(skill)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You know $0 already.", Of(taught->second)));
  }
  player->second.skills.insert(skill);
  return absl::OkStatus();
}

absl::Status Townsfolk::Buy(uint32_t id, uint32_t npc, uint32_t item,
                            uint32_t count) {
  const auto player = scene_.players().find(id);
  const auto merchant = npcs_.find(npc);
  const auto sold = scene_.content().items.by_id.find(item);
  if (player == scene_.players().end() || merchant == npcs_.end() ||
      !merchant->second.sells.contains(item) ||
      sold == scene_.content().items.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("Nobody here sells that."));
  }
  if (!scene_.Reaches(At(player->second), At(merchant->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to buy from the $0.", Of(merchant->second)));
  }
  count = std::clamp(count, 1u, StackSize(sold->second));
  const uint64_t cost = uint64_t{merchant->second.sells.at(item)} * count;
  // On a copy, dropped with the gold already taken if the items don't fit.
  Inventory bag = player->second.inventory;
  if (cost > bag.gold() || !bag.TakeGold(static_cast<uint32_t>(cost)).ok()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("That costs $0, and you have less.", Gold(cost)));
  }
  if (scene_.Give(bag, item, count) < count) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full. Make room for $0 first.",
                       Of(sold->second, count)));
  }
  player->second.inventory = std::move(bag);
  scene_.Tell(
      id, Msg("You bought $0 for $1.", Of(sold->second, count), Gold(cost)));
  return absl::OkStatus();
}

absl::Status Townsfolk::Enlist(uint32_t id, uint32_t npc) {
  const auto player = scene_.players().find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end()
          ? HeraldOf(scene_.content().factions, herald->second.kind)
          : nullptr;
  if (player == scene_.players().end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here swears players to a faction."));
  }
  if (!scene_.Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (const auto sworn = scene_.content().factions.find(player->second.faction);
      sworn != scene_.content().factions.end()) {
    // Translators: $0 is a faction, as "Concordia".
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're sworn to $0 already.", Of(sworn->second)));
  }
  Swear(id, *faction);
  return absl::OkStatus();
}

void Townsfolk::Swear(uint32_t id, const factions::Faction& faction) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end()) {
    return;
  }
  player->second.faction = faction.id();
  // Translators: $0 is a faction, as "Concordia".
  scene_.Tell(id, Msg("You've joined $0.", Of(faction)));
}

absl::Status Townsfolk::MayMarch(uint32_t id, uint32_t npc) const {
  const auto player = scene_.players().find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end()
          ? HeraldOf(scene_.content().factions, herald->second.kind)
          : nullptr;
  if (player == scene_.players().end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here sends players to Campus Martius."));
  }
  if (!scene_.Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (player->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're dead."));
  }
  if (player->second.faction != faction->id()) {
    // Translators: $0 is a faction, as "Concordia", and $1 the herald.
    return Refusal(
        absl::StatusCode::kPermissionDenied,
        Msg("Only those sworn to $0 go to Campus Martius with the $1.",
            Of(*faction), Of(herald->second)));
  }
  return absl::OkStatus();
}

void Townsfolk::Step(std::chrono::nanoseconds time) {
  crossed_ = false;
  for (auto& [id, npc] : npcs_) {
    if (npc.round.empty() && npc.with == 0 && !npc.news) {
      continue;
    }
    const Cell cell = CellOf(npc.x, npc.z);
    const auto with = scene_.players().find(npc.with);
    Stroll(npc, with != scene_.players().end() ? &with->second : nullptr, time,
           scene_.rng());
    crossed_ = crossed_ || CellOf(npc.x, npc.z) != cell;
  }
}

}  // namespace nanommo
