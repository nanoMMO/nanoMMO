#include "server/world/bags.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <optional>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "common/protocol/drops.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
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

absl::Status Bags::Move(uint32_t id, const protocol::Place& from,
                        const protocol::Place& to, uint32_t count) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to move it."));
  }
  if (trading_.Holds(id, from) || trading_.Holds(id, to)) {
    return Offered();
  }
  Player& player = found->second;
  const absl::Status moved =
      player.inventory.Move(scene_.content().items, from, to, count);
  if (moved.ok() && (from.has_worn() || to.has_worn())) {
    scene_.Dress(player);
  }
  return moved;
}

absl::Status Bags::Destroy(uint32_t id, const protocol::Place& place) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to throw it away."));
  }
  if (trading_.Holds(id, place)) {
    return Offered();
  }
  Player& player = found->second;
  const absl::Status destroyed = player.inventory.Destroy(place);
  if (destroyed.ok() && place.has_worn()) {
    scene_.Dress(player);
  }
  return destroyed;
}

absl::Status Bags::Drop(uint32_t id, const protocol::Place& place) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to drop it."));
  }
  if (trading_.Holds(id, place)) {
    return Offered();
  }
  Player& player = found->second;
  // Floats up from a diver.
  Position at = At(player);
  at.height = {};
  Dropped dropped{.at = at,
                  .fell = scene_.clock(),
                  .expires = scene_.clock() + kGroundTime,
                  .unsaved = id};
  if (const items::Stack* stack = player.inventory.At(place)) {
    dropped.stack = *stack;
  }
  const absl::Status destroyed = player.inventory.Destroy(place);
  if (!destroyed.ok()) {
    return destroyed;
  }
  if (place.has_worn()) {
    scene_.Dress(player);
  }
  drops_.Add(std::move(dropped));
  return absl::OkStatus();
}

absl::Status Bags::PickUp(uint32_t id, uint32_t drop) {
  const auto player = scene_.players().find(id);
  const Dropped* dropped = drops_.Find(drop);
  if (player == scene_.players().end() || dropped == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  if (player->second.motion == Motion::kDead) {
    return Dead();
  }
  if (!scene_.Reaches(At(player->second), dropped->at, kTalkReach)) {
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

absl::Status Bags::PickUpAll(uint32_t id) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end()) {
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
        !scene_.Reaches(At(player->second), dropped.at, kGatherReach)) {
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

absl::Status Bags::Use(uint32_t id, uint32_t slot) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to use it."));
  }
  Player& player = found->second;
  const protocol::Place place = InBag(slot);
  if (trading_.Holds(id, place)) {
    return Offered();
  }
  const items::Stack* stack = player.inventory.At(place);
  if (stack == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  const auto item = scene_.content().items.by_id.find(stack->item());
  if (item == scene_.content().items.by_id.end()) {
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
  scene_.Heal(id, player, static_cast<int>(use.heal()));
  if (use.lasts_ms() > 0) {
    player.boosts[item->first] = std::chrono::milliseconds(use.lasts_ms());
    scene_.Dress(player);
  }
  if (use.cooldown_ms() > 0) {
    player.item_cooldowns[item->first] =
        std::chrono::milliseconds(use.cooldown_ms());
  }
  Event& used = scene_.Record(Event::Kind::kUse, id, player);
  used.item = item->first;
  used.count = 1;
  return player.inventory.TakeOne(place);
}

absl::Status Bags::Drink(uint32_t id) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to use it."));
  }
  const Player& player = found->second;
  const auto potion = [&](auto ready) {
    return PotionFor(scene_.content().items, player.inventory.items(),
                     MaxHealthOf(player) - player.health, ready);
  };
  std::optional<uint32_t> slot = potion([&](uint32_t held, uint32_t item) {
    return !trading_.Holds(id, InBag(held)) &&
           !player.item_cooldowns.contains(item);
  });
  if (!slot) {
    // Use() says why it's refused.
    slot = potion([](uint32_t, uint32_t) { return true; });
  }
  if (!slot) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's no healing potion in your bag."));
  }
  return Use(id, *slot);
}

