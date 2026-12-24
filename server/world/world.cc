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
#include "common/protocol/drops.h"
#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/net/interest.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/monsters.h"
#include "server/world/strolls.h"

namespace nanommo {

namespace {

constexpr float kAnyDistance = std::numeric_limits<float>::infinity();

// Separation of two monsters as a share of their mean reach.
constexpr float kSpreadRoom = 0.7f;

// Meters per tick.
constexpr float kMostSpread = 0.25f;

// Time during which clients show a drop falling from its monster.
constexpr std::chrono::seconds kFall{1};

// Meters. Drops lie on a sunflower spiral around the monster, kApart from each
// other, and a boss's helpers each have a spiral kHeap toward them.
constexpr float kApart = 0.55f;
constexpr float kHeap = 2.5f;
constexpr int kMostPlaces = 40;
constexpr float kGoldenAngle = 2.39996f;

float Distance(const Player& player, const Monster& monster) {
  return std::hypot(monster.x - player.x, monster.z - player.z);
}

float Distance(const Player& a, const Player& b) {
  return std::hypot(b.x - a.x, b.z - a.z);
}

float Distance(Position a, Position b) {
  return std::hypot(b.x - a.x, b.z - a.z);
}

float Distance(const Player& player, Position place) {
  return std::hypot(place.x - player.x, place.z - player.z);
}

template <typename Unit>
std::optional<Position> Within(const IdMap<Unit>& units, uint32_t id,
                               const Player& player, float reach) {
  const auto found = units.find(id);
  if (found == units.end() || found->second.motion == Motion::kDead ||
      Distance(player, found->second) > reach) {
    return std::nullopt;
  }
  return At(found->second);
}

// Offered slots are locked while a trade is open, since it completes from them.
absl::Status Offered() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while it's offered in your trade."));
}

absl::Status Dead() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while you're dead."));
}

// Ends a jump, a fall or a flight at `at`.
void SetDown(Player& player, Position at) {
  MoveTo(player, at);
  player.air = {.presses = player.air.presses, .dash = player.air.dash};
}

// Refuses what needs both feet on the ground.
absl::Status Stands(const Terrain& terrain, const Player& player) {
  if (terrain.Swims(At(player))) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're swimming."));
  }
  if (player.air.wings) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're flying."));
  }
  return absl::OkStatus();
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

// arc is in degrees, centered on the player's yaw. 0 is a full circle.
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

// "A", "A and B" or "A, B and C", built from the end.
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

template <typename Number>
Number Times(Number number, float factor) {
  return static_cast<Number>(std::lround(static_cast<double>(number) * factor));
}

Part Gold(uint32_t gold) { return Of(MsgN("$0 gold", "$0 gold", gold, gold)); }

absl::Status NoPurse() {
  return Refusal(absl::StatusCode::kResourceExhausted,
                 Msg("That's more gold than can be carried."));
}

absl::Status NoRoom(std::vector<Part> left) {
  // Translators: $0 is what didn't fit, as "2 Bones and a Sword".
  return Refusal(
      absl::StatusCode::kResourceExhausted,
      Msg("Your bag is full, so you left $0 behind.", List(std::move(left))));
}

}  // namespace

int FightingLevel(const Player& player) {
  return player.fights_at != 0 ? player.fights_at
                               : LevelFor(player.experience).number;
}

int MaxHealthOf(const Player& player) {
  return MaxHealth(FightingLevel(player)) + player.stats.health;
}

int HealthOffTheField(const Player& player, int health) {
  const int most =
      MaxHealth(LevelFor(player.experience).number) + player.stats.health;
  return std::max(health * most / MaxHealthOf(player), 1);
}

namespace {

// Returns true on a level-up, which restores full health.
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
        items::SLOT_LEGS, items::SLOT_FEET, items::SLOT_PET, items::SLOT_BACK,
        items::SLOT_MOUNT}) {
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
  player.target = 0;
  player.target_player = 0;
  player.way.clear();
  player.crafting = 0;
  player.fishing.reset();
  // Afloat in the water. The saved position can be blocked if the terrain seed
  // has changed.
  SetDown(player, terrain_.Placed(At(player)).value_or(Position{}));
  // Revision 0 is a new character, which gets the starting items.
  const ItemTable& items = content_->items;
  if (player.inventory.revision() == 0) {
    for (const items::Stack& stack : items.starting) {
      if (!player.inventory.Wear(items, stack)) {
        player.inventory.Add(items, stack);
      }
    }
  }
  player.inventory.Number(items);
  Dress(player);
  const bool battle = Lands()[player.land].battle;
  player.fights_at = battle ? static_cast<int>(content_->campus.level()) : 0;
  // 0 if never saved.
  if (player.health <= 0 || player.fights_at != 0) {
    player.health = MaxHealthOf(player);
  }
  player.skills.insert(content_->skills.starting.begin(),
                       content_->skills.starting.end());
  GiveStarting(id, player);
  players_.insert_or_assign(id, std::move(player));
}

void World::GiveStarting(uint32_t id, Player& player) {
  for (const auto& [quest, starting] : content_->quests) {
    if (!starting.starts() || player.quests.contains(quest) ||
        player.quests_done.contains(quest) ||
        !Meets(player.flags, starting.needs(), starting.unless())) {
      continue;
    }
    // Kept after the quest is given up. A flag, since older servers save flags
    // they don't know.
    if (!player.flags.insert(absl::StrCat("offered_", quest)).second) {
      continue;
    }
    player.quests[quest] = 0;
    ++player.quests_revision;
    Record(Event::Kind::kTake, id, player).quest = quest;
  }
}

