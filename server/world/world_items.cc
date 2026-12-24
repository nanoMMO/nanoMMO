#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "common/protocol/drops.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/world/field.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

// Time during which clients show a drop falling from its monster.
constexpr std::chrono::seconds kFall{1};

// Meters. Drops lie on a sunflower spiral around the monster, kApart from each
// other, and a boss's helpers each have a spiral kHeap toward them.
constexpr float kApart = 0.55f;
constexpr float kHeap = 2.5f;
constexpr int kMostPlaces = 40;
constexpr float kGoldenAngle = 2.39996f;

// Offered slots are locked while a trade is open, since it completes from them.
absl::Status Offered() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while it's offered in your trade."));
}

absl::Status NoRoom(std::vector<Part> left) {
  // Translators: $0 is what didn't fit, as "2 Bones and a Sword".
  return Refusal(
      absl::StatusCode::kResourceExhausted,
      Msg("Your bag is full, so you left $0 behind.", List(std::move(left))));
}

}  // namespace

absl::Status World::MoveItem(uint32_t id, const protocol::Place& from,
                             const protocol::Place& to, uint32_t count) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to move it."));
  }
  if (trades_.Holds(id, from) || trades_.Holds(id, to)) {
    return Offered();
  }
  Player& player = found->second;
  const absl::Status moved =
      player.inventory.Move(content_->items, from, to, count);
  if (moved.ok() && (from.has_worn() || to.has_worn())) {
    Dress(player);
  }
  return moved;
}

absl::Status World::DestroyItem(uint32_t id, const protocol::Place& place) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to throw it away."));
  }
  if (trades_.Holds(id, place)) {
    return Offered();
  }
  Player& player = found->second;
  const absl::Status destroyed = player.inventory.Destroy(place);
  if (destroyed.ok() && place.has_worn()) {
    Dress(player);
  }
  return destroyed;
}

absl::Status World::DropItem(uint32_t id, const protocol::Place& place) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to drop it."));
  }
  if (trades_.Holds(id, place)) {
    return Offered();
  }
  Player& player = found->second;
  // Floats up from a diver.
  Position at = At(player);
  at.height = {};
  Dropped dropped{
      .at = at, .fell = clock_, .expires = clock_ + kGroundTime, .unsaved = id};
  if (const items::Stack* stack = player.inventory.At(place)) {
    dropped.stack = *stack;
  }
  const absl::Status destroyed = player.inventory.Destroy(place);
  if (!destroyed.ok()) {
    return destroyed;
  }
  if (place.has_worn()) {
    Dress(player);
  }
  drops_.Add(std::move(dropped));
  return absl::OkStatus();
}

absl::Status World::PickUpItem(uint32_t id, uint32_t drop) {
  const auto player = players_.find(id);
  const Dropped* dropped = drops_.Find(drop);
  if (player == players_.end() || dropped == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  if (player->second.motion == Motion::kDead) {
    return Dead();
  }
  if (!Reaches(At(player->second), dropped->at, kTalkReach)) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to pick that up."));
  }
  if (absl::Status may = MayTake(id, *dropped); !may.ok()) {
    return may;
  }
  const bool gold = dropped->gold > 0;
  if (std::optional<Part> left = Take(id, player->second, drop)) {
    return gold ? NoPurse() : NoRoom({*std::move(left)});
  }
  return absl::OkStatus();
}

absl::Status World::PickUpAll(uint32_t id) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  if (player->second.motion == Motion::kDead) {
    return Dead();
  }
  // Collected first, since Take() erases from the drops.
  std::vector<uint32_t> reached;
  absl::Status refused =
      Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  for (const auto& [drop, dropped] : drops_.all()) {
    if (Distance(player->second, dropped.at) > kGatherReach ||
        !Reaches(At(player->second), dropped.at, kGatherReach)) {
      continue;
    }
    if (absl::Status may = MayTake(id, dropped); may.ok()) {
      reached.push_back(drop);
    } else {
      refused = std::move(may);
    }
  }
  if (reached.empty()) {
    return refused;
  }
  std::vector<Part> left;
  for (const uint32_t drop : reached) {
    if (std::optional<Part> part = Take(id, player->second, drop)) {
      left.push_back(*std::move(part));
    }
  }
  return left.empty() ? absl::OkStatus() : NoRoom(std::move(left));
}

absl::Status World::MayTake(uint32_t id, const Dropped& dropped) const {
  // Another player's bag could be saved with it before the thrower's is saved
  // without it.
  if (dropped.unsaved != 0 && dropped.unsaved != id) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  const std::chrono::nanoseconds left = dropped.fell + kOwnersTime - clock_;
  if (dropped.owner == 0 || dropped.owner == id ||
      left <= std::chrono::nanoseconds::zero()) {
    return absl::OkStatus();
  }
  // Translators: $0 is how long, as "30 seconds".
  return Refusal(absl::StatusCode::kPermissionDenied,
                 Msg("Somebody else earned that. Others can take it in $0.",
                     InWords(std::chrono::ceil<std::chrono::seconds>(left))));
}

