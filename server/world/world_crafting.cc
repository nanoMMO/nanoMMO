#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

#include "common/protocol/messages.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

int LevelIn(const Player& player, recipes::Profession profession) {
  const auto found = player.professions.find(profession);
  const uint32_t experience =
      found != player.professions.end() ? found->second : 0;
  return LevelFor(experience).number;
}

std::vector<world::Catch> Catchable(const Player& player) {
  std::vector<world::Catch> catchable;
  const int level = LevelIn(player, recipes::FISHING);
  for (const world::Catch& each : BiomeOf(player.land).catches()) {
    if (each.weight() > 0 && static_cast<int>(each.level()) <= level) {
      catchable.push_back(each);
    }
  }
  return catchable;
}

Part Of(recipes::Profession profession) {
  switch (profession) {
    case recipes::WEAPONSMITHING:
      return Of(Msg("Weaponsmithing"));
    case recipes::ALCHEMY:
      return Of(Msg("Alchemy"));
    case recipes::FISHING:
      return Of(Msg("Fishing"));
    default:
      return Of(Msg("Armorsmithing"));
  }
}

}  // namespace

absl::Status World::Craft(uint32_t id, uint32_t recipe) {
  const auto player = players_.find(id);
  const auto found = content_->recipes.find(recipe);
  if (player == players_.end() || found == content_->recipes.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such recipe."));
  }
  const recipes::Recipe& making = found->second;
  if (player->second.motion == Motion::kDead) {
    return Dead();
  }
  if (absl::Status stands = Stands(terrain_, player->second); !stands.ok()) {
    return stands;
  }
  if (player->second.crafting != 0) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're making something already."));
  }
  if (LevelIn(player->second, making.profession()) <
      static_cast<int>(making.level())) {
    // Translators: $2 is a profession, as "Alchemy".
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can make $0 from level $1 in $2.",
                       Of(content_->items, making.output().item(),
                          making.output().count()),
                       making.level(), Of(making.profession())));
  }
  if (const absl::StatusOr<Inventory> bag = Made(id, player->second, making);
      !bag.ok()) {
    return bag.status();
  }
  player->second.crafting = recipe;
  player->second.crafted = std::chrono::nanoseconds::zero();
  return absl::OkStatus();
}

void World::StopCrafting(uint32_t id) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    Interrupt(id, found->second);
  }
}

absl::Status World::Cast(uint32_t id, Position at) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nobody to fish."));
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead) {
    return Dead();
  }
  if (player.motion == Motion::kSkill) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't cast while you're using a skill."));
  }
  if (absl::Status stands = Stands(terrain_, player); !stands.ok()) {
    return stands;
  }
  if (player.fishing) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're fishing already."));
  }
  const float reach = RodReach(content_->items, player.inventory.items());
  if (reach <= 0.0f) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You need a fishing rod to fish."));
  }
  if (Distance(player, at) > reach) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("That's too far to cast."));
  }
  if (terrain_.Height(at.x.metres(), at.z.metres()) >= Terrain::kSeaLevel) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("There's no water there."));
  }
  if (Catchable(player).empty()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("No fish bite here."));
  }
  Interrupt(id, player);
  player.way.clear();
  player.yaw = std::atan2(at.x - player.x, at.z - player.z);
  player.fishing = at;
  player.fished = std::chrono::nanoseconds::zero();
  const int level = LevelIn(player, recipes::FISHING);
  const std::chrono::milliseconds latest =
      std::max(kLatestBite * 10 / (9 + level), kSoonestBite);
  player.bite = std::chrono::milliseconds(std::uniform_int_distribution(
      kSoonestBite.count(), latest.count())(random_));
  Pose(player, content_->skills.fishing.cast());
  Tell(id, Msg("You cast your line."));
  return absl::OkStatus();
}

