#include "server/world/world.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <deque>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "tracy/Tracy.hpp"

#include "common/content/campus.h"
#include "common/content/factions.h"
#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/net/interest.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/monsters.h"

namespace nanommo {

namespace {

// For the monster a player picked, wherever it is.
constexpr float kAnyDistance = std::numeric_limits<float>::infinity();

// Two monsters after players keep this share of their mean reach between
// them, which leaves room round a player for a ring of them.
constexpr float kSpreadRoom = 0.7f;

// The most a monster is moved aside in a tick, which keeps the spreading a
// shuffle and not a jump.
constexpr float kMostSpread = 0.25f;

float Distance(const Player& player, const Monster& monster) {
  return std::hypot(monster.x - player.x, monster.z - player.z);
}

float Distance(const Player& a, const Player& b) {
  return std::hypot(b.x - a.x, b.z - a.z);
}

float Distance(const Player& player, Position place) {
  return std::hypot(place.x - player.x, place.z - player.z);
}

// Where the unit is, a monster or a player, by its id among them, while it's
// alive and within reach of the player, or nothing.
template <typename Unit>
std::optional<Position> Within(const IdMap<Unit>& units, uint32_t id,
                               const Player& player, float reach) {
  const auto found = units.find(id);
  if (found == units.end() || found->second.motion == Motion::kDead ||
      Distance(player, found->second) > reach) {
    return std::nullopt;
  }
  return Position{.x = found->second.x, .z = found->second.z};
}

// What's offered in a trade stays where it is until the trade's over, as the
// trade takes it from there.
absl::Status Offered() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while it's offered in your trade."));
}

// Why a player who's dead can't.
absl::Status Dead() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while you're dead."));
}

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

// Whether the unit, a monster or a duel's opponent, is within the slice in
// front of the player, as wide as the arc, in degrees. Without one, it's all
// the way round.
template <typename Unit>
bool InArc(const Player& player, const Unit& unit, float arc) {
  if (arc <= 0.0f) {
    return true;
  }
  const float toward = std::atan2(unit.x - player.x, unit.z - player.z);
  const float off =
      std::remainder(toward - player.yaw, 2.0f * std::numbers::pi_v<float>);
  return std::abs(off) <= arc / 2.0f * std::numbers::pi_v<float> / 180.0f;
}

// Whether the monster's health has fallen to the phase's share of its most.
bool FallenTo(const Monster& monster, const monsters::Phase& phase) {
  return monster.health * 100 <=
         monster.max_health * static_cast<int>(phase.health());
}

void RunDown(std::map<uint32_t, std::chrono::nanoseconds>& cooldowns,
             std::chrono::nanoseconds time) {
  for (auto it = cooldowns.begin(); it != cooldowns.end();) {
    it->second -= time;
    it = it->second <= std::chrono::nanoseconds::zero() ? cooldowns.erase(it)
                                                        : std::next(it);
  }
}

void Add(Stats& stats, const items::Modifier& modifier) {
  switch (modifier.stat()) {
    case items::STAT_DAMAGE:
      stats.damage += modifier.amount();
      break;
    case items::STAT_HEALTH:
      stats.health += modifier.amount();
      break;
    case items::STAT_ARMOUR:
      stats.armour += modifier.amount();
      break;
    default:
      break;
  }
}

// "A", "A and B", or "A, B and C", of one thing or more, in the client's
// language too: from the end, the last two in a sentence, and each before
// them in a sentence with the rest.
Part List(std::vector<Part> things) {
  Part list = std::move(things.back());
  things.pop_back();
  if (!things.empty()) {
    // Translators: The last two of a list, such as what a monster dropped.
    list = Of(Msg("$0 and $1", std::move(things.back()), std::move(list)));
    things.pop_back();
  }
  while (!things.empty()) {
    // Translators: One of a list, and the rest of it after a comma.
    list = Of(Msg("$0, $1", std::move(things.back()), std::move(list)));
    things.pop_back();
  }
  return list;
}

// So much gold, as loot.
Part Gold(uint32_t gold) { return Of(MsgN("$0 gold", "$0 gold", gold, gold)); }

}  // namespace

int MaxHealthOf(const Player& player) {
  return MaxHealth(LevelFor(player.experience).number) + player.stats.health;
}

namespace {

// Adds to the player's experience, and heals them fully as they reach a new
// level. Returns whether they did. A boss's helpers who died in the fight get
// their share too, and come back at full health anyway.
bool Gain(Player& player, uint32_t experience) {
  const int level = LevelFor(player.experience).number;
  player.experience += experience;
  if (LevelFor(player.experience).number > level) {
    if (player.motion != Motion::kDead) {
      player.health = MaxHealthOf(player);
    }
    return true;
  }
  return false;
}

// Their level in the profession, from their experience in it.
int LevelIn(const Player& player, recipes::Profession profession) {
  const auto found = player.professions.find(profession);
  const uint32_t experience =
      found != player.professions.end() ? found->second : 0;
  return LevelFor(experience).number;
}

// What the water of the player's land gives at their level in fishing, the
// catches with a weight from the land's biome.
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

// A profession's name, which the client translates.
Part Of(recipes::Profession profession) {
  switch (profession) {
    case recipes::WEAPONSMITHING:
      return Of(Msg("Weaponsmithing"));
    case recipes::ALCHEMY:
      return Of(Msg("Alchemy"));
    case recipes::FISHING:
      return Of(Msg("Fishing"));
    default:
      return Of(Msg("Armoursmithing"));
  }
}

// "30 seconds", "a minute" or "2 minutes".
Sentence InWords(std::chrono::nanoseconds time) {
  const auto seconds = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::seconds>(time).count());
  // Translators: How long until a boss rises again.
  if (seconds % 60 != 0) {
    return MsgN("$0 second", "$0 seconds", seconds, seconds);
  }
  // Translators: How long until a boss rises again.
  return MsgN("a minute", "$0 minutes", seconds / 60, seconds / 60);
}

}  // namespace

Part Of(const Npc& npc) {
  protocol::Arg arg;
  arg.set_npc(npc.kind);
  return {.arg = std::move(arg), .english = npc.name};
}

uint32_t MainHandOf(const Player& player) {
  const items::Stack* held = player.inventory.At(Worn(items::SLOT_MAIN_HAND));
  return held != nullptr ? held->item() : 0;
}

std::vector<uint32_t> WornOf(const Player& player) {
  std::vector<uint32_t> worn;
  for (const items::Slot slot :
       {items::SLOT_OFF_HAND, items::SLOT_HEAD, items::SLOT_BODY,
        items::SLOT_LEGS, items::SLOT_FEET, items::SLOT_PET,
        items::SLOT_BACK, items::SLOT_MOUNT}) {
    if (slot == items::SLOT_MOUNT && !player.riding) {
      continue;
    }
    if (const items::Stack* item = player.inventory.At(Worn(slot))) {
      worn.push_back(item->item());
    }
  }
  return worn;
}

World::World(uint32_t seed, Terrain terrain,
             std::shared_ptr<const Content> content,
             std::shared_ptr<Paths> paths)
    : terrain_(std::move(terrain)),
      content_(std::move(content)),
      paths_(paths != nullptr ? std::move(paths)
                              : std::make_shared<Paths>(terrain_)),
      random_(seed) {}

World::~World() = default;
World::World(World&&) noexcept = default;
World& World::operator=(World&&) noexcept = default;

void World::Join(uint32_t id, Player player) {
  // What they picked, the way they walked, and what they were making, were
  // another land's.
  player.target = 0;
  player.target_player = 0;
  player.way.clear();
  player.crafting = 0;
  player.fishing.reset();
  // Saved somewhere that's sea now, such as on a terrain from another seed.
  if (!terrain_.Walkable(player.x.metres(), player.z.metres())) {
    player.x = 0.0f;
    player.z = 0.0f;
  }
  // A bag that's never had a revision has never been anyone's: a new player,
  // or one from before bags, gets the kit, once, which a trip through a gate
  // doesn't give them again.
  const ItemTable& items = content_->items;
  if (player.inventory.revision() == 0) {
    for (const items::Stack& stack : items.starting) {
      if (!player.inventory.Wear(items, stack)) {
        player.inventory.Add(items, stack);
      }
    }
  }
  // The kit's items get their serials here, and so do those from before
  // serials, the first time they're back.
  player.inventory.Number(items);
  Dress(player);
  // Zero when none was saved, as for a player from before we kept health.
  if (player.health <= 0) {
    player.health = MaxHealthOf(player);
  }
  player.skills.insert(content_->skills.starting.begin(),
                       content_->skills.starting.end());
  players_.insert_or_assign(id, std::move(player));
}

void World::Leave(uint32_t id) {
  // Both have to be here to trade, or to duel.
  const Part gone = Name(players_.at(id).name);
  if (const uint32_t other = trades_.End(id); other != 0) {
    Tell(other, Msg("$0 has gone, so the trade's off.", gone));
  }
  if (const uint32_t other = duels_.End(id); other != 0) {
    Tell(other, Msg("$0 has gone, so the duel's off.", gone));
  }
  players_.erase(id);
  history_.Leave(id);
}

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
  Dropped dropped{.expires = clock_ + kGroundTime};
  if (const items::Stack* stack = player.inventory.At(place)) {
    *dropped.item.mutable_stack() = *stack;
  }
  const absl::Status destroyed = player.inventory.Destroy(place);
  if (!destroyed.ok()) {
    return destroyed;
  }
  if (place.has_worn()) {
    Dress(player);
  }
  dropped.item.set_id(next_ground_);
  Put(dropped.item, {.x = player.x, .z = player.z});
  ground_[next_ground_++] = std::move(dropped);
  return absl::OkStatus();
}

absl::Status World::PickUpItem(uint32_t id, uint32_t ground) {
  const auto player = players_.find(id);
  const auto dropped = ground_.find(ground);
  if (player == players_.end() || dropped == ground_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
  }
  protocol::GroundItem& item = dropped->second.item;
  if (Distance(player->second, PositionOf(item)) > kTalkReach) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to pick that up."));
  }
  const uint32_t count = CountOf(item.stack());
  const uint32_t left =
      player->second.inventory.Add(content_->items, item.stack());
  if (left == count) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full. Make room for $0 first.",
                       Of(content_->items, item.stack().item(), count)));
  }
  if (left == 0) {
    ground_.erase(dropped);
  } else {
    item.mutable_stack()->set_count(left);
  }
  return absl::OkStatus();
}

std::vector<protocol::GroundItem> World::GroundNear(uint32_t id) const {
  std::vector<protocol::GroundItem> seen;
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return seen;
  }
  for (const auto& [ground, dropped] : ground_) {
    if (Distance(player->second, PositionOf(dropped.item)) <= kGroundSight) {
      seen.push_back(dropped.item);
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
  // The same check as once it's made, so that it says now what's missing.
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

absl::Status World::AskToTrade(uint32_t id, std::string_view name) {
  const auto player = players_.find(id);
  const auto other = std::ranges::find_if(players_, [name](const auto& entry) {
    return absl::EqualsIgnoreCase(entry.second.name, name);
  });
  if (player == players_.end() || other == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody of that name is here."));
  }
  if (other == player) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("You can't trade with yourself."));
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (Distance(player->second, other->second) > kTradeReach) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to trade with $0.", asked));
  }
  if (trades_.With(id) != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're trading already."));
  }
  if (trades_.With(other->first) != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 is trading with someone already.", asked));
  }
  if (!trades_.Ask(id, other->first)) {
    // Translators: /trade is the chat's command, which stays as it is.
    Tell(other->first,
         Msg("$0 asks to trade. Type /trade $0 to say yes.", asker));
    Tell(id, Msg("You asked $0 to trade.", asked));
  } else {
    // A trade holds what each offers, which may be what they're making
    // something from, so both stop.
    Interrupt(id, player->second);
    Interrupt(other->first, other->second);
  }
  return absl::OkStatus();
}