std::optional<Part> World::Take(uint32_t id, Player& player, uint32_t drop) {
  const Dropped dropped = *drops_.Find(drop);
  if (dropped.gold > 0) {
    const uint32_t left = player.inventory.AddGold(dropped.gold);
    if (left == 0) {
      drops_.Take(drop, id);
      return std::nullopt;
    }
    if (left < dropped.gold) {
      drops_.LeaveGold(drop, left);
    }
    return Gold(left);
  }
  const uint32_t count = CountOf(dropped.stack);
  const uint32_t left = player.inventory.Add(content_->items, dropped.stack);
  if (left < count && dropped.kind != 0) {
    Event& looted = Record(Event::Kind::kLoot, id, player);
    looted.monster = dropped.kind;
    looted.item = dropped.stack.item();
    looted.count = count - left;
  }
  if (left == 0) {
    drops_.Take(drop, id);
    return std::nullopt;
  }
  if (left < count) {
    drops_.Leave(drop, left);
  }
  return Of(content_->items, dropped.stack.item(), left);
}

protocol::GroundItem World::Shown(uint32_t drop, const Dropped& dropped) const {
  protocol::GroundItem shown;
  shown.set_id(drop);
  if (dropped.stack.item() != 0) {
    *shown.mutable_stack() = dropped.stack;
    shown.mutable_stack()->clear_serial();
  }
  shown.set_gold(dropped.gold);
  Put(shown, dropped.at);
  const std::chrono::nanoseconds age = clock_ - dropped.fell;
  if (age < kOwnersTime) {
    shown.set_owner(dropped.owner);
  }
  if (age < kFall) {
    shown.set_monster(dropped.monster);
  }
  shown.set_age(static_cast<uint32_t>(age / std::chrono::milliseconds(100)));
  return shown;
}

std::vector<protocol::GroundItem> World::GroundNear(uint32_t id) const {
  std::vector<protocol::GroundItem> seen;
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return seen;
  }
  for (const auto& [drop, dropped] : drops_.all()) {
    if (Distance(player->second, dropped.at) <= kGroundSight) {
      seen.push_back(Shown(drop, dropped));
    }
  }
  return seen;
}

absl::Status World::UseItem(uint32_t id, uint32_t slot) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to use it."));
  }
  Player& player = found->second;
  const protocol::Place place = InBag(slot);
  if (trades_.Holds(id, place)) {
    return Offered();
  }
  const items::Stack* stack = player.inventory.At(place);
  if (stack == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  const auto item = content_->items.by_id.find(stack->item());
  if (item == content_->items.by_id.end()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't use that."));
  }
  if (!item->second.has_use()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't use the $0.", Of(item->second)));
  }
  const items::Use& use = item->second.use();
  if (player.motion == Motion::kDead) {
    return Dead();
  }
  const auto cooling = player.item_cooldowns.find(item->first);
  if (cooling != player.item_cooldowns.end()) {
    // Translators: $1 is how many seconds, and s their symbol.
    return Refusal(
        absl::StatusCode::kFailedPrecondition,
        Msg("You can use another $0 in $1 s.", Of(item->second),
            std::chrono::ceil<std::chrono::seconds>(cooling->second).count()));
  }
  if (use.heal() > 0 && player.health >= MaxHealthOf(player)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're at full health already."));
  }
  Heal(id, player, static_cast<int>(use.heal()));
  if (use.lasts_ms() > 0) {
    player.boosts[item->first] = std::chrono::milliseconds(use.lasts_ms());
    Dress(player);
  }
  if (use.cooldown_ms() > 0) {
    player.item_cooldowns[item->first] =
        std::chrono::milliseconds(use.cooldown_ms());
  }
  Event& used = Record(Event::Kind::kUse, id, player);
  used.item = item->first;
  used.count = 1;
  return player.inventory.TakeOne(place);
}

absl::Status World::Deliver(uint32_t id, uint32_t item, uint32_t count,
                            uint32_t price) {
  const auto player = players_.find(id);
  const auto bought = content_->items.by_id.find(item);
  if (player == players_.end() || bought == content_->items.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such item."));
  }
  Inventory bag = player->second.inventory;
  if (!bag.TakeGold(price).ok()) {
    return Refusal(
        absl::StatusCode::kFailedPrecondition,
        Msg("A delivery of $0 from the webshop was refused, since it costs $1 "
            "and you have less.",
            Of(bought->second, count), Gold(price)));
  }
  if (Give(bag, item, count) < count) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full, so a delivery of $0 from the webshop "
                       "waits until there's room.",
                       Of(bought->second, count)));
  }
  player->second.inventory = std::move(bag);
  Tell(id, Msg("A delivery from the webshop, $0, for $1.",
               Of(bought->second, count), Gold(price)));
  return absl::OkStatus();
}