void World::Leave(uint32_t id) {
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
  if (!Reaches(At(player->second), At(other->second), kTradeReach)) {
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
    // Cancel crafting, since the offered items may be ingredients.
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
  if (ready && !Reaches(At(player), At(them), kTradeReach)) {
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
  // A request back to the asker accepts.
  if (const Duels::Duel* duel = duels_.Of(id);
      duel != nullptr && duel->state == Duels::State::kAsked &&
      duel->challenged == id && duel->challenger == other->first) {
    return AnswerDuel(id, true);
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (!Reaches(At(player->second), At(other->second), Duels::kReach)) {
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
  if (!Reaches(At(player), At(challenger), Duels::kReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to duel $0.", Name(challenger.name)));
  }
  duels_.Accept(id, At(challenger));
  for (const uint32_t duelist : {id, asker}) {
    Interrupt(duelist, players_.at(duelist));
    Dismount(players_.at(duelist));
  }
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
  // Guild 0 is no guild.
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
      player.stats.pace = PaceOf(item->second.mount());
    }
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
  // A weapon change cancels an attack that hasn't hit yet.
  player.health = std::min(player.health, MaxHealthOf(player));
  if (player.motion == Motion::kSkill && player.stats.weapon != before &&
      !landed && player.effect.weapon()) {
    player.motion = Motion::kIdle;
  }
}

uint32_t World::Spawn(Monster monster) {
  monster.home_x = monster.x;
  monster.home_z = monster.z;
  monster.home_storey = monster.storey;
  Corrupt(monster);
  // Random rest, to desynchronize the monsters of a camp.
  monster.rest = RandomRest(random_);
  const uint32_t id = NextId();
  monsters_.insert_or_assign(id, std::move(monster));
  return id;
}

void World::Corrupt(Monster& monster) {
  if (monster.corrupted) {
    monster.corrupted = false;
    monster.max_health = monster.sound_health;
  }
  const corruption::Creatures& creatures = content_->corruption.creatures();
  if (creatures.chance() > 0.0f && !monster.boss() && monster.called_by == 0 &&
      std::bernoulli_distribution(creatures.chance())(random_)) {
    monster.corrupted = true;
    monster.sound_health = monster.max_health;
    monster.max_health = Times(monster.max_health, creatures.health());
  }
  monster.health = monster.max_health;
}

uint32_t World::NextId() { return next_monster_++; }

void World::ResetField() {
  // Fresh ids, since a reused id would read as the same unit on the clients.
  field_ = std::make_unique<Field>();
  for (const campus::Point& point : content_->campus.points()) {
    Raise(point, 0);
  }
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

void World::SetInput(uint32_t id, float x, float z, bool run, bool attack,
                     float rise, uint32_t jumps, bool jump, uint32_t dashes,
                     float dash_yaw) {
  const auto found = players_.find(id);
  if (found == players_.end() || !std::isfinite(x) || !std::isfinite(z) ||
      !std::isfinite(rise) || !std::isfinite(dash_yaw)) {
    return;
  }
  // Also stops a modified client from exceeding the speed.
  const float length = std::hypot(x, z);
  if (length > 1.0f) {
    x /= length;
    z /= length;
  }
  Player& player = found->second;
  if (attack && !player.input_attack && player.motion != Motion::kDead) {
    if (const absl::Status stands = Stands(terrain_, player); !stands.ok()) {
      Refuse(id, SentenceOf(stands));
    }
  }
  player.input_x = x;
  player.input_z = z;
  player.input_run = run;
  player.input_attack = attack;
  player.input_rise = std::clamp(rise, -1.0f, 1.0f);
  player.input_jumps = jumps;
  player.input_jump = jump;
  player.input_dashes = dashes;
  player.input_dash_yaw = dash_yaw;
  if (!std::exchange(player.counts_presses, true)) {
    player.air.presses = jumps;
    player.air.dash.presses = dashes;
  }
}

void World::Wait(uint32_t id) {
  if (const auto found = players_.find(id); found != players_.end()) {
    found->second.waits = true;
  }
}

bool World::InTheAir(uint32_t id) const {
  const auto found = players_.find(id);
  return found != players_.end() && !found->second.air.wings &&
         nanommo::InTheAir(terrain_, At(found->second), found->second.air);
}

bool World::Dashing(uint32_t id) const {
  const auto found = players_.find(id);
  return found != players_.end() && found->second.air.dash.left > 0.0f;
}

void World::Pick(uint32_t id, uint32_t monster, uint32_t player) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  const bool hostile = player != 0 && Hostile(id, player);
  found->second.target = hostile ? 0 : monster;
  found->second.target_player = hostile ? player : 0;
}

void World::Attend(uint32_t id, uint32_t npc) {
  const auto player = players_.find(id);
  const auto found = npcs_.find(npc);
  if (player == players_.end() || found == npcs_.end() ||
      !Reaches(At(player->second), At(found->second), kTalkReach)) {
    return;
  }
  Npc& asked = found->second;
  if (asked.with == 0 || asked.with == id) {
    asked.with = id;
    asked.stays = kStays;
  }
}

void World::StepNpcs(std::chrono::nanoseconds time) {
  npcs_crossed_ = false;
  for (auto& [id, npc] : npcs_) {
    if (npc.round.empty() && npc.with == 0 && !npc.news) {
      continue;
    }
    const Cell cell = CellOf(npc.x, npc.z);
    const auto with = players_.find(npc.with);
    Stroll(npc, with != players_.end() ? &with->second : nullptr, time,
           random_);
    npcs_crossed_ = npcs_crossed_ || CellOf(npc.x, npc.z) != cell;
  }
}

void World::SetBehind(uint32_t id, std::chrono::nanoseconds behind) {
  const auto found = players_.find(id);
  if (found != players_.end()) {
    found->second.behind = behind;
  }
}

void World::SetSaw(uint32_t id, std::chrono::nanoseconds ago) {
  if (const auto found = players_.find(id); found != players_.end()) {
    found->second.saw = clock_ - ago;
    found->second.heard = clock_;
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
  const Place back =
      Lands()[player.land].battle && built_.walls.empty()
          ? BaseOf(content_->campus, player.faction).value_or(Place{})
          : Place{};
  SetDown(player, PositionOf(back));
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
  const std::vector<Position> way = paths_->Route(
      terrain_, At(player), to, Paths::Swims::kYes, blights_.Around());
  player.way.assign(way.begin(), way.end());
}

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
  if (found == players_.end()) {
    return;
  }
  if (const absl::Status stands = Stands(terrain_, found->second);
      skill != 0 && !stands.ok()) {
    Refuse(id, SentenceOf(stands));
    return;
  }
  found->second.input_skill = skill;
}

absl::Status World::Design(uint32_t id, const protocol::Design& design) {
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
  if (!Reaches(At(player->second), At(trainer->second), kTalkReach)) {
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
  if (!Reaches(At(player->second), At(merchant->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to buy from the $0.", Of(merchant->second)));
  }
  const uint32_t price = merchant->second.sells.at(item);
  // On a copy, dropped with the gold already taken if the item doesn't fit.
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
      !TakesPlaceIn(given->second, Lands()[player->second.land].name) ||
      !Meets(player->second.flags, given->second.needs(),
             given->second.unless())) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here gives that quest."));
  }
  if (!Reaches(At(player->second), At(giver->second), kTalkReach)) {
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
  if (!Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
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
  if (!Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (player->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're dead."));
  }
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

absl::Status World::Hear(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto person = npcs_.find(npc);
  const auto asked = content_->quests.find(quest);
  const Sentence nobody = Msg("Nobody here has a word on that quest.");
  if (player == players_.end() || person == npcs_.end() ||
      asked == content_->quests.end() ||
      !TakesPlaceIn(asked->second, Lands()[player->second.land].name)) {
    return Refusal(absl::StatusCode::kNotFound, nobody);
  }
  const auto& people = asked->second.meet();
  const auto met =
      std::ranges::find(people, person->second.kind, &quests::Meet::npc);
  if (met == people.end()) {
    return Refusal(absl::StatusCode::kNotFound, nobody);
  }
  const int index = static_cast<int>(met - people.begin());
  if (!Reaches(At(player->second), At(person->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(person->second)));
  }
  const auto on = player->second.quests.find(quest);
  if (on == player->second.quests.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on $0.", Of(asked->second)));
  }
  if ((on->second >> index & 1u) != 0) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've met the $0 already.", Of(person->second)));
  }
  const std::vector<int> waiting = Waiting(asked->second, on->second);
  if (std::ranges::find(waiting, index) == waiting.end()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("There's somebody else to meet first."));
  }
  on->second |= 1u << index;
  ++player->second.quests_revision;
  const uint32_t reached = ReachedOf(asked->second, on->second);
  const uint32_t goal = GoalOf(asked->second);
  const auto giver = content_->npcs.kinds.find(asked->second.giver());
  if (reached == goal && giver != content_->npcs.kinds.end()) {
    // Translators: $0 is the quest, and $1 an NPC, as "Guard".
    Tell(id, Msg("You've met them all for $0. Go back to the $1.",
                 Of(asked->second), Of(giver->second)));
    return absl::OkStatus();
  }
  // Translators: $0 is how many people have been met, $1 how many there are,
  // and $2 the quest.
  Tell(id,
       Msg("You've met $0 of $1 for $2.", reached, goal, Of(asked->second)));
  return absl::OkStatus();
}

absl::Status World::TurnIn(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto giver = npcs_.find(npc);
  const auto given = content_->quests.find(quest);
  if (player == players_.end() || giver == npcs_.end() ||
      given == content_->quests.end() ||
      given->second.giver() != giver->second.kind ||
      !TakesPlaceIn(given->second, Lands()[player->second.land].name)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here takes that quest."));
  }
  if (!Reaches(At(player->second), At(giver->second), kTalkReach)) {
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
  if (!done.meet().empty() && !Finished(done, on->second)) {
    // Translators: $0 is the quest, $1 how many people it asks to meet, and $2
    // how many have been met.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 has $1 people to meet, and you've met $2.", Of(done),
                       GoalOf(done), ReachedOf(done, on->second)));
  }
  if (on->second < done.kill().count()) {
    // Translators: $0 is the quest, $1 how many kills it asks for, and $2 how
    // many there have been.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 asks for $1, and you've killed $2.", Of(done),
                       done.kill().count(), on->second));
  }
  // On a copy, committed once all the prizes fit.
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
  if (const uint32_t gold = done.gold() - bag.AddGold(done.gold()); gold > 0) {
    prizes.push_back(Gold(gold));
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
  clock_ += time;
  drops_.Step(clock_);
  blights_.Step(time, terrain_, random_);
  for (auto& [id, player] : players_) {
    Act(id, player, time);
    player.waits = false;
  }
  Judge();
  // After the attacks, or the one that triggered the phase would hit the adds.
  for (const auto& [boss, phase] : std::exchange(calls_, {})) {
    CallAdds(boss, phase);
  }
  // After the attacks, or the last kill's blow would also hit the new boss.
  if (field_ != nullptr) {
    Settle(time);
    Raze();
  }
  {
    ZoneScopedN("monsters");
    const auto start = std::chrono::steady_clock::now();
    // Monsters outside the interest area of all players update less often.
    players_in_.Fill(players_);
    watched_.Fill(players_in_);
    thinking_ = {};
    for (auto& [id, monster] : monsters_) {
      monster.missed += time;
      Burn(id, monster, time);
      const Cell cell = CellOf(monster.x, monster.z);
      if (watched_.contains(cell) || monster.boss() ||
          (steps_ + id) % kFarTicks == 0) {
        // Aggro range fits in the 3x3 cells around the monster.
        Act(monster, Around(players_in_, cell),
            std::exchange(monster.missed, {}));
        ++thinking_.monsters;
      }
    }
    Spread();
    thinking_.took = std::chrono::steady_clock::now() - start;
  }
  StepNpcs(time);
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
    Mend(time);
    thinking_.field = std::chrono::steady_clock::now() - start;
  }
  ++steps_;
  // Despawn adds once their boss resets or respawns.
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
    history_.Record(id, clock_, At(player));
  }
}

void World::Act(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  RunDown(player.cooldowns, time);
  RunDown(player.item_cooldowns, time);
  CoolDown(player.air.dash, std::chrono::duration<float>(time).count());
  player.no_mount =
      std::max(player.no_mount - time, std::chrono::nanoseconds::zero());
  if (player.motion == Motion::kSkill || player.motion == Motion::kDead ||
      !CanRide(player)) {
    Dismount(player);
  }
  const std::size_t boosted = player.boosts.size();
  RunDown(player.boosts, time);
  if (player.boosts.size() < boosted) {
    Dress(player);
  }
  if (player.motion != Motion::kDead) {
    Scorch(id, player, time);
    Sicken(id, player, time);
  }
  player.steered =
      player.motion == Motion::kSkill || player.motion == Motion::kDead;
  const bool on_foot = Stands(terrain_, player).ok();
  if (player.motion == Motion::kDead) {
    Drift(player, time);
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
    // A skill without a blow list hits once, at hit_ms.
    skills::Blow once;
    once.set_at_ms(effect.hit_ms());
    once.set_push(effect.push());
    const int blows = std::max(effect.blows_size(), 1);
    bool landed = true;
    for (int index = 0; index < blows; ++index) {
      const skills::Blow& blow =
          effect.blows_size() > 0 ? effect.blows(index) : once;
      const std::chrono::milliseconds hit(blow.at_ms());
      const bool armed =
          !effect.weapon() || player.stats.weapon == player.cast_weapon;
      if (before < hit && player.cast >= hit && armed) {
        Land(id, player, effect, blow, index, blows);
      }
      landed = landed && player.cast >= hit;
    }
    // A dash cuts what a normal swing has left after its blow.
    const bool cut = landed && effect.weapon() && WantsDash(player);
    if (player.cast < std::chrono::milliseconds(effect.cast_ms()) && !cut) {
      Drift(player, time);
      return;
    }
    player.motion = Motion::kIdle;
    const skills::Skill& done = *FindSkill(content_->skills, player.skill);
    player.chain = done.next();
    player.chain_left = std::chrono::milliseconds(done.window_ms());
  }
  player.chain_left =
      std::max(player.chain_left - time, std::chrono::nanoseconds::zero());
  if (!on_foot) {
    Interrupt(id, player);
    player.input_skill = 0;
  }
  // The attack key continues the combo while chain_left lasts.
  if (player.input_attack && player.input_skill == 0 && on_foot) {
    player.input_skill =
        player.chain != 0 &&
                player.chain_left > std::chrono::nanoseconds::zero()
            ? player.chain
            : content_->skills.attack;
  }
  // Drop an unusable skill first, or it would interrupt the current action.
  if (player.input_skill != 0 &&
      Usable(player, player.input_skill) == nullptr) {
    player.input_skill = 0;
  }
  const bool walking = player.input_x != 0.0f || player.input_z != 0.0f;
  const bool jumps = player.input_jumps != player.air.presses;
  const bool stands =
      (jumps || player.input_dashes != player.air.dash.presses) &&
      Sits(content_->emotes, player.emote);
  if (stands) {
    player.air.presses = player.input_jumps;
  }
  const bool dashing =
      player.air.dash.left > 0.0f || (WantsDash(player) && !stands);
  if (!dashing) {
    player.air.dash.presses = player.input_dashes;
  }
  if (walking || jumps || stands || dashing || !player.way.empty() ||
      player.input_skill != 0) {
    Interrupt(id, player);
  } else {
    Make(id, player, time);
    Fish(id, player, time);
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
  // Movement keys, dashes, skills and wings cancel click-to-move.
  if (walking || dashing || player.input_skill != 0 || player.air.wings) {
    player.way.clear();
  }
  // A skill waits for the landing, and for the end of a dash.
  if (player.input_skill != 0 && !dashing &&
      !nanommo::InTheAir(terrain_, At(player), player.air)) {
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
  player.chase.clear();
  player.chase_left = std::chrono::nanoseconds::zero();
  if (!player.way.empty()) {
    Follow(player, player.way, time);
    return;
  }
  Move(player, time);
}

bool World::WantsDash(const Player& player) const {
  return player.input_dashes != player.air.dash.presses &&
         CanDash(terrain_, At(player), player.air.dash, player.stats.pace);
}

void World::Move(Player& player, std::chrono::nanoseconds time) {
  Go(player, player.input_x, player.input_z, player.input_run, time);
}

void World::Go(Player& player, float to_x, float to_z, bool run,
               std::chrono::nanoseconds time) {
  Position at = At(player);
  if (player.waits && (player.air.dash.left > 0.0f ||
                       nanommo::InTheAir(terrain_, at, player.air))) {
    return;
  }
  const bool swims = terrain_.Swims(at);
  const uint32_t dashed = player.air.dash.count;
  const bool dashing = player.air.dash.left > 0.0f;
  nanommo::Move(terrain_, at, player.air,
                {.x = to_x,
                 .z = to_z,
                 .run = run,
                 .rise = player.input_rise,
                 .jumps = player.input_jumps,
                 .jump = player.input_jump,
                 .dashes = player.input_dashes,
                 .dash_yaw = player.input_dash_yaw},
                std::chrono::duration<float>(time).count(), &built_,
                player.stats.pace);
  // From the actual displacement, since a blocked move leaves the player idle.
  // From the input for a swimmer, whom the current moves, in the air and in a
  // dash.
  const bool dashes = dashing || player.air.dash.count != dashed;
  const bool keyed = swims || dashes || Aloft(at, player.air);
  const float dx = keyed ? to_x : at.x - player.x;
  const float dz = keyed ? to_z : at.z - player.z;
  if (dx == 0.0f && dz == 0.0f) {
    player.motion = Motion::kIdle;
  } else {
    player.motion = run ? Motion::kRun : Motion::kWalk;
    player.yaw = std::atan2(dx, dz);
  }
  if (player.air.dash.left > 0.0f) {
    player.yaw = player.air.dash.yaw;
  }
  MoveTo(player, at);
}

void World::Drift(Player& player, std::chrono::nanoseconds time) {
  Position at = At(player);
  Dash& dash = player.air.dash;
  dash.left = 0.0f;
  // A press in a normal swing waits for its blow.
  if (player.motion != Motion::kSkill || !player.effect.weapon()) {
    dash.presses = player.input_dashes;
  }
  if (!terrain_.Swims(at) && !Aloft(at, player.air)) {
    player.air.presses = player.input_jumps;
    return;
  }
  if (player.waits && Aloft(at, player.air)) {
    return;
  }
  nanommo::Move(
      terrain_, at, player.air,
      {.jumps = player.input_jumps, .dashes = dash.presses, .may_jump = false},
      std::chrono::duration<float>(time).count(), &built_, player.stats.pace);
  MoveTo(player, at);
}

void World::Follow(Player& player, std::deque<Position>& way,
                   std::chrono::nanoseconds time) {
  player.steered = true;
  const Position next = way.front();
  const float distance = std::hypot(next.x - player.x, next.z - player.z);
  const float step =
      player.stats.pace.run * std::chrono::duration<float>(time).count();
  if (distance > 0.0f) {
    const float share = std::min(distance / step, 1.0f);
    const Coordinate x = player.x;
    const Coordinate z = player.z;
    Go(player, (next.x - x) / distance * share, (next.z - z) / distance * share,
       true, time);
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
  // Repath at an interval, as the target moves.
  if (!paths_->Straight(terrain_, At(player), *to)) {
    player.chase_left -= time;
    if (player.chase_left <= std::chrono::nanoseconds::zero()) {
      const std::vector<Position> way = paths_->Route(
          terrain_, At(player), *to, Paths::Swims::kNo, blights_.Around());
      player.chase.assign(way.begin(), way.end());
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
  const float share =
      std::clamp((distance - reach * kCloseIn) / step, 0.0f, 1.0f);
  const Position from = At(player);
  Go(player, (to->x - player.x) / distance * share,
     (to->z - player.z) / distance * share, true, time);
  // Stops at the shore, since a swimmer can't use the skill.
  const Position at = At(player);
  if (terrain_.shape().liquid.lava() ? terrain_.Depth(at) > 0.0f
                                     : terrain_.Swims(at)) {
    MoveTo(player, from);
    player.motion = Motion::kIdle;
  }
}

std::optional<Position> World::Target(const Player& player, float reach) const {
  if (player.target_player == 0 &&
      (field_ == nullptr || monsters_.contains(player.target))) {
    const std::optional<Position> at =
        Within(monsters_, player.target, player, reach);
    return at && Reaches(At(player), *at, reach) ? at : std::nullopt;
  }
  if (player.target_player == 0) {
    const entt::registry& units = field_->units();
    const entt::entity unit = field_->Find(player.target);
    if (unit == entt::null ||
        !Fights(units.get<Side>(unit).faction, player.faction)) {
      return std::nullopt;
    }
    std::optional<Position> at;
    if (const Monster* boss = units.try_get<Monster>(unit)) {
      if (boss->motion != Motion::kDead) {
        at = At(*boss);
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
  // Lag-compensated, like the hits.
  if (!Within(players_, player.target_player, player, kAnyDistance)) {
    return std::nullopt;
  }
  const Position seen = Seen(player, player.target_player);
  if (!Reaches(At(player), seen, reach)) {
    return std::nullopt;
  }
  return seen;
}

bool World::Reaches(Position from, Position to, float reach) const {
  return DistanceBetween(terrain_.Within(from), terrain_.Within(to)) <= reach &&
         (reach == kAnyDistance || terrain_.Meets(from, to));
}

Position World::Seen(const Player& player, uint32_t other) const {
  if (player.behind > std::chrono::nanoseconds::zero()) {
    if (const std::optional<Position> then =
            history_.At(other, clock_ - player.behind)) {
      return *then;
    }
  }
  return At(players_.at(other));
}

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
  player.blast.reset();
}

void World::Stride(Player& player, const skills::Effect& effect) {
  if (effect.strides_size() == 0) {
    return;
  }
  const float ahead = AheadAt(
      effect, std::chrono::duration<float, std::milli>(player.cast).count());
  Position at = At(player);
  Walk(terrain_, at,
       InsideEdge(terrain_, player.cast_x + std::sin(player.yaw) * ahead),
       InsideEdge(terrain_, player.cast_z + std::cos(player.yaw) * ahead),
       &built_);
  MoveTo(player, at);
}

void World::Land(uint32_t id, Player& player, const skills::Effect& effect,
                 const skills::Blow& blow, int index, int blows) {
  const int level = FightingLevel(player);
  if (index == 0) {
    Heal(id, player, static_cast<int>(effect.heal()));
  }
  if (effect.damage() == 0) {
    return;
  }
  const float blast = effect.blast();
  if (blast > 0.0f) {
    if (index == 0) {
      player.blast = Target(player, effect.reach());
    }
    if (!player.blast) {
      return;
    }
  }
  const Position middle = player.blast.value_or(At(player));
  const float reach = blast > 0.0f ? blast : effect.reach();
  const auto strikes = [&](uint32_t aimed, uint32_t other, Position at) {
    return blast > 0.0f || ((effect.all() || other == aimed) &&
                            InArc(player, at, effect.arc()));
  };
  // The last blow takes the remainder.
  const float pace =
      effect.weapon() && effect.pace() > 0.0f ? effect.pace() : 1.0f;
  const int total =
      static_cast<int>(effect.damage()) +
      static_cast<int>(std::lround(
          pace * static_cast<float>(ExtraDamage(level) + player.stats.damage)));
  const int damage = total / blows + (index == blows - 1 ? total % blows : 0);
  // Skip evading monsters, or they could be killed from outside their leash.
  for (auto& [monster_id, monster] : monsters_) {
    if (strikes(player.target, monster_id, At(monster)) &&
        monster.motion != Motion::kDead && !monster.evading &&
        Reaches(middle, At(monster), reach)) {
      // No crowd control on bosses, or a group could push one out of its leash.
      if (!monster.boss()) {
        // The target stands in the middle of its blast, and goes back.
        const bool aimed = monster_id == player.target;
        Push(aimed ? At(player) : middle, monster, blow.push());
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
  if (field_ != nullptr) {
    field_->units().view<const Unit, Monster, const Side, Contest>().each(
        [&](const Unit& unit, Monster& boss, const Side& side,
            Contest& contest) {
          if (strikes(player.target, unit.id, At(boss)) &&
              Fights(side.faction, player.faction) &&
              boss.motion != Motion::kDead && !boss.evading &&
              Distance(middle, At(boss)) <= reach) {
            Wound(id, player, unit.id, boss, contest, damage);
          }
        });
    field_->units()
        .view<const Unit, Tower, const Side, Contest>(entt::exclude<Razed>)
        .each([&](const Unit& unit, Tower& tower, const Side& side,
                  Contest& contest) {
          const Position at{.x = tower.x, .z = tower.z};
          if (strikes(player.target, unit.id, at) &&
              Fights(side.faction, player.faction) && tower.health > 0 &&
              Distance(middle, at) <= reach) {
            Wound(id, player, unit.id, tower, contest, damage);
          }
        });
  }
  // Players are hit at their lag-compensated position, monsters at the current.
  if (duels_.Opponent(id) == 0 && !wars_.contains(player.guild) &&
      !Lands()[player.land].battle) {
    return;
  }
  for (auto& [other, them] : players_) {
    if (them.motion == Motion::kDead || !Hostile(id, other)) {
      continue;
    }
    const Position seen = Seen(player, other);
    if (strikes(player.target_player, other, seen) &&
        Reaches(middle, seen, reach)) {
      Hurt(id, other, them, damage);
    }
  }
}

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

void World::Push(Position from, Monster& monster, float metres) {
  const float distance = Distance(from, At(monster));
  if (metres == 0.0f || distance == 0.0f) {
    return;
  }
  monster.pushed_from_x = monster.x;
  monster.pushed_from_z = monster.z;
  monster.push_x = (monster.x - from.x) / distance * metres;
  monster.push_z = (monster.z - from.z) / distance * metres;
  monster.pushed = std::chrono::nanoseconds::zero();
}

// Ease-out quadratic over kPushTime.
bool World::Slide(Monster& monster, std::chrono::nanoseconds time) {
  if (monster.pushed >= kPushTime) {
    return false;
  }
  monster.pushed =
      std::min<std::chrono::nanoseconds>(monster.pushed + time, kPushTime);
  const float done = std::chrono::duration<float>(monster.pushed) /
                     std::chrono::duration<float>(kPushTime);
  const float eased = 1.0f - (1.0f - done) * (1.0f - done);
  Position at = At(monster);
  Prowl(terrain_, at,
        InsideEdge(terrain_, monster.pushed_from_x + monster.push_x * eased),
        InsideEdge(terrain_, monster.pushed_from_z + monster.push_z * eased),
        DeepestFor(monster, terrain_));
  MoveTo(monster, at);
  return true;
}

void World::Throw(Monster& monster, float lift) {
  const bool flying = monster.height > 0.0f || monster.rise > 0.0f;
  // Immune after kMostInAir, and during kSteady. A negative lift still applies.
  const bool spent = flying ? monster.in_air >= kMostInAir
                            : monster.steady > std::chrono::nanoseconds::zero();
  if (spent && lift >= 0.0f) {
    return;
  }
  // v = sqrt(2gh), measured to the lift height, so repeated hits don't stack.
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
  const int taken = std::min(damage, monster.health);
  monster.threat[id] += taken;
  monster.health -= taken;
  Event& hit = Record(Event::Kind::kHit, id, player);
  hit.monster = monster.kind;
  hit.monster_id = monster_id;
  hit.amount = static_cast<uint32_t>(damage);
  if (monster.health > 0) {
    while (monster.phase + 1 < monster.phases.size() &&
           FallenTo(monster, monster.phases[monster.phase + 1])) {
      ++monster.phase;
      calls_.emplace_back(monster_id, monster.phase);
    }
    return;
  }
  monster.motion = Motion::kDead;
  monster.respawn = monster.respawn_time;
  for (auto& [add_id, add] : monsters_) {
    if (add.called_by == monster_id) {
      add.health = 0;
      add.motion = Motion::kDead;
    }
  }
  if (!monster.boss()) {
    Reward(id, player, monster_id, monster);
    return;
  }
  const Player* most = nullptr;
  int taken_most = 0;
  int helped = 0;
  for (const auto& [helper, threat] : monster.threat) {
    const auto found = players_.find(helper);
    if (found == players_.end() ||
        threat * 100 < monster.max_health * kEnoughHelp) {
      continue;
    }
    Reward(helper, found->second, monster_id, monster);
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
    // The event names the player of the faction with the most damage.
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
    // The event names the last player of the faction to hit the tower.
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

void World::Reward(uint32_t id, Player& player, uint32_t monster_id,
                   const Monster& monster) {
  Record(Event::Kind::kKill, id, player).monster = monster.kind;
  const uint32_t experience =
      monster.corrupted
          ? Times(monster.experience, content_->corruption.creatures().reward())
          : monster.experience;
  if (Gain(player, experience)) {
    Record(Event::Kind::kLevel, id, player).level =
        static_cast<uint32_t>(LevelFor(player.experience).number);
  }
  Loot(id, player, monster_id, monster);
  Count(id, player, monster);
}

void World::Hurt(uint32_t from, uint32_t id, Player& player, int damage) {
  if (player.invincible) {
    return;
  }
  Interrupt(id, player);
  Dismount(player);
  player.no_mount = players_.at(from).no_mount = kNoMount;
  // No experience or loot. Kills score for the killer's guild or faction.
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
      const auto side = [this](uint32_t number) {
        const auto faction = content_->factions.find(number);
        return faction != content_->factions.end() ? Of(faction->second)
                                                   : Name("");
      };
      // Without names, as over their heads.
      const Sentence killed = Msg("A fighter of $0 killed a fighter of $1.",
                                  side(killer.faction), side(player.faction));
      for (const auto& [other, them] : players_) {
        Tell(other, killed, protocol::CHANNEL_LAND);
      }
    }
    return;
  }
  // Duels end at 1 health.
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

void World::Count(uint32_t id, Player& player, const Monster& monster) {
  const auto kind = content_->monsters.kinds.find(monster.kind);
  for (auto& [quest, kills] : player.quests) {
    const auto found = content_->quests.find(quest);
    if (found == content_->quests.end() ||
        kind == content_->monsters.kinds.end()) {
      continue;
    }
    const quests::Kill& kill = found->second.kill();
    if (!found->second.meet().empty() || kill.monster() != monster.kind ||
        kills >= kill.count()) {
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
  if (absl::Status stands = Stands(terrain_, player); !stands.ok()) {
    return stands;
  }
  Interrupt(id, player);
  player.way.clear();
  player.emote = emote;
  const std::chrono::milliseconds length(
      struck->second.move().keys().rbegin()->at_ms());
  player.emote_left = struck->second.ending() == skills::Emote::ONCE
                          ? length
                          : std::chrono::milliseconds::zero();
  // Restarts the animation on the clients when the same emote repeats.
  ++player.casts;
  return Msg(struck->second.says(), Name(player.name));
}

bool World::CanRide(const Player& player) const {
  return !Lands()[player.land].battle &&
         (player.air.wings ||
          !terrain_.InTown(player.x.metres(), player.z.metres())) &&
         !terrain_.Swims(At(player));
}

void World::Dismount(Player& player) const {
  if (!player.riding) {
    return;
  }
  player.riding = false;
  player.air.wings = false;
  Dress(player);
}

absl::Status World::Ride(uint32_t id) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You aren't playing."));
  }
  Player& player = found->second;
  if (player.air.wings) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get off in the air."));
  }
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
  const Duels::Duel* duel = duels_.Of(id);
  if (player.no_mount > std::chrono::nanoseconds::zero() ||
      (duel != nullptr && duel->state != Duels::State::kAsked)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get on in a fight with another player."));
  }
  if (nanommo::InTheAir(terrain_, At(player), player.air)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't get on in the air."));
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
  // Collected first, since Lose() erases from duels_.
  std::vector<uint32_t> losers;
  for (const auto& [challenger, duel] : duels_.all()) {
    if (duel.state != Duels::State::kFighting) {
      continue;
    }
    for (const uint32_t side : {duel.challenger, duel.challenged}) {
      const Player& player = players_.at(side);
      const bool strayed =
          std::hypot(player.x - duel.flag.x, player.z - duel.flag.z,
                     player.height - duel.flag.height) > Duels::kFlagReach;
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
  players_.at(id).target_player = 0;
  players_.at(winner).target_player = 0;
  Tell(id, Msg("$0 won the duel.", Name(players_.at(winner).name)));
  Tell(winner, Msg("You won the duel against $0.", Name(players_.at(id).name)));
}

void World::Act(Monster& monster, const std::vector<uint32_t>& around,
                std::chrono::nanoseconds time, uint32_t side) {
  RunDown(monster.cooldowns, time);
  const bool chilled = monster.chilled > std::chrono::nanoseconds::zero();
  monster.chilled =
      std::max(monster.chilled - time, std::chrono::nanoseconds::zero());
  if (monster.motion == Motion::kDead) {
    // Finish the fall of an airborne body.
    monster.pushed = kPushTime;
    Fly(monster, time);
    if (monster.called_by != 0) {
      return;
    }
    const std::chrono::nanoseconds before = monster.respawn;
    Revive(monster, time, random_);
    if (monster.motion != Motion::kDead) {
      Corrupt(monster);
    }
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
  const bool pushed = Slide(monster, time);
  if (Fly(monster, time)) {
    return;
  }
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
  // The target area was fixed at cast start, so a push doesn't move it.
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
  Hunt(monster, players_, around, terrain_, time, random_, paths_.get());
}

void World::CallAdds(uint32_t id, std::size_t phase) {
  // A copy, since spawning adds invalidates references into monsters_.
  const Monster boss = monsters_.at(id);
  if (boss.motion == Motion::kDead) {
    return;
  }
  for (const monsters::Add& add : boss.phases[phase].adds()) {
    const auto kind = content_->monsters.kinds.find(add.kind());
    if (kind == content_->monsters.kinds.end()) {
      continue;
    }
    for (uint32_t i = 0; i < add.count(); ++i) {
      const float angle = 2.0f * std::numbers::pi_v<float> *
                          static_cast<float>(i) /
                          static_cast<float>(add.count());
      Position at{.x = boss.x + kAddsAround * std::sin(angle),
                  .z = boss.z + kAddsAround * std::cos(angle),
                  .storey = boss.storey};
      if (!terrain_.Walkable(at)) {
        at = At(boss);
      }
      Monster called = MonsterOf(kind->second, at.x, at.z, at.storey);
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
      if (apart >= room || a.storey != b.storey) {
        continue;
      }
      // Coincident monsters separate at an angle derived from their indices.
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
  // Keep an attacking monster within its reach.
  const float away = std::hypot(x, z);
  const float most = monster.reach * kCloseIn;
  if (monster.motion == Motion::kAttack && away > most) {
    x *= most / away;
    z *= most / away;
  }
  Position at = At(monster);
  Prowl(terrain_, at, player.x + x, player.z + z,
        DeepestFor(monster, terrain_));
  MoveTo(monster, at);
  monster.yaw = std::atan2(player.x - monster.x, player.z - monster.z);
}

void World::Hit(Monster& monster) {
  const auto found = players_.find(monster.prey);
  if (found == players_.end()) {
    return;
  }
  Player& player = found->second;
  if (player.motion == Motion::kDead ||
      !Reaches(At(monster), At(player),
               monster.reach + terrain_.Inset(At(player)))) {
    return;
  }
  Strike(found->first, player, monster, monster.damage, monster.low);
}

void World::Strike(uint32_t id, Player& player, const Monster& monster,
                   int blow, float low) {
  if (monster.corrupted) {
    blow = Times(blow, content_->corruption.creatures().damage());
  }
  if (low <= 0.0f) {
    Hit(id, player, monster.kind, blow);
    return;
  }
  blows_.push_back({.player = id,
                    .kind = monster.kind,
                    .damage = blow,
                    .low = low,
                    .at = clock_});
}

void World::Judge() {
  // The age of a snapshot is measured with a jitter below half a tick.
  static constexpr std::chrono::milliseconds kJitter{25};
  std::erase_if(blows_, [this](const Blow& blow) {
    const auto found = players_.find(blow.player);
    if (found == players_.end() || found->second.motion == Motion::kDead) {
      return true;
    }
    Player& player = found->second;
    // Bots answer at once.
    const bool saw = player.saw + kJitter >= blow.at;
    if (!saw && clock_ - blow.at < kMostRewind) {
      return false;
    }
    const Position at = At(player);
    const bool over = (saw || player.heard > blow.at) &&
                      at.height.metres() > blow.low &&
                      nanommo::InTheAir(terrain_, at, player.air);
    if (!over) {
      Hit(blow.player, player, blow.kind, blow.damage);
    }
    return true;
  });
}

void World::Hit(uint32_t id, Player& player, uint32_t kind, int blow) {
  if (player.invincible) {
    return;
  }
  Interrupt(id, player);
  Dismount(player);
  Suffer(id, player, std::max(blow - player.stats.armour, 1), kind);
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
  const Position at = At(player);
  if (const SwimRules& liquid = terrain_.shape().liquid;
      liquid.lava() && terrain_.Depth(at) > 0.0f) {
    const float share = terrain_.Dives(at) ? liquid.burn_dived : liquid.burn;
    const int burn = std::max(
        static_cast<int>(
            std::lround(share * static_cast<float>(MaxHealthOf(player)))),
        1);
    Ignite(id, player, burn,
           std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::duration<float>(liquid.burn_lasts)));
    // Less again on the way up.
    player.burn = burn;
  }
  for (const Position& fire : fires_) {
    if (at.storey == fire.storey && at.height.metres() < kFireTall &&
        std::hypot(at.x.metres() - fire.x.metres(),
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

void World::Sicken(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const corruption::Ground& ground = blights_.ground();
  const Position at = At(player);
  if (player.invincible || player.motion == Motion::kDead ||
      ground.hurts() <= 0.0f || at.storey != 0 ||
      std::ranges::none_of(blights_.patches(), [&at](const Blighted& patch) {
        return Covers(patch, at.x.metres(), at.z.metres());
      })) {
    player.sickened = std::chrono::nanoseconds::zero();
    return;
  }
  if (nanommo::InTheAir(terrain_, at, player.air)) {
    return;
  }
  player.sickened += time;
  const std::chrono::milliseconds each(ground.hurts_ms());
  if (player.sickened >= each) {
    player.sickened -= each;
    Suffer(id, player, std::max(Times(MaxHealthOf(player), ground.hurts()), 1),
           0);
  }
}

void World::LandSkill(const Monster& monster, uint32_t side) {
  const Position aimed{
      .x = monster.cast_x, .z = monster.cast_z, .storey = monster.cast_storey};
  for (auto& [id, player] : players_) {
    const Position at = At(player);
    if (player.motion != Motion::kDead && Fights(side, player.faction) &&
        InShape(monster.casting, aimed, monster.yaw, at) &&
        (terrain_.Meets(aimed, at) ||
         Shoots(monster.casting, monster.casting.size(), aimed, at,
                terrain_))) {
      Strike(id, player, monster, static_cast<int>(monster.casting.damage()),
             monster.casting.low());
    }
  }
}

}  // namespace nanommo