absl::Status World::OfferToTrade(uint32_t id,
                                 const protocol::TradeOffer& offer) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to trade."));
  }
  return trades_.Offer(id, player->second.inventory, content_->items, offer);
}

absl::StatusOr<uint32_t> World::ReadyToTrade(uint32_t id, bool ready,
                                             uint32_t revision) {
  const uint32_t other = trades_.With(id);
  if (other == 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're not trading with anyone."));
  }
  Player& player = players_.at(id);
  Player& them = players_.at(other);
  if (ready && Distance(player, them) > kTradeReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to trade with $0.", Name(them.name)));
  }
  const absl::StatusOr<bool> both = trades_.Ready(id, ready, revision);
  if (!both.ok()) {
    return both.status();
  }
  if (!*both) {
    return 0;
  }
  // Both are ready, so they trade, here and now.
  const absl::Status traded =
      trades_.Complete(id, player.inventory, them.inventory, content_->items);
  if (!traded.ok()) {
    Refuse(other, SentenceOf(traded));
    return traded;
  }
  Tell(id, Msg("You traded with $0.", Name(them.name)));
  Tell(other, Msg("You traded with $0.", Name(player.name)));
  return other;
}

void World::CancelTrade(uint32_t id) {
  if (const uint32_t other = trades_.End(id); other != 0) {
    Tell(other, Msg("$0 called the trade off.", Name(players_.at(id).name)));
  }
}

protocol::Trade World::TradeOf(uint32_t id) const {
  protocol::Trade trade;
  if (const uint32_t other = trades_.With(id); other != 0) {
    trade.set_partner(players_.at(other).name);
    *trade.mutable_yours() = trades_.SideOf(id);
    *trade.mutable_theirs() = trades_.SideOf(other);
    trade.set_revision(trades_.RevisionOf(id));
  }
  return trade;
}

std::set<uint32_t> World::TakeTradeNews() { return trades_.TakeNews(); }

absl::Status World::AskToDuel(uint32_t id, std::string_view name) {
  const auto player = players_.find(id);
  const auto other = std::ranges::find_if(players_, [name](const auto& entry) {
    return absl::EqualsIgnoreCase(entry.second.name, name);
  });
  if (player == players_.end() || other == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody of that name is here."));
  }
  if (other == player) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("You can't duel yourself."));
  }
  // Asking back the one who asked is a yes.
  if (const Duels::Duel* duel = duels_.Of(id);
      duel != nullptr && duel->state == Duels::State::kAsked &&
      duel->challenged == id && duel->challenger == other->first) {
    return AnswerDuel(id, true);
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (Distance(player->second, other->second) > Duels::kReach) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to duel $0.", asked));
  }
  if (duels_.Of(id) != nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're in a duel already."));
  }
  if (duels_.Of(other->first) != nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 is in a duel already.", asked));
  }
  duels_.Ask(id, other->first);
  // Translators: /duel yes is the chat's command, which stays as it is.
  Tell(other->first,
       Msg("$0 asks you to duel. Type /duel yes to say yes.", asker));
  Tell(id, Msg("You asked $0 to duel.", asked));
  return absl::OkStatus();
}

absl::Status World::AnswerDuel(uint32_t id, bool yes) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr || duel->challenged != id ||
      duel->state != Duels::State::kAsked) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody's asked you to duel."));
  }
  const uint32_t asker = duel->challenger;
  const Player& challenger = players_.at(asker);
  const Player& player = players_.at(id);
  if (!yes) {
    duels_.End(id);
    Tell(asker, Msg("$0 said no to a duel.", Name(player.name)));
    return absl::OkStatus();
  }
  // They may have walked apart while the ask waited.
  if (Distance(player, challenger) > Duels::kReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to duel $0.", Name(challenger.name)));
  }
  duels_.Accept(id, {.x = challenger.x, .z = challenger.z});
  // Both stop what they were making, to fight.
  Interrupt(id, players_.at(id));
  Interrupt(asker, players_.at(asker));
  return absl::OkStatus();
}

absl::Status World::Yield(uint32_t id) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're not in a duel."));
  }
  if (duel->state == Duels::State::kFighting) {
    Lose(id);
    return absl::OkStatus();
  }
  const uint32_t other = duels_.End(id);
  Tell(other, Msg("$0 called the duel off.", Name(players_.at(id).name)));
  return absl::OkStatus();
}

uint32_t World::CallOffDuel(uint32_t id) { return duels_.End(id); }

protocol::Duel World::DuelOf(uint32_t id) const {
  protocol::Duel shown;
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return shown;
  }
  const uint32_t other = duel->Against(id);
  shown.set_opponent(players_.at(other).name);
  shown.set_opponent_id(other);
  switch (duel->state) {
    case Duels::State::kAsked:
      shown.set_state(duel->challenger == id ? protocol::DUEL_ASKING
                                             : protocol::DUEL_ASKED);
      return shown;
    case Duels::State::kCountdown:
      shown.set_state(protocol::DUEL_COUNTDOWN);
      shown.set_countdown(static_cast<uint32_t>(
          std::chrono::duration_cast<std::chrono::milliseconds>(duel->left)
              .count()));
      break;
    case Duels::State::kFighting:
      shown.set_state(protocol::DUEL_FIGHTING);
      break;
  }
  *shown.mutable_flag() = ToProtocol(duel->flag);
  return shown;
}

std::set<uint32_t> World::TakeDuelNews() { return duels_.TakeNews(); }

void World::SetGuild(uint32_t id, uint32_t guild) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    found->second.guild = guild;
  }
}

void World::SetWars(const std::vector<War>& wars) {
  wars_.clear();
  for (const War& war : wars) {
    wars_[war.challenger] = war;
    wars_[war.challenged] = war;
  }
}

bool Rivals(const Player& player, const Player& other) {
  // Outside it, factions are friends.
  return Lands()[player.land].battle && player.faction != 0 &&
         other.faction != 0 && player.faction != other.faction;
}

bool World::Hostile(uint32_t id, uint32_t other) const {
  const auto player = players_.find(id);
  const auto them = players_.find(other);
  if (player == players_.end() || them == players_.end() || other == id) {
    return false;
  }
  return other == duels_.Opponent(id) ||
         WarBetween(player->second, them->second) != nullptr ||
         Rivals(player->second, them->second);
}

const War* World::WarBetween(const Player& player, const Player& other) const {
  // Nobody's at war with a player in no guild, whose guild is 0.
  const auto war = wars_.find(player.guild);
  if (war == wars_.end() || war->second.Against(player.guild) != other.guild) {
    return nullptr;
  }
  return &war->second;
}

std::vector<WarKill> World::TakeWarKills() {
  return std::exchange(war_kills_, {});
}

std::vector<BattleKill> World::TakeBattleKills() {
  return std::exchange(battle_kills_, {});
}

void World::Dress(Player& player) const {
  const items::Weapon* before = player.stats.weapon;
  // Whether the skill they're using has landed its first blow, with the
  // weapon they held for it.
  bool landed = false;
  if (player.motion == Motion::kSkill) {
    const skills::Effect& effect = player.effect;
    const uint32_t first =
        effect.blows_size() > 0 ? effect.blows(0).at_ms() : effect.hit_ms();
    landed = player.cast >= std::chrono::milliseconds(first);
  }
  player.stats = {};
  for (const auto& [slot, stack] : player.inventory.items().worn()) {
    const auto item = content_->items.by_id.find(stack.item());
    if (item == content_->items.by_id.end()) {
      continue;
    }
    for (const items::Modifier& modifier : item->second.equip().modifiers()) {
      Add(player.stats, modifier);
    }
    for (const items::Modifier& roll : stack.rolls()) {
      Add(player.stats, roll);
    }
    if (slot == items::SLOT_MAIN_HAND && item->second.has_weapon()) {
      player.stats.weapon = &item->second.weapon();
    }
    if (player.riding && item->second.has_mount()) {
      player.stats.pace = {.walk = item->second.mount().walk(),
                           .run = item->second.mount().run()};
    }
    // A second weapon, in the off hand, adds half its damage.
    if (slot == items::SLOT_OFF_HAND && item->second.has_weapon()) {
      player.stats.damage +=
          static_cast<int>(item->second.weapon().damage()) / 2;
    }
  }
  for (const auto& boost : player.boosts) {
    const auto item = content_->items.by_id.find(boost.first);
    if (item == content_->items.by_id.end()) {
      continue;
    }
    for (const items::Modifier& modifier : item->second.use().modifiers()) {
      Add(player.stats, modifier);
    }
  }
  // Less to wear can mean less health, and putting a weapon away ends its swing
  // before the blow lands. After the blow the swing plays out as it began, or
  // swapping the weapon would cut it short for a quicker next swing.
  player.health = std::min(player.health, MaxHealthOf(player));
  if (player.motion == Motion::kSkill && player.stats.weapon != before &&
      !landed && player.effect.weapon()) {
    player.motion = Motion::kIdle;
  }
}

uint32_t World::Spawn(Monster monster) {
  monster.home_x = monster.x;
  monster.home_z = monster.z;
  monster.health = monster.max_health;
  // A rest of its own, so that the monsters don't all set off together.
  monster.rest = RandomRest(random_);
  const uint32_t id = NextId();
  monsters_.insert_or_assign(id, std::move(monster));
  return id;
}

uint32_t World::NextId() { return next_monster_++; }

void World::ResetField() {
  // What was on the field before goes, with each unit, and the new ones have
  // new ids, so that no client takes one for another.
  field_ = std::make_unique<Field>();
  for (const campus::Point& point : content_->campus.points()) {
    Raise(point, 0);
  }
  // And each base's towers, whole, which stand where they are and fight
  // nobody, so they're no monsters.
  entt::registry& units = field_->units();
  for (const campus::Tower& tower : content_->campus.towers()) {
    const auto kind = content_->monsters.kinds.find(tower.kind());
    if (kind == content_->monsters.kinds.end()) {
      continue;
    }
    const auto health = static_cast<int>(kind->second.max_health());
    const entt::entity unit = field_->Make(NextId());
    units.emplace<Tower>(unit,
                         Tower{.kind = tower.kind(),
                               .level = static_cast<int>(kind->second.level()),
                               .x = tower.x(),
                               .z = tower.z(),
                               .health = health,
                               .max_health = health});
    units.emplace<Side>(unit, tower.faction());
    units.emplace<Contest>(unit);
  }
}