absl::Status Bags::ReserveGuildFee(uint32_t id) {
  return scene_.players().at(id).inventory.ReserveGold(
      scene_.content().guilds.founding_gold());
}

void Bags::SettleGuildFee(uint32_t id, bool founded) {
  scene_.players().at(id).inventory.SettleGold(founded);
}

absl::Status Bags::Deliver(uint32_t id, uint32_t item, uint32_t count,
                           uint32_t price) {
  const auto player = scene_.players().find(id);
  const auto bought = scene_.content().items.by_id.find(item);
  if (player == scene_.players().end() ||
      bought == scene_.content().items.by_id.end()) {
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
  if (scene_.Give(bag, item, count) < count) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full, so a delivery of $0 from the webshop "
                       "waits until there's room.",
                       Of(bought->second, count)));
  }
  player->second.inventory = std::move(bag);
  scene_.Tell(id, Msg("A delivery from the webshop, $0, for $1.",
                      Of(bought->second, count), Gold(price)));
  return absl::OkStatus();
}

absl::Status Bags::PutInBank(uint32_t id, uint32_t guild, uint32_t gold) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end() || gold == 0) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("Say how many aurei."));
  }
  return player->second.inventory.PutInBank(guild, gold);
}

absl::Status Bags::PayOut(uint32_t id, uint64_t payout, uint32_t gold) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end()) {
    return absl::NotFoundError("no such player");
  }
  Inventory& bag = player->second.inventory;
  const uint32_t before = bag.gold();
  if (!bag.TakePayout(payout, gold)) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("You can't carry the $0 from the guild's bank, so it "
                       "waits until there's room.",
                       Gold(gold)));
  }
  if (bag.gold() != before) {
    scene_.Tell(id, Msg("You got $0 from the guild's bank.", Gold(gold)));
  }
  return absl::OkStatus();
}

void Bags::Settle(uint32_t id, const std::set<uint64_t>& moves) {
  if (const auto player = scene_.players().find(id);
      player != scene_.players().end()) {
    player->second.inventory.Settle(moves);
  }
}

void Bags::ResaveBankMoves(uint32_t id) {
  if (const auto player = scene_.players().find(id);
      player != scene_.players().end() &&
      player->second.inventory.items().bank_moves_size() > 0) {
    player->second.inventory.Touch();
  }
}

void Bags::Loot(uint32_t id, const Player& player, uint32_t monster_id,
                const Monster& monster) {
  const auto kind = scene_.content().monsters.kinds.find(monster.kind);
  if (kind == scene_.content().monsters.kinds.end()) {
    return;
  }
  Position around = At(monster);
  if (monster.boss()) {
    const float dx = player.x - around.x;
    const float dz = player.z - around.z;
    const float away = std::max(std::hypot(dx, dz), 0.01f);
    const float share = std::min(kHeap / away, 1.0f);
    Walk(scene_.ground(), around, around.x + dx * share, around.z + dz * share,
         &scene_.built());
  }
  const auto leave = [&](Dropped dropped) {
    dropped.at = PlaceNear(around);
    dropped.owner = id;
    dropped.monster = monster_id;
    dropped.kind = monster.kind;
    dropped.fell = scene_.clock();
    dropped.expires = scene_.clock() + kLootTime;
    drops_.Add(std::move(dropped));
  };
  std::vector<Part> fell;
  for (const monsters::Drop& drop : kind->second.loot()) {
    const auto item = scene_.content().items.by_id.find(drop.item());
    if (item == scene_.content().items.by_id.end() ||
        !std::bernoulli_distribution(drop.chance())(scene_.rng())) {
      continue;
    }
    const uint32_t least = std::max(drop.min(), 1u);
    const uint32_t count = std::uniform_int_distribution(
        least, std::max(drop.max(), least))(scene_.rng());
    const uint32_t each = StackSize(item->second) > 1 ? count : 1;
    for (uint32_t made = 0; made < count; made += each) {
      leave({.stack = scene_.Fresh(item->second, each)});
    }
    fell.push_back(Of(item->second, count));
  }
  if (const monsters::Gold& gold = kind->second.gold(); gold.max() > 0) {
    uint32_t coins =
        std::uniform_int_distribution(gold.min(), gold.max())(scene_.rng());
    if (monster.corrupted) {
      coins = Times(coins, scene_.content().corruption.creatures().reward());
    }
    if (coins > 0) {
      leave({.gold = coins});
      fell.push_back(Gold(coins));
    }
  }
  if (!fell.empty()) {
    // Translators: $0 is a monster, and $1 what it dropped, as "2 Bones and
    // 5 gold".
    scene_.Tell(
        id, Msg("The $0 dropped $1.", Of(kind->second), List(std::move(fell))));
  }
}