absl::Status World::Reel(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end() || !found->second.fishing) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're not fishing."));
  }
  Player& player = found->second;
  player.fishing.reset();
  Pose(player, content_->skills.fishing.reel());
  if (player.fished < player.bite) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You reeled in before a fish bit."));
  }
  const std::vector<world::Catch> catchable = Catchable(player);
  if (catchable.empty()) {
    return absl::OkStatus();
  }
  std::vector<uint32_t> weights;
  weights.reserve(catchable.size());
  for (const world::Catch& each : catchable) {
    weights.push_back(each.weight());
  }
  const world::Catch& caught =
      catchable[std::discrete_distribution<std::size_t>(
          weights.begin(), weights.end())(random_)];
  const auto item = content_->items.by_id.find(caught.item());
  if (item == content_->items.by_id.end()) {
    return absl::OkStatus();
  }
  if (Give(player.inventory, caught.item(), 1) == 0) {
    return Refusal(
        absl::StatusCode::kResourceExhausted,
        Msg("Your bag is full, so you let the $0 go.", Of(item->second)));
  }
  Event& landed = Record(Event::Kind::kCatch, id, player);
  landed.item = caught.item();
  landed.count = 1;
  Tell(id, Msg("You caught $0.", Of(item->second, 1)));
  Train(id, player, recipes::FISHING, caught.experience());
  return absl::OkStatus();
}

absl::StatusOr<Inventory> World::Made(uint32_t id, const Player& player,
                                      const recipes::Recipe& recipe) {
  const recipes::ItemCount& output = recipe.output();
  Inventory bag = player.inventory;
  for (const recipes::ItemCount& input : recipe.inputs()) {
    uint32_t left = input.count();
    for (uint32_t slot = 0; slot < kBagSlots && left > 0; ++slot) {
      const items::Stack* stack = bag.At(InBag(slot));
      if (stack == nullptr || stack->item() != input.item() ||
          trades_.Holds(id, InBag(slot))) {
        continue;
      }
      const uint32_t taken = std::min(left, CountOf(*stack));
      if (absl::Status took = bag.Take(InBag(slot), taken); !took.ok()) {
        return took;
      }
      left -= taken;
    }
    if (left > 0) {
      // Translators: $0 is so many of an item, as "10 Bones", and $1 what's
      // made, as "a Bone Sword".
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("You need $0 in your bag to make $1.",
                         Of(content_->items, input.item(), input.count()),
                         Of(content_->items, output.item(), output.count())));
    }
  }
  if (Give(bag, output.item(), output.count()) < output.count()) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full. Make room for $0 first.",
                       Of(content_->items, output.item(), output.count())));
  }
  return bag;
}

void World::Make(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const auto found = content_->recipes.find(player.crafting);
  if (found == content_->recipes.end()) {
    return;
  }
  player.crafted += time;
  const recipes::Recipe& recipe = found->second;
  if (player.crafted < std::chrono::seconds(recipe.seconds())) {
    return;
  }
  player.crafting = 0;
  const Part made =
      Of(content_->items, recipe.output().item(), recipe.output().count());
  // Check again, since the bag may have changed since the craft started.
  absl::StatusOr<Inventory> bag = Made(id, player, recipe);
  if (!bag.ok()) {
    // Translators: $1 is why, a whole sentence.
    Refuse(id, Msg("You couldn't make $0. $1", made, SentenceOf(bag.status())));
    return;
  }
  player.inventory = *std::move(bag);
  Event& crafted = Record(Event::Kind::kCraft, id, player);
  crafted.item = recipe.output().item();
  crafted.count = recipe.output().count();
  Tell(id, Msg("You made $0.", made));
  Train(id, player, recipe.profession(), recipe.experience());
}

void World::Train(uint32_t id, Player& player, recipes::Profession profession,
                  uint32_t experience) {
  const int level = LevelIn(player, profession);
  player.professions[profession] += experience;
  ++player.quests_revision;
  if (const int now = LevelIn(player, profession); now > level) {
    // Translators: $1 is a profession, as "Alchemy".
    Tell(id, Msg("You're level $0 in $1 now.", now, Of(profession)));
  }
}

void World::Fish(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  if (!player.fishing) {
    return;
  }
  const bool waiting = player.fished < player.bite;
  player.fished += time;
  if (waiting && player.fished >= player.bite) {
    Pose(player, content_->skills.fishing.bite());
    Tell(id, Msg("A fish bites! Reel it in."));
  } else if (player.fished >= player.bite + kReelTime) {
    player.fishing.reset();
    Tell(id, Msg("The fish got away."));
  }
}

}  // namespace nanommo