void World::Raise(const campus::Point& point, uint32_t faction) {
  const auto kind = content_->monsters.kinds.find(
      faction == 0 ? point.warden() : point.guardian());
  if (kind == content_->monsters.kinds.end()) {
    return;
  }
  // A boss, made as the world's monsters are, at home at its standard.
  Monster boss = MonsterOf(kind->second, point.x(), point.z());
  boss.home_x = boss.x;
  boss.home_z = boss.z;
  boss.health = boss.max_health;
  boss.rest = RandomRest(random_);
  entt::registry& units = field_->units();
  const entt::entity unit = field_->Make(NextId());
  units.emplace<Monster>(unit, std::move(boss));
  units.emplace<Holds>(unit, point.id());
  units.emplace<Side>(unit, faction);
  units.emplace<Contest>(unit);
}

std::vector<Capture> World::TakeCaptures() {
  return std::exchange(captures_, {});
}

std::vector<Razing> World::TakeRazings() { return std::exchange(razings_, {}); }

uint32_t World::Spawn(Npc npc) {
  const uint32_t id = next_npc_++;
  npcs_[id] = std::move(npc);
  return id;
}

void World::SetInput(uint32_t id, float x, float z, bool run, bool attack) {
  const auto found = players_.find(id);
  if (found == players_.end() || !std::isfinite(x) || !std::isfinite(z)) {
    return;
  }
  // So that moving diagonally isn't faster, and a modified client can't ask
  // for more speed.
  const float length = std::hypot(x, z);
  if (length > 1.0f) {
    x /= length;
    z /= length;
  }
  found->second.input_x = x;
  found->second.input_z = z;
  found->second.input_run = run;
  found->second.input_attack = attack;
}

void World::Pick(uint32_t id, uint32_t monster, uint32_t player) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  // A player they may hurt goes in place of a monster, and anyone else is
  // nobody.
  const bool hostile = player != 0 && Hostile(id, player);
  found->second.target = hostile ? 0 : monster;
  found->second.target_player = hostile ? player : 0;
}

void World::SetBehind(uint32_t id, std::chrono::nanoseconds behind) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    found->second.behind = behind;
  }
}

void World::Respawn(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion != Motion::kDead ||
      player.respawn > std::chrono::nanoseconds::zero()) {
    return;
  }
  // In Campus Martius, at their faction's base, among their own, and in a
  // lobby, in the middle of its room.
  const Place back =
      Lands()[player.land].battle && built_.walls.empty()
          ? BaseOf(content_->campus, player.faction).value_or(Place{})
          : Place{};
  player.x = back.x;
  player.z = back.z;
  player.motion = Motion::kIdle;
  player.health = MaxHealthOf(player);
}

void World::WalkTo(uint32_t id, Position to) {
  ZoneScoped;
  const auto found = players_.find(id);
  if (found == players_.end() || found->second.motion == Motion::kDead) {
    return;
  }
  Player& player = found->second;
  player.way.clear();
  for (const Place step :
       paths_->Find(PlaceOf({.x = player.x, .z = player.z}), PlaceOf(to))) {
    player.way.push_back(PositionOf(step));
  }
}

absl::Status World::Teleport(uint32_t id, Position to) {
  const auto found = players_.find(id);
  if (found == players_.end() || found->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't go anywhere now."));
  }
  if (!paths_->Open(PlaceOf(to))) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("Nobody can stand there."));
  }
  Player& player = found->second;
  player.x = to.x;
  player.z = to.z;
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
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("That's more gold than can be carried."));
  }
  Tell(id, Msg("You've given yourself $0.", Gold(added)));
  return absl::OkStatus();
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

void World::UseSkill(uint32_t id, uint32_t skill) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    found->second.input_skill = skill;
  }
}

absl::Status World::Design(uint32_t id, const protocol::Design& design) {
  // One part of a kind at most, and an unknown part or a second of a kind
  // makes no skill.
  std::map<skills::Part::Kind, uint32_t> kinds;
  for (const uint32_t part : design.parts()) {
    const auto found = content_->skills.parts.find(part);
    if (found == content_->skills.parts.end() ||
        !kinds.emplace(found->second.kind(), part).second) {
      kinds.clear();
      break;
    }
  }
  const auto player = players_.find(id);
  const auto designed = content_->skills.designs.find(
      DesignedId(kinds[skills::Part::SHAPE], kinds[skills::Part::ELEMENT],
                 kinds[skills::Part::MODIFIER]));
  if (player == players_.end() || designed == content_->skills.designs.end()) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A skill takes a shape, an element and at most one modifier."));
  }
  const uint32_t level = designed->second.level();
  if (LevelFor(player->second.experience).number < static_cast<int>(level)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can design that from level $0.", level));
  }
  if (player->second.skills.contains(designed->first)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've designed that skill already."));
  }
  if (player->second.designs.size() >= kMostDesigns) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("You have as many designed skills as you can keep."));
  }
  // Words of letters, as a guild's name is.
  const std::string& name = design.name();
  const bool letters = std::ranges::all_of(name, [](char c) {
    return c == ' ' || absl::ascii_isalpha(static_cast<unsigned char>(c));
  });
  if (!letters || name.size() < 3 || name.size() > 20 || name.front() == ' ' ||
      name.back() == ' ') {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("A skill's name is 3 to 20 letters and spaces."));
  }
  player->second.skills.insert(designed->first);
  player->second.designs[designed->first] = name;
  Tell(id, Msg("You've designed $0.", Name(name)));
  return absl::OkStatus();
}

absl::Status World::Learn(uint32_t id, uint32_t npc, uint32_t skill) {
  const auto player = players_.find(id);
  const auto trainer = npcs_.find(npc);
  const auto taught = content_->skills.by_id.find(skill);
  if (player == players_.end() || trainer == npcs_.end() ||
      !trainer->second.teaches.contains(skill) ||
      taught == content_->skills.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here teaches that."));
  }
  if (std::hypot(trainer->second.x - player->second.x,
                 trainer->second.z - player->second.z) > kTalkReach) {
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

absl::Status World::Buy(uint32_t id, uint32_t npc, uint32_t item) {
  const auto player = players_.find(id);
  const auto merchant = npcs_.find(npc);
  const auto sold = content_->items.by_id.find(item);
  if (player == players_.end() || merchant == npcs_.end() ||
      !merchant->second.sells.contains(item) ||
      sold == content_->items.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("Nobody here sells that."));
  }
  if (std::hypot(merchant->second.x - player->second.x,
                 merchant->second.z - player->second.z) > kTalkReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to buy from the $0.", Of(merchant->second)));
  }
  const uint32_t price = merchant->second.sells.at(item);
  // On a copy of the bag, so that a refusal leaves the gold where it was.
  Inventory bag = player->second.inventory;
  if (!bag.TakeGold(price).ok()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("The $0 costs $1, and you have less.", Of(sold->second),
                       Gold(price)));
  }
  if (Give(bag, item, 1) == 0) {
    return Refusal(
        absl::StatusCode::kResourceExhausted,
        Msg("Your bag is full. Make room for $0 first.", Of(sold->second, 1)));
  }
  player->second.inventory = std::move(bag);
  Tell(id, Msg("You bought $0 for $1.", Of(sold->second, 1), Gold(price)));
  return absl::OkStatus();
}

absl::Status World::TakeQuest(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto giver = npcs_.find(npc);
  const auto given = content_->quests.find(quest);
  if (player == players_.end() || giver == npcs_.end() ||
      given == content_->quests.end() ||
      given->second.giver() != giver->second.kind ||
      !Meets(player->second.flags, given->second.needs(),
             given->second.unless())) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here gives that quest."));
  }
  if (std::hypot(giver->second.x - player->second.x,
                 giver->second.z - player->second.z) > kTalkReach) {
    // Translators: $0 is an NPC, as "Guard".
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(giver->second)));
  }
  if (player->second.quests.contains(quest)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're on $0 already.", Of(given->second)));
  }
  if (player->second.quests_done.contains(quest)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've done $0 already.", Of(given->second)));
  }
  player->second.quests[quest] = 0;
  ++player->second.quests_revision;
  Record(Event::Kind::kTake, id, player->second).quest = quest;
  return absl::OkStatus();
}

absl::Status World::Enlist(uint32_t id, uint32_t npc) {
  const auto player = players_.find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end() ? HeraldOf(content_->factions, herald->second.kind)
                            : nullptr;
  if (player == players_.end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here swears players to a faction."));
  }
  if (std::hypot(herald->second.x - player->second.x,
                 herald->second.z - player->second.z) > kTalkReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  // For now, there's no leaving a faction, nor swearing to another.
  if (const auto sworn = content_->factions.find(player->second.faction);
      sworn != content_->factions.end()) {
    // Translators: $0 is a faction, as "Concordia".
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're sworn to $0 already.", Of(sworn->second)));
  }
  Swear(id, *faction);
  return absl::OkStatus();
}

void World::Swear(uint32_t id, const factions::Faction& faction) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return;
  }
  player->second.faction = faction.id();
  // Translators: $0 is a faction, as "Concordia".
  Tell(id, Msg("You've joined $0.", Of(faction)));
}

absl::Status World::MayMarch(uint32_t id, uint32_t npc) const {
  const auto player = players_.find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end() ? HeraldOf(content_->factions, herald->second.kind)
                            : nullptr;
  if (player == players_.end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here sends players to Campus Martius."));
  }
  if (std::hypot(herald->second.x - player->second.x,
                 herald->second.z - player->second.z) > kTalkReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (player->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're dead."));
  }
  // Each herald sends their own, who fight for their faction there.
  if (player->second.faction != faction->id()) {
    // Translators: $0 is a faction, as "Concordia", and $1 its herald.
    return Refusal(
        absl::StatusCode::kPermissionDenied,
        Msg("Only those sworn to $0 go to Campus Martius with the $1.",
            Of(*faction), Of(herald->second)));
  }
  return absl::OkStatus();
}

absl::Status World::GiveUp(uint32_t id, uint32_t quest) {
  const auto player = players_.find(id);
  if (player == players_.end() || !player->second.quests.contains(quest)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on that quest."));
  }
  player->second.quests.erase(quest);
  ++player->second.quests_revision;
  return absl::OkStatus();
}

absl::Status World::TurnIn(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto giver = npcs_.find(npc);
  const auto given = content_->quests.find(quest);
  if (player == players_.end() || giver == npcs_.end() ||
      given == content_->quests.end() ||
      given->second.giver() != giver->second.kind) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here takes that quest."));
  }
  if (std::hypot(giver->second.x - player->second.x,
                 giver->second.z - player->second.z) > kTalkReach) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(giver->second)));
  }
  const quests::Quest& done = given->second;
  const auto on = player->second.quests.find(quest);
  if (on == player->second.quests.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on $0.", Of(done)));
  }
  if (on->second < done.kill().count()) {
    // Translators: $0 is the quest, $1 how many kills it asks for, and $2 how
    // many there have been.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 asks for $1, and you've killed $2.", Of(done),
                       done.kill().count(), on->second));
  }
  // The prizes go into a copy of the bag, so that it's all of them or none.
  Inventory bag = player->second.inventory;
  std::vector<Part> prizes = {Of(MsgN("$0 experience", "$0 experience",
                                      done.experience(), done.experience()))};
  for (const quests::Prize& prize : done.prizes()) {
    const auto item = content_->items.by_id.find(prize.item());
    if (item == content_->items.by_id.end()) {
      continue;
    }
    if (Give(bag, prize.item(), prize.count()) < prize.count()) {
      return Refusal(absl::StatusCode::kResourceExhausted,
                     Msg("Your bag is full. Make room for the prizes first."));
    }
    prizes.push_back(Of(item->second, prize.count()));
  }
  player->second.inventory = std::move(bag);
  Record(Event::Kind::kTurnIn, id, player->second).quest = quest;
  for (const quests::Prize& prize : done.prizes()) {
    Event& given = Record(Event::Kind::kPrize, id, player->second);
    given.quest = quest;
    given.item = prize.item();
    given.count = prize.count();
  }
  if (Gain(player->second, done.experience())) {
    Record(Event::Kind::kLevel, id, player->second).level =
        static_cast<uint32_t>(LevelFor(player->second.experience).number);
  }
  player->second.quests.erase(on);
  player->second.quests_done.insert(quest);
  player->second.flags.insert(done.sets().begin(), done.sets().end());
  ++player->second.quests_revision;
  // Translators: $0 is the quest, and $1 its prizes, as "100 experience and a
  // Bone".
  Tell(id, Msg("You've done $0, for $1.", Of(done), List(std::move(prizes))));
  return absl::OkStatus();
}

