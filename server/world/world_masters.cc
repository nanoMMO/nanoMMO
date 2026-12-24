#include <algorithm>
#include <map>
#include <string_view>

#include "absl/strings/match.h"
#include "absl/strings/numbers.h"

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

template <typename Entry>
const Entry* Named(const std::map<uint32_t, Entry>& table,
                   std::string_view name) {
  uint32_t id = 0;
  const auto found =
      absl::SimpleAtoi(name, &id)
          ? table.find(id)
          : std::ranges::find_if(table, [name](const auto& entry) {
              return absl::EqualsIgnoreCase(entry.second.name(), name);
            });
  return found != table.end() ? &found->second : nullptr;
}

}  // namespace

absl::Status World::Teleport(uint32_t id, Position to) {
  const auto found = players_.find(id);
  if (found == players_.end() || found->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't go anywhere now."));
  }
  const bool afloat = to.storey == 0 && !terrain_.shape().liquid.lava() &&
                      terrain_.Swimmable(to.x.metres(), to.z.metres());
  if (!afloat && !paths_->Stands(terrain_, to)) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("Nobody can stand there."));
  }
  Player& player = found->second;
  SetDown(player, terrain_.Clamped(to));
  player.way.clear();
  return absl::OkStatus();
}

void World::Vanish(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  player.unseen = !player.unseen;
  Tell(id, player.unseen ? Msg("Nobody can see you now.")
                         : Msg("Everyone can see you again."));
}

void World::Shield(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  player.invincible = !player.invincible;
  Tell(id, player.invincible ? Msg("You can't be hurt now.")
                             : Msg("You can be hurt again."));
}

absl::Status World::GiveItem(uint32_t id, std::string_view item,
                             uint32_t count) {
  const auto player = players_.find(id);
  const items::Item* given = Named(content_->items.by_id, item);
  if (player == players_.end() || given == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such item."));
  }
  count = std::clamp(count, 1u, kBagSlots * StackSize(*given));
  const uint32_t fitted = Give(player->second.inventory, given->id(), count);
  if (fitted == 0) {
    return Refusal(
        absl::StatusCode::kResourceExhausted,
        Msg("Your bag is full. Make room for $0 first.", Of(*given, count)));
  }
  Tell(id, Msg("You've given yourself $0.", Of(*given, fitted)));
  return absl::OkStatus();
}

absl::Status World::GiveGold(uint32_t id, uint32_t gold) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to give it to."));
  }
  const uint32_t added = gold - player->second.inventory.AddGold(gold);
  if (added == 0) {
    return NoPurse();
  }
  Tell(id, Msg("You've given yourself $0.", Gold(added)));
  return absl::OkStatus();
}

absl::Status World::Teach(uint32_t id, std::string_view skill) {
  const auto player = players_.find(id);
  const skills::Skill* taught = Named(content_->skills.by_id, skill);
  if (player == players_.end() || taught == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such skill."));
  }
  if (player->second.skills.contains(taught->id())) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You know $0 already.", Of(*taught)));
  }
  player->second.skills.insert(taught->id());
  Tell(id, Msg("You've learnt $0.", Of(*taught)));
  return absl::OkStatus();
}

}  // namespace nanommo