std::vector<protocol::GroundItem> Bags::Near(uint32_t id) const {
  std::vector<protocol::GroundItem> seen;
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end()) {
    return seen;
  }
  for (const auto& [drop, dropped] : drops_.all()) {
    if (Distance(player->second, dropped.at) <= kGroundSight) {
      seen.push_back(Shown(drop, dropped));
    }
  }
  return seen;
}

protocol::GroundItem Bags::Shown(uint32_t drop, const Dropped& dropped) const {
  protocol::GroundItem shown;
  shown.set_id(drop);
  if (dropped.stack.item() != 0) {
    *shown.mutable_stack() = dropped.stack;
    shown.mutable_stack()->clear_serial();
  }
  shown.set_gold(dropped.gold);
  Put(shown, dropped.at);
  const std::chrono::nanoseconds age = scene_.clock() - dropped.fell;
  if (age < kOwnersTime) {
    shown.set_owner(dropped.owner);
  }
  if (age < kFall) {
    shown.set_monster(dropped.monster);
  }
  shown.set_age(static_cast<uint32_t>(age / std::chrono::milliseconds(100)));
  return shown;
}

absl::Status Bags::MayTake(uint32_t id, const Dropped& dropped) const {
  // Another player's bag could be saved with it before the thrower's is saved
  // without it.
  if (dropped.unsaved != 0 && dropped.unsaved != id) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  const std::chrono::nanoseconds left =
      dropped.fell + kOwnersTime - scene_.clock();
  if (dropped.owner == 0 || dropped.owner == id ||
      left <= std::chrono::nanoseconds::zero()) {
    return absl::OkStatus();
  }
  // Translators: $0 is how long, as "30 seconds".
  return Refusal(absl::StatusCode::kPermissionDenied,
                 Msg("Somebody else earned that. Others can take it in $0.",
                     InWords(std::chrono::ceil<std::chrono::seconds>(left))));
}

std::optional<Part> Bags::Take(uint32_t id, Player& player, uint32_t drop) {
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
  const uint32_t left =
      player.inventory.Add(scene_.content().items, dropped.stack);
  if (left < count && dropped.kind != 0) {
    Event& looted = scene_.Record(Event::Kind::kLoot, id, player);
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
  return Of(scene_.content().items, dropped.stack.item(), left);
}

Position Bags::PlaceNear(Position around) {
  const float turn = std::uniform_real_distribution(
      0.0f, 2.0f * std::numbers::pi_v<float>)(scene_.rng());
  Position at = around;
  for (int place = 0; place < kMostPlaces; ++place) {
    const float angle = turn + static_cast<float>(place) * kGoldenAngle;
    const float out = kApart * std::sqrt(static_cast<float>(place) + 1.0f);
    at = around;
    const Position to = scene_.ground().Inside(
        around.x + std::cos(angle) * out, around.z + std::sin(angle) * out);
    Walk(scene_.ground(), at, to.x, to.z, &scene_.built());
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

}  // namespace nanommo