void World::Step(std::chrono::nanoseconds time) {
  ZoneScoped;
  // The time this step takes the world to, as the worlds sent after it will
  // show it.
  clock_ += time;
  std::erase_if(ground_, [this](const auto& dropped) {
    return dropped.second.expires <= clock_;
  });
  for (auto& [id, player] : players_) {
    Act(id, player, time);
  }
  // Called up while the blows land, adds would be hit by the blow that called
  // them, so they come once they've all landed.
  for (const auto& [boss, phase] : std::exchange(calls_, {})) {
    CallAdds(boss, phase);
  }
  // A standard whose boss fell changes hands now, after all the blows, so
  // that its next boss isn't hit by the blow that took it, and a tower that
  // fell is taken.
  if (field_ != nullptr) {
    Settle(time);
    Raze();
  }
  // Who's in each cell, for the monsters, and the field's units, to look
  // round.
  {
    ZoneScopedN("monsters");
    const auto start = std::chrono::steady_clock::now();
    // Nobody's sent what's outside the cells near players, and a monster there
    // has nobody in sight or leash, which lets it think once in kFarTicks with
    // the time missed. A boss thinks per tick, as its whole land hears it rise.
    players_in_.Fill(players_);
    watched_.Fill(players_in_);
    thinking_ = {};
    for (auto& [id, monster] : monsters_) {
      monster.missed += time;
      Burn(id, monster, time);
      const Cell cell = CellOf(monster.x, monster.z);
      if (watched_.contains(cell) || monster.boss() ||
          (steps_ + id) % kFarTicks == 0) {
        // Its sight is metres, so whoever it can see is in its cell or one
        // round it: those are the players it looks at, not everyone in the
        // land.
        Act(monster, Around(players_in_, cell),
            std::exchange(monster.missed, {}));
        ++thinking_.monsters;
      }
    }
    Spread();
    thinking_.took = std::chrono::steady_clock::now() - start;
  }
  // Field units are bosses that think per tick of the players they fight in and
  // round their cell, a guardian those outside its faction. Settle has the
  // fallen, and a boss gone home forgets its foes and restarts its contest.
  if (field_ != nullptr) {
    ZoneScopedN("field");
    const auto start = std::chrono::steady_clock::now();
    field_->units().view<Monster, const Side, Contest>().each(
        [&](Monster& boss, const Side& side, Contest& contest) {
          if (boss.motion == Motion::kDead) {
            return;
          }
          std::vector<uint32_t> around =
              Around(players_in_, CellOf(boss.x, boss.z));
          std::erase_if(around, [&](uint32_t id) {
            return !Fights(side.faction, players_.at(id).faction);
          });
          Act(boss, around, time, side.faction);
          if (boss.threat.empty()) {
            contest.by_faction.clear();
          }
        });
    // And its towers, which think of nothing, mend.
    Mend(time);
    thinking_.field = std::chrono::steady_clock::now() - start;
  }
  ++steps_;
  // An add goes once its boss is back in its first phase, at home or alive
  // again, so that the next fight starts without it.
  monsters_.EraseIf([this](const auto& entry) {
    const uint32_t boss = entry.second.called_by;
    if (boss == 0) {
      return false;
    }
    const auto found = monsters_.find(boss);
    return found == monsters_.end() ||
           (found->second.motion != Motion::kDead && found->second.phase == 0);
  });
  Referee(time);
  for (const auto& [id, player] : players_) {
    history_.Record(id, clock_, {.x = player.x, .z = player.z});
  }
}

void World::Act(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  // Cooldowns run down whatever the player's doing.
  RunDown(player.cooldowns, time);
  RunDown(player.item_cooldowns, time);
  if (player.motion == Motion::kSkill || player.motion == Motion::kDead ||
      !CanRide(player)) {
    Dismount(player);
  }
  const std::size_t boosted = player.boosts.size();
  RunDown(player.boosts, time);
  if (player.boosts.size() < boosted) {
    Dress(player);
  }
  // A fire walked into burns them, which can kill them.
  if (player.motion != Motion::kDead) {
    Scorch(id, player, time);
  }
  // A skill moves them as it goes, and the dead don't move.
  player.steered =
      player.motion == Motion::kSkill || player.motion == Motion::kDead;
  // The dead wait, and then stay down until they ask to come back.
  if (player.motion == Motion::kDead) {
    player.input_skill = 0;
    player.respawn =
        std::max(player.respawn - time, std::chrono::nanoseconds::zero());
    return;
  }
  if (player.motion == Motion::kSkill) {
    const skills::Effect& effect = player.effect;
    const auto before = player.cast;
    player.cast += time;
    Stride(player, effect);
    // A skill without blows of its own lands once, at its hit.
    skills::Blow once;
    once.set_at_ms(effect.hit_ms());
    once.set_push(effect.push());
    const int blows = std::max(effect.blows_size(), 1);
    for (int index = 0; index < blows; ++index) {
      const skills::Blow& blow =
          effect.blows_size() > 0 ? effect.blows(index) : once;
      const std::chrono::milliseconds hit(blow.at_ms());
      const bool armed =
          !effect.weapon() || player.stats.weapon == player.cast_weapon;
      if (before < hit && player.cast >= hit && armed) {
        Land(id, player, effect, blow, index, blows);
      }
    }
    if (player.cast < std::chrono::milliseconds(effect.cast_ms())) {
      return;
    }
    player.motion = Motion::kIdle;
    // A swing that goes on into another leaves a moment to use it.
    const skills::Skill& done = *FindSkill(content_->skills, player.skill);
    player.chain = done.next();
    player.chain_left = std::chrono::milliseconds(done.window_ms());
  }
  player.chain_left =
      std::max(player.chain_left - time, std::chrono::nanoseconds::zero());
  // Space is the skill everyone has, a swing of what they hold, and the next
  // in its chain while there's time to use it.
  if (player.input_attack && player.input_skill == 0) {
    player.input_skill =
        player.chain != 0 &&
                player.chain_left > std::chrono::nanoseconds::zero()
            ? player.chain
            : content_->skills.attack;
  }
  // A skill asked for while the player was busy waits until now, and one they
  // can't use yet goes before it stops what they're doing, which a swing or a
  // skill at one foe does with nobody picked. A swing or a skill at the
  // monster they picked, out of reach, runs them up to it first, unless they
  // walk off themselves.
  if (player.input_skill != 0 &&
      Usable(player, player.input_skill) == nullptr) {
    player.input_skill = 0;
  }
  const bool walking = player.input_x != 0.0f || player.input_z != 0.0f;
  // What they're making goes on while they stand still, and moving, a swing
  // or a skill stops it.
  if (walking || !player.way.empty() || player.input_skill != 0) {
    Interrupt(id, player);
  } else {
    Make(id, player, time);
    Fish(id, player, time);
    // An emote ends with its move, unless they move first.
    if (player.emote_left > std::chrono::nanoseconds::zero()) {
      player.emote_left -= time;
      if (player.emote_left <= std::chrono::nanoseconds::zero()) {
        player.emote = 0;
      }
    }
    if (player.motion == Motion::kSkill) {
      return;
    }
  }
  // The keys, a swing or a skill call off a walk the player asked for.
  if (walking || player.input_skill != 0) {
    player.way.clear();
  }
  if (player.input_skill != 0) {
    const skills::Skill* skill = Usable(player, player.input_skill);
    const skills::Effect effect =
        skill != nullptr ? EffectOf(player, *skill) : skills::Effect();
    const bool far = NeedsTarget(effect) &&
                     Target(player, kAnyDistance).has_value() &&
                     !Target(player, effect.reach()).has_value();
    if (skill != nullptr && !far) {
      player.input_skill = 0;
      Start(player, *skill);
      return;
    }
    if (skill != nullptr && !walking) {
      Approach(player, effect.reach(), time);
      return;
    }
    player.input_skill = 0;
  }
  // A run up that's over leaves no way behind for the next.
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  if (!player.way.empty()) {
    Follow(player, player.way, time);
    return;
  }
  Move(player, time);
}

void World::Move(Player& player, std::chrono::nanoseconds time) {
  Go(player, player.input_x, player.input_z, player.input_run, time);
}

void World::Go(Player& player, float to_x, float to_z, bool run,
               std::chrono::nanoseconds time) {
  Coordinate x = player.x;
  Coordinate z = player.z;
  WalkAlong(terrain_, x, z, to_x, to_z, run,
            std::chrono::duration<float>(time).count(), &built_,
            player.stats.pace);
  // Motion comes from how far it actually went, so that a player pushing
  // against the edge or the sea stands still, instead of walking on the spot.
  const float dx = x - player.x;
  const float dz = z - player.z;
  if (dx == 0.0f && dz == 0.0f) {
    player.motion = Motion::kIdle;
  } else {
    player.motion = run ? Motion::kRun : Motion::kWalk;
    player.yaw = std::atan2(dx, dz);
  }
  player.x = x;
  player.z = z;
}