void World::Loot(uint32_t id, const Player& player, uint32_t monster_id,
                 const Monster& monster) {
  const auto kind = content_->monsters.kinds.find(monster.kind);
  if (kind == content_->monsters.kinds.end()) {
    return;
  }
  Position around = At(monster);
  if (monster.boss()) {
    const float dx = player.x - around.x;
    const float dz = player.z - around.z;
    const float away = std::max(std::hypot(dx, dz), 0.01f);
    const float share = std::min(kHeap / away, 1.0f);
    Walk(terrain_, around, around.x + dx * share, around.z + dz * share,
         &built_);
  }
  const auto leave = [&](Dropped dropped) {
    dropped.at = PlaceNear(around);
    dropped.owner = id;
    dropped.monster = monster_id;
    dropped.kind = monster.kind;
    dropped.fell = clock_;
    dropped.expires = clock_ + kLootTime;
    drops_.Add(std::move(dropped));
  };
  std::vector<Part> fell;
  for (const monsters::Drop& drop : kind->second.loot()) {
    const auto item = content_->items.by_id.find(drop.item());
    if (item == content_->items.by_id.end() ||
        !std::bernoulli_distribution(drop.chance())(random_)) {
      continue;
    }
    const uint32_t least = std::max(drop.min(), 1u);
    const uint32_t count = std::uniform_int_distribution(
        least, std::max(drop.max(), least))(random_);
    const uint32_t each = StackSize(item->second) > 1 ? count : 1;
    for (uint32_t made = 0; made < count; made += each) {
      leave({.stack = Fresh(item->second, each)});
    }
    fell.push_back(Of(item->second, count));
  }
  if (const monsters::Gold& gold = kind->second.gold(); gold.max() > 0) {
    uint32_t coins =
        std::uniform_int_distribution(gold.min(), gold.max())(random_);
    if (monster.corrupted) {
      coins = Times(coins, content_->corruption.creatures().reward());
    }
    if (coins > 0) {
      leave({.gold = coins});
      fell.push_back(Gold(coins));
    }
  }
  if (!fell.empty()) {
    // Translators: $0 is a monster, and $1 what it dropped, as "2 Bones and
    // 5 gold".
    Tell(id,
         Msg("The $0 dropped $1.", Of(kind->second), List(std::move(fell))));
  }
}

Position World::PlaceNear(Position around) {
  const float turn = std::uniform_real_distribution(
      0.0f, 2.0f * std::numbers::pi_v<float>)(random_);
  Position at = around;
  for (int place = 0; place < kMostPlaces; ++place) {
    const float angle = turn + static_cast<float>(place) * kGoldenAngle;
    const float out = kApart * std::sqrt(static_cast<float>(place) + 1.0f);
    at = around;
    Walk(terrain_, at, InsideEdge(terrain_, around.x + std::cos(angle) * out),
         InsideEdge(terrain_, around.z + std::sin(angle) * out), &built_);
    const bool free =
        std::ranges::none_of(drops_.all(), [&at](const auto& drop) {
          const Position& other = drop.second.at;
          return other.storey == at.storey &&
                 std::hypot(other.x - at.x, other.z - at.z) < kApart * 0.8f;
        });
    if (free) {
      break;
    }
  }
  return at;
}

uint32_t World::Give(Inventory& bag, uint32_t item, uint32_t count) {
  const auto found = content_->items.by_id.find(item);
  if (found == content_->items.by_id.end()) {
    return 0;
  }
  const uint32_t each = StackSize(found->second) > 1 ? count : 1;
  uint32_t fitted = 0;
  for (uint32_t made = 0; made < count; made += each) {
    fitted += each - bag.Add(content_->items, Fresh(found->second, each));
  }
  return fitted;
}

items::Stack World::Fresh(const items::Item& item, uint32_t count) {
  items::Stack stack;
  stack.set_item(item.id());
  stack.set_count(count);
  if (StackSize(item) == 1) {
    stack.set_serial(NewSerial());
  }
  for (const items::Roll& roll : item.rolls()) {
    items::Modifier* rolled = stack.add_rolls();
    rolled->set_stat(roll.stat());
    rolled->set_amount(
        std::uniform_int_distribution(roll.min(), roll.max())(random_));
  }
  return stack;
}

}  // namespace nanommo