void World::Follow(Player& player, std::deque<Position>& way,
                   std::chrono::nanoseconds time) {
  player.steered = true;
  const Position next = way.front();
  const float distance = std::hypot(next.x - player.x, next.z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  if (distance > 0.0f) {
    // The last step to each place is shorter, so that it stops there.
    const float share = std::min(distance / step, 1.0f);
    const Coordinate x = player.x;
    const Coordinate z = player.z;
    Go(player, (next.x - x) / distance * share, (next.z - z) / distance * share,
       true, time);
    // Something the squares missed is in the way after all: they stop.
    if (player.x == x && player.z == z) {
      way.clear();
      return;
    }
  }
  if (distance <= step) {
    way.pop_front();
  }
}

void World::Approach(Player& player, float reach,
                     std::chrono::nanoseconds time) {
  player.steered = true;
  const std::optional<Position> to = Target(player, kAnyDistance);
  if (!to) {
    return;
  }
  // Round a tree, a rock or a wall in the way, along the squares' shortest
  // way, found again now and then as what they picked moves.
  const Place from = PlaceOf({.x = player.x, .z = player.z});
  if (!paths_->Clear(from, PlaceOf(*to))) {
    player.chase_left -= time;
    if (player.chase_left <= std::chrono::nanoseconds::zero()) {
      player.chase.clear();
      for (const Place step : paths_->Find(from, PlaceOf(*to))) {
        player.chase.push_back(PositionOf(step));
      }
      player.chase_left = kChaseAgain;
    }
    if (!player.chase.empty()) {
      Follow(player, player.chase, time);
      return;
    }
  }
  player.chase.clear();
  const float distance = std::hypot(to->x - player.x, to->z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  // The last step is shorter, so that it stops within the reach.
  const float share =
      std::clamp((distance - reach * kCloseIn) / step, 0.0f, 1.0f);
  Go(player, (to->x - player.x) / distance * share,
     (to->z - player.z) / distance * share, true, time);
}

std::optional<Position> World::Target(const Player& player, float reach) const {
  if (player.target_player == 0 &&
      (field_ == nullptr || monsters_.contains(player.target))) {
    return Within(monsters_, player.target, player, reach);
  }
  // Or a unit of the field, which is picked as a monster is, by the id the
  // clients know it by, if it's one the player fights: a guardian of their
  // own faction is nobody to them.
  if (player.target_player == 0) {
    const entt::registry& units = field_->units();
    const entt::entity unit = field_->Find(player.target);
    if (unit == entt::null ||
        !Fights(units.get<Side>(unit).faction, player.faction)) {
      return std::nullopt;
    }
    // A boss, or a tower that stands.
    std::optional<Position> at;
    if (const Monster* boss = units.try_get<Monster>(unit)) {
      if (boss->motion != Motion::kDead) {
        at = Position{.x = boss->x, .z = boss->z};
      }
    } else if (const Tower* tower = units.try_get<Tower>(unit);
               tower != nullptr && !units.all_of<Razed>(unit)) {
      at = Position{.x = tower->x, .z = tower->z};
    }
    if (!at || Distance(player, *at) > reach) {
      return std::nullopt;
    }
    return at;
  }
  // A player is where the player saw them, as for their blows, so that's
  // what they aim at, and run up to.
  if (!Within(players_, player.target_player, player, kAnyDistance)) {
    return std::nullopt;
  }
  const Position seen = Seen(player, player.target_player);
  if (Distance(player, seen) > reach) {
    return std::nullopt;
  }
  return seen;
}

Position World::Seen(const Player& player, uint32_t other) const {
  if (player.behind > std::chrono::nanoseconds::zero()) {
    if (const std::optional<Position> then =
            history_.At(other, clock_ - player.behind)) {
      return *then;
    }
  }
  const Player& them = players_.at(other);
  return {.x = them.x, .z = them.z};
}

// Turns the player towards what they picked, if it's within reach. Without
// it, as for a skill all round them, they keep the way they face.
void World::Aim(Player& player, float reach) {
  if (const std::optional<Position> at = Target(player, reach)) {
    player.yaw = std::atan2(at->x - player.x, at->z - player.z);
  }
}

const skills::Skill* World::Usable(const Player& player, uint32_t id) const {
  const skills::Skill* found = FindSkill(content_->skills, id);
  if (found == nullptr || !player.skills.contains(id) ||
      player.cooldowns.contains(id)) {
    return nullptr;
  }
  const skills::Effect& effect = found->effect();
  if ((effect.weapon() && player.stats.weapon == nullptr) ||
      (NeedsTarget(effect) && !Target(player, kAnyDistance).has_value())) {
    return nullptr;
  }
  return found;
}

skills::Effect World::EffectOf(const Player& player,
                               const skills::Skill& skill) const {
  skills::Effect effect = skill.effect();
  const items::Weapon* weapon = player.stats.weapon;
  if (effect.weapon() && weapon != nullptr) {
    const float pace = effect.pace() > 0.0f ? effect.pace() : 1.0f;
    auto paced = [pace](uint32_t whole) {
      return static_cast<uint32_t>(
          std::lround(pace * static_cast<float>(whole)));
    };
    effect.set_reach(weapon->reach());
    effect.set_damage(std::max(paced(weapon->damage()), 1u));
    effect.set_cast_ms(paced(weapon->swing_ms()));
    effect.set_hit_ms(paced(weapon->hit_ms()));
  }
  return effect;
}

void World::Start(Player& player, const skills::Skill& skill) {
  player.motion = Motion::kSkill;
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  player.skill = skill.id();
  player.cast = std::chrono::nanoseconds::zero();
  // Any skill uses up the chain, which the swing's end starts again.
  player.chain = 0;
  ++player.casts;
  player.effect = EffectOf(player, skill);
  player.cast_weapon = player.stats.weapon;
  if (skill.cooldown_ms() > 0) {
    player.cooldowns[skill.id()] =
        std::chrono::milliseconds(skill.cooldown_ms());
  }
  Aim(player, player.effect.reach());
  player.cast_x = player.x;
  player.cast_z = player.z;
}

// Along the way they faced as it started, which Aim turned them to, and like
// a walk where something's in the way.
void World::Stride(Player& player, const skills::Effect& effect) {
  if (effect.strides_size() == 0) {
    return;
  }
  const float ahead = AheadAt(
      effect, std::chrono::duration<float, std::milli>(player.cast).count());
  Walk(terrain_, player.x, player.z,
       InsideEdge(terrain_, player.cast_x + std::sin(player.yaw) * ahead),
       InsideEdge(terrain_, player.cast_z + std::cos(player.yaw) * ahead),
       &built_);
}

void World::Land(uint32_t id, Player& player, const skills::Effect& effect,
                 const skills::Blow& blow, int index, int blows) {
  const int level = LevelFor(player.experience).number;
  if (index == 0) {
    Heal(id, player, static_cast<int>(effect.heal()));
  }
  if (effect.damage() == 0) {
    return;
  }
  // The blows share the damage, and the last takes what doesn't divide. A
  // quick swing takes its share of what the level and the gear add, as it does
  // of the weapon's.
  const float pace =
      effect.weapon() && effect.pace() > 0.0f ? effect.pace() : 1.0f;
  const int total =
      static_cast<int>(effect.damage()) +
      static_cast<int>(std::lround(
          pace * static_cast<float>(ExtraDamage(level) + player.stats.damage)));
  const int damage = total / blows + (index == blows - 1 ? total % blows : 0);
  // A boss on its way home can't be hurt, so that nobody wears it down from
  // past its leash.
  for (auto& [monster_id, monster] : monsters_) {
    if ((effect.all() || monster_id == player.target) &&
        monster.motion != Motion::kDead && !monster.evading &&
        Distance(player, monster) <= effect.reach() &&
        InArc(player, monster, effect.arc())) {
      // A boss stands its ground: a crowd's blows would shove it about, and
      // out of its own leash.
      if (!monster.boss()) {
        Push(player, monster, blow.push());
        Throw(monster, blow.lift());
        monster.chilled = std::max<std::chrono::nanoseconds>(
            monster.chilled, std::chrono::milliseconds(effect.chill_ms()));
      }
      if (effect.burn_ms() > 0) {
        monster.burnt_by = id;
        monster.burn = static_cast<int>(effect.burn());
        monster.burning = std::chrono::milliseconds(effect.burn_ms());
      }
      Hurt(id, player, monster_id, monster, damage);
    }
  }
  // And the field's units the player fights, as they're picked by the id
  // the clients know them by, which stand their ground, as a boss does.
  if (field_ != nullptr) {
    field_->units().view<const Unit, Monster, const Side, Contest>().each(
        [&](const Unit& unit, Monster& boss, const Side& side,
            Contest& contest) {
          if ((effect.all() || unit.id == player.target) &&
              Fights(side.faction, player.faction) &&
              boss.motion != Motion::kDead && !boss.evading &&
              Distance(player, boss) <= effect.reach() &&
              InArc(player, boss, effect.arc())) {
            Wound(id, player, unit.id, boss, contest, damage);
          }
        });
    // And the towers that stand, which nobody of their own faction hurts.
    field_->units()
        .view<const Unit, Tower, const Side, Contest>(entt::exclude<Razed>)
        .each([&](const Unit& unit, Tower& tower, const Side& side,
                  Contest& contest) {
          const Position at{.x = tower.x, .z = tower.z};
          if ((effect.all() || unit.id == player.target) &&
              Fights(side.faction, player.faction) && tower.health > 0 &&
              Distance(player, at) <= effect.reach() &&
              InArc(player, at, effect.arc())) {
            Wound(id, player, unit.id, tower, contest, damage);
          }
        });
  }
  // Players they may hurt, a duel opponent or war enemy, take blows at them or
  // all round but aren't pushed, as keys move them. A player can outrun a blow,
  // which checks where their client drew them, while a monster stands to swing
  // and is hit where it is. Most blows are by players who can't hurt one.
  if (duels_.Opponent(id) == 0 && !wars_.contains(player.guild) &&
      !Lands()[player.land].battle) {
    return;
  }
  for (auto& [other, them] : players_) {
    if ((!effect.all() && other != player.target_player) ||
        them.motion == Motion::kDead || !Hostile(id, other)) {
      continue;
    }
    const Position seen = Seen(player, other);
    if (Distance(player, seen) <= effect.reach() &&
        InArc(player, seen, effect.arc())) {
      Hurt(id, other, them, damage);
    }
  }
}

// A second at a time, counted down from how long the fire lasts.
void World::Burn(uint32_t id, Monster& monster, std::chrono::nanoseconds time) {
  if (monster.burning <= std::chrono::nanoseconds::zero()) {
    return;
  }
  const auto before = std::chrono::ceil<std::chrono::seconds>(monster.burning);
  monster.burning -= time;
  const auto player = players_.find(monster.burnt_by);
  if (player == players_.end() || monster.motion == Motion::kDead ||
      monster.evading) {
    monster.burning = std::chrono::nanoseconds::zero();
  } else if (std::chrono::ceil<std::chrono::seconds>(monster.burning) <
             before) {
    Hurt(monster.burnt_by, player->second, id, monster, monster.burn);
  }
}

// Away from the player. A push that comes while another is going on starts
// again from where the monster is.
void World::Push(const Player& player, Monster& monster, float metres) {
  const float distance = Distance(player, monster);
  if (metres == 0.0f || distance == 0.0f) {
    return;
  }
  monster.pushed_from_x = monster.x;
  monster.pushed_from_z = monster.z;
  monster.push_x = (monster.x - player.x) / distance * metres;
  monster.push_z = (monster.z - player.z) / distance * metres;
  monster.pushed = std::chrono::nanoseconds::zero();
}

// Like a walk: where the sea or a tree is in the way, it slides along it, or
// stays put. Each tick goes to where the push has reached by then, eased out,
// so that it's fast at first and slows to a stop at its whole length.
bool World::Slide(Monster& monster, std::chrono::nanoseconds time) {
  if (monster.pushed >= kPushTime) {
    return false;
  }
  monster.pushed =
      std::min<std::chrono::nanoseconds>(monster.pushed + time, kPushTime);
  const float done = std::chrono::duration<float>(monster.pushed) /
                     std::chrono::duration<float>(kPushTime);
  const float eased = 1.0f - (1.0f - done) * (1.0f - done);
  Prowl(terrain_, monster.x, monster.z,
        InsideEdge(terrain_, monster.pushed_from_x + monster.push_x * eased),
        InsideEdge(terrain_, monster.pushed_from_z + monster.push_z * eased));
  return true;
}

// As a ball thrown straight up: fast at first, slowing to the top, and back
// down.
void World::Throw(Monster& monster, float lift) {
  const bool flying = monster.height > 0.0f || monster.rise > 0.0f;
  // Long enough up, or just down, nothing throws it up again, though a blow
  // can still dash it down.
  const bool spent = flying ? monster.in_air >= kMostInAir
                            : monster.steady > std::chrono::nanoseconds::zero();
  if (spent && lift >= 0.0f) {
    return;
  }
  // Up to the lift's height off the ground, however high it is already, so
  // that blow after blow doesn't send it ever higher.
  if (lift > monster.height) {
    monster.rise = std::max(
        monster.rise, std::sqrt(2.0f * kGravity * (lift - monster.height)));
  } else if (lift < 0.0f && flying) {
    monster.rise = -std::sqrt(2.0f * kGravity * -lift);
  } else if (flying) {
    monster.rise = std::max(monster.rise, kPop);
  } else {
    return;
  }
  // Thrown, it drops the swing or the skill it was in the middle of.
  if (monster.motion == Motion::kAttack || monster.motion == Motion::kSkill) {
    monster.motion = Motion::kIdle;
  }
}

bool World::Fly(Monster& monster, std::chrono::nanoseconds time) {
  if (monster.height <= 0.0f && monster.rise <= 0.0f) {
    monster.steady =
        std::max(monster.steady - time, std::chrono::nanoseconds::zero());
    return false;
  }
  monster.in_air += time;
  // Its time up there's over: it goes no higher.
  if (monster.in_air >= kMostInAir) {
    monster.rise = std::min(monster.rise, 0.0f);
  }
  const float seconds = std::chrono::duration<float>(time).count();
  monster.height += (monster.rise - kGravity * seconds / 2.0f) * seconds;
  monster.rise -= kGravity * seconds;
  if (monster.height <= 0.0f) {
    monster.height = 0.0f;
    monster.rise = 0.0f;
    monster.in_air = std::chrono::nanoseconds::zero();
    monster.steady = kSteady;
    return false;
  }
  return true;
}

void World::Hurt(uint32_t id, Player& player, uint32_t monster_id,
                 Monster& monster, int damage) {
  // What the blow takes is the player's threat, which the monster goes by.
  const int taken = std::min(damage, monster.health);
  monster.threat[id] += taken;
  monster.health -= taken;
  Event& hit = Record(Event::Kind::kHit, id, player);
  hit.monster = monster.kind;
  hit.monster_id = monster_id;
  hit.amount = static_cast<uint32_t>(damage);
  if (monster.health > 0) {
    // A boss goes into each phase its health has fallen to, in turn.
    while (monster.phase + 1 < monster.phases.size() &&
           FallenTo(monster, monster.phases[monster.phase + 1])) {
      ++monster.phase;
      calls_.emplace_back(monster_id, monster.phase);
    }
    return;
  }
  monster.motion = Motion::kDead;
  monster.respawn = monster.respawn_time;
  // A boss's adds fall with it.
  for (auto& [add_id, add] : monsters_) {
    if (add.called_by == monster_id) {
      add.health = 0;
      add.motion = Motion::kDead;
    }
  }
  if (!monster.boss()) {
    Reward(id, player, monster);
    return;
  }
  // A boss takes a crowd, so it's everyone's who took enough of its health,
  // and not the last blow's, each with a roll of their own, and the land hears
  // who took the most.
  const Player* most = nullptr;
  int taken_most = 0;
  int helped = 0;
  for (const auto& [helper, threat] : monster.threat) {
    const auto found = players_.find(helper);
    if (found == players_.end() ||
        threat * 100 < monster.max_health * kEnoughHelp) {
      continue;
    }
    Reward(helper, found->second, monster);
    ++helped;
    if (threat > taken_most) {
      most = &found->second;
      taken_most = threat;
    }
  }
  const Sentence again = InWords(monster.respawn_time);
  Announce(monster, [&](Part boss) {
    if (most == nullptr) {
      return Msg("The $0 has fallen. It rises again in $1.", std::move(boss),
                 again);
    }
    if (helped < 2) {
      // Translators: $1 is who took the most of its health, and $2 how long
      // until it's back.
      return Msg("The $0 has fallen to $1. It rises again in $2.",
                 std::move(boss), Name(most->name), again);
    }
    // Translators: $1 is who took the most of its health, $2 how many others
    // helped, and $3 how long until it's back.
    return MsgN("The $0 has fallen to $1 and $2 other. It rises again in $3.",
                "The $0 has fallen to $1 and $2 others. It rises again in $3.",
                static_cast<uint64_t>(helped - 1), std::move(boss),
                Name(most->name), helped - 1, again);
  });
}

void World::Wound(uint32_t id, Player& player, uint32_t unit, Monster& boss,
                  Contest& contest, int damage) {
  // As on a monster, what the blow takes is the player's threat, and it's
  // their faction's too, for its standard.
  const int taken = std::min(damage, boss.health);
  boss.threat[id] += taken;
  boss.health -= taken;
  Credit(id, player, unit, boss.kind, contest, taken, damage);
  if (boss.health > 0) {
    while (boss.phase + 1 < boss.phases.size() &&
           FallenTo(boss, boss.phases[boss.phase + 1])) {
      ++boss.phase;
    }
    return;
  }
  boss.motion = Motion::kDead;
}

void World::Wound(uint32_t id, Player& player, uint32_t unit, Tower& tower,
                  Contest& contest, int damage) {
  // What it takes is the player's faction's, for the tower, which starts to
  // wait for its mending again.
  const int taken = std::min(damage, tower.health);
  tower.health -= taken;
  tower.quiet = {};
  Credit(id, player, unit, tower.kind, contest, taken, damage);
}

void World::Credit(uint32_t id, const Player& player, uint32_t unit,
                   uint32_t kind, Contest& contest, int taken, int damage) {
  Taken& faction = contest.by_faction[player.faction];
  faction.health += taken;
  faction.last = steps_;
  faction.player = id;
  Event& hit = Record(Event::Kind::kHit, id, player);
  hit.monster = kind;
  hit.monster_id = unit;
  hit.amount = static_cast<uint32_t>(damage);
}

void World::Settle(std::chrono::nanoseconds time) {
  entt::registry& units = field_->units();
  // Those that fell this step, which haven't yet: their standards go to the
  // factions that took the most from them, from whoever held them.
  std::vector<entt::entity> fell;
  units.view<const Monster>(entt::exclude<Fallen>)
      .each([&](entt::entity unit, const Monster& boss) {
        if (boss.motion == Motion::kDead) {
          fell.push_back(unit);
        }
      });
  for (const entt::entity unit : fell) {
    const Monster& boss = units.get<Monster>(unit);
    const uint32_t point = units.get<Holds>(unit).point;
    const uint32_t from = field_->Holder(point);
    const uint32_t to = Taker(units.get<Contest>(unit));
    units.emplace<Fallen>(unit, to);
    if (to == 0) {
      continue;
    }
    field_->Hold(point, to);
    field_->Score(to, Field::kStandardScore);
    captures_.push_back({.point = point, .from = from, .to = to});
    const campus::Point* standard = PointOf(content_->campus, point);
    const auto taker = content_->factions.find(to);
    if (standard == nullptr || taker == content_->factions.end()) {
      continue;
    }
    // For the analytics, by whoever of the faction took the most.
    uint32_t most = 0;
    int took = 0;
    for (const auto& [helper, threat] : boss.threat) {
      const auto found = players_.find(helper);
      if (found != players_.end() && found->second.faction == to &&
          threat > took) {
        most = helper;
        took = threat;
      }
    }
    if (most != 0) {
      Event& captured = Record(Event::Kind::kCapture, most, players_.at(most));
      captured.monster = boss.kind;
      captured.faction = to;
      captured.x = standard->x();
      captured.z = standard->z();
    }
    const auto held = content_->factions.find(from);
    Sentence taken;
    if (held == content_->factions.end()) {
      // Translators: $0 is the faction that took it, as "Concordia", and $1
      // a standard in Campus Martius, as "Eagle".
      taken = Msg("$0 has taken the $1.", Of(taker->second), Of(*standard));
    } else {
      // Translators: $0 is the faction that took it, as "Fortuna", $1 a
      // standard in Campus Martius, as "Eagle", and $2 the faction that held
      // it, as "Concordia".
      taken = Msg("$0 has taken the $1 from $2.", Of(taker->second),
                  Of(*standard), Of(held->second));
    }
    for (const auto& [id, player] : players_) {
      Tell(id, taken, protocol::CHANNEL_LAND);
    }
  }
  // Those that have lain long enough: the standard's next boss rises, the
  // faction's that holds it, or a warden again where no faction took it.
  std::vector<entt::entity> lain;
  units.view<Fallen>().each([&](entt::entity unit, Fallen& fallen) {
    fallen.lain += time;
    if (fallen.lain >= Field::kLies) {
      lain.push_back(unit);
    }
  });
  for (const entt::entity unit : lain) {
    const uint32_t point = units.get<Holds>(unit).point;
    const uint32_t faction = units.get<Fallen>(unit).faction;
    field_->Destroy(unit);
    if (const campus::Point* standard = PointOf(content_->campus, point)) {
      Raise(*standard, faction);
    }
  }
}

void World::Raze() {
  entt::registry& units = field_->units();
  // Those that fell this step, which haven't yet: each stays down, and goes
  // to the faction that took the most from it.
  std::vector<entt::entity> fell;
  units.view<const Tower>(entt::exclude<Razed>)
      .each([&](entt::entity unit, const Tower& tower) {
        if (tower.health <= 0) {
          fell.push_back(unit);
        }
      });
  for (const entt::entity unit : fell) {
    units.emplace<Razed>(unit);
    const Tower& tower = units.get<Tower>(unit);
    const uint32_t from = units.get<Side>(unit).faction;
    const Contest& contest = units.get<Contest>(unit);
    const uint32_t to = Taker(contest);
    const bool last = field_->Standing()[from] == 0;
    razings_.push_back({.from = from, .to = to, .last = last});
    if (to != 0) {
      field_->Score(to, Field::kTowerScore + (last ? Field::kBaseScore : 0));
    }
    const auto taker = content_->factions.find(to);
    const auto held = content_->factions.find(from);
    if (taker == content_->factions.end() || held == content_->factions.end()) {
      continue;
    }
    // For the analytics, by whoever of the faction struck it last.
    const auto struck = players_.find(contest.by_faction.at(to).player);
    if (struck != players_.end()) {
      Event& taken = Record(Event::Kind::kTower, struck->first, struck->second);
      taken.monster = tower.kind;
      taken.faction = to;
      taken.x = tower.x;
      taken.z = tower.z;
    }
    Sentence said;
    if (last) {
      // Translators: $0 is the faction that took it, as "Fortuna", and $1 the
      // faction whose base it was the last of, as "Concordia".
      said = Msg("$0 has taken the last tower of $1.", Of(taker->second),
                 Of(held->second));
    } else {
      // Translators: $0 is the faction that took it, as "Fortuna", and $1 the
      // faction whose base it stood by, as "Concordia".
      said = Msg("$0 has taken a tower of $1.", Of(taker->second),
                 Of(held->second));
    }
    for (const auto& [id, player] : players_) {
      Tell(id, said, protocol::CHANNEL_LAND);
    }
  }
}

void World::Mend(std::chrono::nanoseconds time) {
  field_->units()
      .view<Tower, Contest>(entt::exclude<Razed>)
      .each([time](Tower& tower, Contest& contest) {
        tower.quiet += time;
        if (tower.quiet >= Field::kMends && tower.health < tower.max_health) {
          tower.health = tower.max_health;
          contest.by_faction.clear();
        }
      });
}

void World::Reward(uint32_t id, Player& player, const Monster& monster) {
  Record(Event::Kind::kKill, id, player).monster = monster.kind;
  if (Gain(player, monster.experience)) {
    Record(Event::Kind::kLevel, id, player).level =
        static_cast<uint32_t>(LevelFor(player.experience).number);
  }
  Loot(id, player, monster);
  Count(id, player, monster);
}

void World::Hurt(uint32_t from, uint32_t id, Player& player, int damage) {
  if (player.invincible) {
    return;
  }
  // A blow stops what they're making, as moving does.
  Interrupt(id, player);
  Dismount(player);
  // At war, or in Campus Martius, a blow kills, as a monster's does, but gives
  // no experience, and nothing drops. The kill counts for the killer's side.
  if (from != duels_.Opponent(id)) {
    const int taken = std::min(damage, player.health);
    player.health -= taken;
    Record(Event::Kind::kHurt, id, player).amount =
        static_cast<uint32_t>(taken);
    if (player.health > 0) {
      return;
    }
    player.motion = Motion::kDead;
    player.respawn = kRespawnTime;
    player.way.clear();
    Record(Event::Kind::kDeath, id, player);
    const Player& killer = players_.at(from);
    if (const War* war = WarBetween(killer, player); war != nullptr) {
      war_kills_.push_back({.war = war->id,
                            .killer = from,
                            .victim = id,
                            .guild = killer.guild});
    }
    if (Rivals(killer, player)) {
      battle_kills_.push_back(
          {.killer = from, .victim = id, .faction = killer.faction});
      if (field_ != nullptr) {
        field_->Score(killer.faction, Field::kKillScore);
      }
      const Sentence killed =
          Msg("$0 killed $1.", Name(killer.name), Name(player.name));
      for (const auto& [other, them] : players_) {
        Tell(other, killed, protocol::CHANNEL_LAND);
      }
    }
    return;
  }
  // Nobody dies in a duel: the blow that would leave them nothing leaves them
  // one, and they've lost.
  const int taken = std::min(damage, player.health - 1);
  if (taken > 0) {
    player.health -= taken;
    Record(Event::Kind::kHurt, id, player).amount =
        static_cast<uint32_t>(taken);
  }
  if (taken < damage) {
    Lose(id);
  }
}

void World::Heal(uint32_t id, Player& player, int health) {
  const int healed = std::min(health, MaxHealthOf(player) - player.health);
  if (healed <= 0) {
    return;
  }
  player.health += healed;
  Record(Event::Kind::kHeal, id, player).amount = static_cast<uint32_t>(healed);
}

void World::Loot(uint32_t id, Player& player, const Monster& monster) {
  const auto kind = content_->monsters.kinds.find(monster.kind);
  if (kind == content_->monsters.kinds.end()) {
    return;
  }
  std::vector<Part> kept;
  std::vector<Part> left;
  for (const monsters::Drop& drop : kind->second.loot()) {
    const auto item = content_->items.by_id.find(drop.item());
    if (item == content_->items.by_id.end() ||
        !std::bernoulli_distribution(drop.chance())(random_)) {
      continue;
    }
    const uint32_t least = std::max(drop.min(), 1u);
    const uint32_t count = std::uniform_int_distribution(
        least, std::max(drop.max(), least))(random_);
    const uint32_t fitted = Give(player.inventory, drop.item(), count);
    if (fitted > 0) {
      kept.push_back(Of(item->second, fitted));
      Event& looted = Record(Event::Kind::kLoot, id, player);
      looted.monster = monster.kind;
      looted.item = drop.item();
      looted.count = fitted;
    }
    if (fitted < count) {
      left.push_back(Of(item->second, count - fitted));
    }
  }
  // Gold takes no slot, so a full bag takes it too.
  if (const monsters::Gold& gold = kind->second.gold(); gold.max() > 0) {
    const uint32_t coins =
        std::uniform_int_distribution(gold.min(), gold.max())(random_);
    if (const uint32_t carried = coins - player.inventory.AddGold(coins);
        carried > 0) {
      kept.push_back(Gold(carried));
    }
  }
  if (!kept.empty()) {
    // Translators: $0 is a monster, and $1 what it dropped, as "2 Bones and
    // 5 gold".
    Tell(id,
         Msg("The $0 dropped $1.", Of(kind->second), List(std::move(kept))));
  }
  if (!left.empty()) {
    // Translators: $0 is what didn't fit, as "2 Bones and a Sword".
    Tell(id, Msg("Your bag is full, so you left $0 behind.",
                 List(std::move(left))));
  }
}

void World::Count(uint32_t id, Player& player, const Monster& monster) {
  const auto kind = content_->monsters.kinds.find(monster.kind);
  for (auto& [quest, kills] : player.quests) {
    const auto found = content_->quests.find(quest);
    if (found == content_->quests.end() ||
        kind == content_->monsters.kinds.end()) {
      continue;
    }
    const quests::Kill& kill = found->second.kill();
    if (kill.monster() != monster.kind || kills >= kill.count()) {
      continue;
    }
    ++kills;
    ++player.quests_revision;
    const Part asked = Of(kind->second, kill.count());
    const auto giver = content_->npcs.kinds.find(found->second.giver());
    if (kills == kill.count() && giver != content_->npcs.kinds.end()) {
      // Translators: $0 is the quest, $1 how many have been killed, $2 how
      // many of which monster it asks for, as "10 Skeletons", and $3 who gave
      // it.
      Tell(id, Msg("$0: $1 of $2 killed. Go back to the $3.", Of(found->second),
                   kills, asked, Of(giver->second)));
      continue;
    }
    // Translators: $0 is the quest, $1 how many have been killed, and $2 how
    // many of which monster it asks for, as "10 Skeletons".
    Tell(id, Msg("$0: $1 of $2 killed.", Of(found->second), kills, asked));
  }
}

uint32_t World::Give(Inventory& bag, uint32_t item, uint32_t count) {
  const auto found = content_->items.by_id.find(item);
  if (found == content_->items.by_id.end()) {
    return 0;
  }
  // What stacks goes as one stack, and what doesn't one at a time, each with
  // rolls and a serial of its own.
  const bool stacks = StackSize(found->second) > 1;
  const uint32_t each = stacks ? count : 1;
  uint32_t fitted = 0;
  for (uint32_t made = 0; made < count; made += each) {
    items::Stack stack;
    stack.set_item(item);
    stack.set_count(each);
    if (!stacks) {
      stack.set_serial(NewSerial());
    }
    for (const items::Roll& roll : found->second.rolls()) {
      items::Modifier* rolled = stack.add_rolls();
      rolled->set_stat(roll.stat());
      rolled->set_amount(
          std::uniform_int_distribution(roll.min(), roll.max())(random_));
    }
    fitted += each - bag.Add(content_->items, stack);
  }
  return fitted;
}

absl::StatusOr<Inventory> World::Made(uint32_t id, const Player& player,
                                      const recipes::Recipe& recipe) {
  const recipes::ItemCount& output = recipe.output();
  // Into a copy, so that it's all of it or none, which goes into the bag as
  // one change, and one save.
  Inventory bag = player.inventory;
  for (const recipes::ItemCount& input : recipe.inputs()) {
    // From the first slot on, as many as it takes, a stack at a time.
    uint32_t left = input.count();
    for (uint32_t slot = 0; slot < kBagSlots && left > 0; ++slot) {
      const items::Stack* stack = bag.At(InBag(slot));
      if (stack == nullptr || stack->item() != input.item() ||
          trades_.Holds(id, InBag(slot))) {
        continue;
      }
      const uint32_t taken = std::min(left, CountOf(*stack));
      // Take refuses a stack shorter than it says, and then nothing's made.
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
  // As loot is, each one of what doesn't stack with a serial of its own.
  if (Give(bag, output.item(), output.count()) < output.count()) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("Your bag is full. Make room for $0 first.",
                       Of(content_->items, output.item(), output.count())));
  }
  return bag;
}

void World::Make(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  // No recipe has the id 0, which is making nothing.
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
  // Their bag may have changed since they started, so it's checked again.
  absl::StatusOr<Inventory> bag = Made(id, player, recipe);
  if (!bag.ok()) {
    // Translators: $1 is why, a sentence of its own.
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

absl::StatusOr<Sentence> World::Emote(uint32_t id, uint32_t emote) {
  const auto found = players_.find(id);
  const auto struck = content_->emotes.find(emote);
  if (found == players_.end() || struck == content_->emotes.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("There's no such emote."));
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead) {
    return Dead();
  }
  if (player.motion == Motion::kSkill) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're using a skill."));
  }
  Interrupt(id, player);
  player.way.clear();
  player.emote = emote;
  const std::chrono::milliseconds length(
      struck->second.move().keys().rbegin()->at_ms());
  // A seat or a dance lasts until they move.
  player.emote_left = struck->second.ending() == skills::Emote::ONCE
                          ? length
                          : std::chrono::milliseconds::zero();
  // Counted with the skills, which starts the same emote again on the
  // clients.
  ++player.casts;
  return Msg(struck->second.says(), Name(player.name));
}

bool World::CanRide(const Player& player) const {
  return !Lands()[player.land].battle &&
         !terrain_.InTown(player.x.metres(), player.z.metres());
}

void World::Dismount(Player& player) const {
  if (!player.riding) {
    return;
  }
  player.riding = false;
  Dress(player);
}

absl::Status World::Ride(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  Player& player = found->second;
  if (player.riding) {
    Dismount(player);
    return absl::OkStatus();
  }
  if (player.inventory.At(Worn(items::SLOT_MOUNT)) == nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You have no mount to ride."));
  }
  if (!CanRide(player)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't ride here."));
  }
  Interrupt(id, player);
  player.riding = true;
  Dress(player);
  return absl::OkStatus();
}

absl::StatusOr<Sentence> World::Roll(uint32_t id, uint32_t most) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  if (most < 2 || most > kMostRolled) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A roll goes from 1 up to a number from 2 to $0.", kMostRolled));
  }
  const uint32_t rolled =
      std::uniform_int_distribution<uint32_t>(1, most)(random_);
  return Msg("$0 rolls $1 (1 to $2).", Name(found->second.name), rolled, most);
}

void World::Pose(Player& player, uint32_t skill) {
  if (const skills::Skill* found = FindSkill(content_->skills, skill)) {
    Start(player, *found);
  }
}

void World::Interrupt(uint32_t id, Player& player) {
  player.emote = 0;
  if (player.fishing) {
    player.fishing.reset();
    Tell(id, Msg("You stopped fishing."));
  }
  const auto found = content_->recipes.find(player.crafting);
  if (found == content_->recipes.end()) {
    return;
  }
  const recipes::ItemCount& output = found->second.output();
  Tell(id, Msg("You stopped making $0.",
               Of(content_->items, output.item(), output.count())));
  player.crafting = 0;
}

std::vector<Notice> World::TakeNotices() { return std::exchange(notices_, {}); }

void World::Tell(uint32_t player, Sentence said, protocol::Channel channel) {
  notices_.push_back({.player = player,
                      .text = std::move(said.english),
                      .message = std::move(said.message),
                      .channel = channel});
}

void World::Refuse(uint32_t player, Sentence why) {
  Tell(player, std::move(why));
  notices_.back().refused = true;
}

std::vector<Event> World::TakeEvents() { return std::exchange(events_, {}); }

Event& World::Record(Event::Kind kind, uint32_t id, const Player& player) {
  return events_.emplace_back(Event{.kind = kind,
                                    .player = player.name,
                                    .player_id = id,
                                    .land = player.land,
                                    .x = player.x,
                                    .z = player.z});
}

void World::Referee(std::chrono::nanoseconds time) {
  for (const Duels::Duel& asked : duels_.Step(time)) {
    Tell(asked.challenger, Msg("$0 didn't answer, so there's no duel.",
                               Name(players_.at(asked.challenged).name)));
  }
  // Losing ends a duel, so the losers are found first, and lose after.
  std::vector<uint32_t> losers;
  for (const auto& [challenger, duel] : duels_.all()) {
    if (duel.state != Duels::State::kFighting) {
      continue;
    }
    for (const uint32_t side : {duel.challenger, duel.challenged}) {
      const Player& player = players_.at(side);
      const bool strayed =
          std::hypot(player.x - duel.flag.x, player.z - duel.flag.z) >
          Duels::kFlagReach;
      if (strayed) {
        Tell(side, Msg("You went too far from the flag."));
      }
      if (strayed || player.motion == Motion::kDead) {
        losers.push_back(side);
        break;
      }
    }
  }
  for (const uint32_t loser : losers) {
    Lose(loser);
  }
}

void World::Lose(uint32_t id) {
  const uint32_t winner = duels_.End(id);
  // Neither can hit the other any more.
  players_.at(id).target_player = 0;
  players_.at(winner).target_player = 0;
  Tell(id, Msg("$0 won the duel.", Name(players_.at(winner).name)));
  Tell(winner, Msg("You won the duel against $0.", Name(players_.at(id).name)));
}

void World::Act(Monster& monster, const std::vector<uint32_t>& around,
                std::chrono::nanoseconds time, uint32_t side) {
  // As a player's, its cooldowns run down whatever it's doing, and so does a
  // chill.
  RunDown(monster.cooldowns, time);
  const bool chilled = monster.chilled > std::chrono::nanoseconds::zero();
  monster.chilled =
      std::max(monster.chilled - time, std::chrono::nanoseconds::zero());
  if (monster.motion == Motion::kDead) {
    // A push the killing blow started ends with the monster, but one thrown
    // up still comes down.
    monster.pushed = kPushTime;
    Fly(monster, time);
    // An add doesn't come back. It goes with its boss.
    if (monster.called_by != 0) {
      return;
    }
    const std::chrono::nanoseconds before = monster.respawn;
    Revive(monster, time, random_);
    // The land hears that a boss is about to come back, and that it has.
    if (monster.boss() && monster.motion != Motion::kDead) {
      Announce(monster, [](Part boss) {
        return Msg("The $0 has risen.", std::move(boss));
      });
    } else if (monster.boss() && before > kRisesSoon &&
               monster.respawn <= kRisesSoon) {
      Announce(monster, [](Part boss) {
        return Msg("The $0 rises again in $1.", std::move(boss),
                   InWords(kRisesSoon));
      });
    }
    return;
  }
  // Pushed, it goes where the blow sends it, and a swing it started goes on.
  const bool pushed = Slide(monster, time);
  if (Fly(monster, time)) {
    return;
  }
  // Chilled, it does all else at half speed.
  if (chilled) {
    time /= 2;
  }
  if (monster.motion == Motion::kAttack) {
    const auto before = monster.swing;
    monster.swing += time;
    if (before < monster.hit_time && monster.swing >= monster.hit_time) {
      Hit(monster);
    }
    if (monster.swing < monster.swing_time) {
      return;
    }
    monster.motion = Motion::kIdle;
  }
  // A push doesn't stop a skill either, and it lands where it was aimed.
  if (monster.motion == Motion::kSkill) {
    monster.cast += time;
    if (monster.cast <
        std::chrono::milliseconds(monster.casting.telegraph_ms())) {
      return;
    }
    LandSkill(monster, side);
    monster.motion = Motion::kIdle;
  }
  if (pushed) {
    monster.motion = Motion::kIdle;
    return;
  }
  Hunt(monster, players_, around, terrain_, time, random_);
}

void World::CallAdds(uint32_t id, std::size_t phase) {
  // A copy, as the adds coming in move the monsters, the boss too.
  const Monster boss = monsters_.at(id);
  if (boss.motion == Motion::kDead) {
    return;
  }
  for (const monsters::Add& add : boss.phases[phase].adds()) {
    const auto kind = content_->monsters.kinds.find(add.kind());
    if (kind == content_->monsters.kinds.end()) {
      continue;
    }
    // Round the boss, evenly spaced, or where it stands, over the sea.
    for (uint32_t i = 0; i < add.count(); ++i) {
      const float angle = 2.0f * std::numbers::pi_v<float> *
                          static_cast<float>(i) /
                          static_cast<float>(add.count());
      Coordinate x = boss.x + kAddsAround * std::sin(angle);
      Coordinate z = boss.z + kAddsAround * std::cos(angle);
      if (!terrain_.Walkable(x.metres(), z.metres())) {
        x = boss.x;
        z = boss.z;
      }
      // It fights where its boss does, for whoever it sees there.
      Monster called = MonsterOf(kind->second, x, z);
      called.called_by = id;
      called.sight = boss.sight;
      called.leash = boss.leash;
      Spawn(std::move(called));
    }
  }
}

void World::Announce(const Monster& boss,
                     const std::function<Sentence(Part boss)>& news) {
  const auto kind = content_->monsters.kinds.find(boss.kind);
  if (kind == content_->monsters.kinds.end()) {
    return;
  }
  const Sentence line = news(Of(kind->second));
  for (const auto& [id, player] : players_) {
    Tell(id, line, protocol::CHANNEL_LAND);
  }
}

void World::Spread() {
  std::vector<Monster*> hunting;
  for (auto& [id, monster] : monsters_) {
    if (monster.prey != 0 && !monster.boss() &&
        (monster.motion == Motion::kRun || monster.motion == Motion::kAttack)) {
      hunting.push_back(&monster);
    }
  }
  for (std::size_t i = 0; i < hunting.size(); ++i) {
    for (std::size_t j = i + 1; j < hunting.size(); ++j) {
      Monster& a = *hunting[i];
      Monster& b = *hunting[j];
      const float dx = b.x - a.x;
      const float dz = b.z - a.z;
      const float apart = std::hypot(dx, dz);
      const float room = (a.reach + b.reach) * 0.5f * kSpreadRoom;
      if (apart >= room) {
        continue;
      }
      // Two on the same spot part along a way of their own.
      const float way =
          apart > 0.001f ? std::atan2(dx, dz) : static_cast<float>(i * 7 + j);
      const float push = std::min((room - apart) * 0.5f, kMostSpread);
      Shift(a, -push * std::sin(way), -push * std::cos(way));
      Shift(b, push * std::sin(way), push * std::cos(way));
    }
  }
}

void World::Shift(Monster& monster, float dx, float dz) {
  const auto found = players_.find(monster.prey);
  if (found == players_.end()) {
    return;
  }
  const Player& player = found->second;
  float x = (monster.x - player.x) + dx;
  float z = (monster.z - player.z) + dz;
  // One already swinging slides round the player and stays within its reach.
  const float away = std::hypot(x, z);
  const float most = monster.reach * kCloseIn;
  if (monster.motion == Motion::kAttack && away > most) {
    x *= most / away;
    z *= most / away;
  }
  Prowl(terrain_, monster.x, monster.z, player.x + x, player.z + z);
  monster.yaw = std::atan2(player.x - monster.x, player.z - monster.z);
}

void World::Hit(Monster& monster) {
  const auto found = players_.find(monster.prey);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead ||
      Distance(player, monster) > monster.reach) {
    return;
  }
  Hit(found->first, player, monster, monster.damage);
}

void World::Hit(uint32_t id, Player& player, const Monster& monster, int blow) {
  if (player.invincible) {
    return;
  }
  // As a player's blow does, it stops what they're making.
  Interrupt(id, player);
  Dismount(player);
  // What the player wears takes the blow, down to one.
  Suffer(id, player, std::max(blow - player.stats.armour, 1), monster.kind);
}

void World::Suffer(uint32_t id, Player& player, int damage, uint32_t monster) {
  player.health = std::max(player.health - damage, 0);
  Event& hurt = Record(Event::Kind::kHurt, id, player);
  hurt.monster = monster;
  hurt.amount = static_cast<uint32_t>(damage);
  if (player.health > 0) {
    return;
  }
  player.motion = Motion::kDead;
  player.respawn = kRespawnTime;
  player.way.clear();
  player.burning = std::chrono::nanoseconds::zero();
  Record(Event::Kind::kDeath, id, player).monster = monster;
}

void World::Ignite(uint32_t id, Player& player, int burn,
                   std::chrono::nanoseconds lasting) {
  if (player.invincible || player.motion == Motion::kDead || burn <= 0) {
    return;
  }
  const bool lit = player.burning <= std::chrono::nanoseconds::zero();
  player.burning = std::max(player.burning, lasting);
  player.burn = lit ? burn : std::max(player.burn, burn);
  if (lit) {
    player.burnt = std::chrono::nanoseconds::zero();
    Suffer(id, player, burn, 0);
  }
}

void World::Scorch(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const Position at{.x = player.x, .z = player.z};
  for (const Position& fire : fires_) {
    if (std::hypot(at.x.metres() - fire.x.metres(),
                   at.z.metres() - fire.z.metres()) < kFireReach) {
      Ignite(id, player, kFireBurn, kFireBurning);
      break;
    }
  }
  if (player.burning <= std::chrono::nanoseconds::zero()) {
    return;
  }
  player.burning -= time;
  player.burnt += time;
  if (player.burnt >= std::chrono::seconds(1)) {
    player.burnt -= std::chrono::seconds(1);
    Suffer(id, player, player.burn, 0);
  }
  if (player.burning <= std::chrono::nanoseconds::zero()) {
    player.burning = std::chrono::nanoseconds::zero();
  }
}

void World::LandSkill(const Monster& monster, uint32_t side) {
  const Position aimed{.x = monster.cast_x, .z = monster.cast_z};
  for (auto& [id, player] : players_) {
    if (player.motion != Motion::kDead && Fights(side, player.faction) &&
        InShape(monster.casting, aimed, monster.yaw,
                {.x = player.x, .z = player.z})) {
      Hit(id, player, monster, static_cast<int>(monster.casting.damage()));
    }
  }
}

}  // namespace nanommo
