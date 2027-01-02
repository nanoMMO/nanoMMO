#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/ascii.h"

#include "common/content/grip.h"
#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "server/world/field.h"
#include "server/world/levels.h"
#include "server/world/monsters.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

namespace {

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

Sentence GripAsked(const skills::Skill& skill) {
  return skill.grip() == skills::Skill::PAIR
             ? Msg("$0 takes a weapon in each hand.", Of(skill))
             : Msg("$0 takes a weapon held in both hands.", Of(skill));
}

// The blows of a skill share its damage by their weights, or evenly, and the
// last one takes the remainder.
int DamageOf(const Player& player, const skills::Effect& effect,
             const skills::Blow& blow, int index, int blows) {
  const float pace =
      effect.weapon() && effect.pace() > 0.0f ? effect.pace() : 1.0f;
  const int extra = ExtraDamage(FightingLevel(player)) + player.stats.damage;
  const int total =
      static_cast<int>(effect.damage()) +
      static_cast<int>(std::lround(pace * static_cast<float>(extra)));
  if (blow.damage() > 0) {
    return static_cast<int>(std::lround(static_cast<float>(total) *
                                        static_cast<float>(blow.damage()) /
                                        static_cast<float>(effect.damage())));
  }
  return total / blows + (index == blows - 1 ? total % blows : 0);
}

}  // namespace

// A blow of a skill at the moment that it lands.
struct World::Impact {
  uint32_t by = 0;
  Player& player;
  const skills::Effect& effect;
  const skills::Blow& blow;
  int damage = 0;
  // The player, or the blast, which stays where the target was at first.
  Position middle;
  // Meters from there.
  float reach = 0.0f;
  // A monster or a unit of the field. The barrier for a boss behind one.
  uint32_t aimed = 0;
};

bool World::TakesIn(const Impact& impact, uint32_t target, uint32_t other,
                    Position at) {
  return impact.effect.blast() > 0.0f ||
         ((impact.effect.all() || other == target) &&
          InArc(impact.player, at, impact.effect.arc()));
}

bool Rivals(const Player& player, const Player& other) {
  return Lands()[player.land].battle && player.faction != 0 &&
         other.faction != 0 && player.faction != other.faction;
}

bool World::Hostile(uint32_t id, uint32_t other) const {
  const auto player = scene_.players().find(id);
  const auto them = scene_.players().find(other);
  if (player == scene_.players().end() || them == scene_.players().end() ||
      other == id) {
    return false;
  }
  return other == dueling_.Opponent(id) ||
         wars_.Between(player->second, them->second) != nullptr ||
         Rivals(player->second, them->second);
}

void World::Pick(uint32_t id, uint32_t monster, uint32_t player) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return;
  }
  const bool hostile = player != 0 && Hostile(id, player);
  const auto creature = monsters_.find(monster);
  const bool peaceful =
      creature != monsters_.end() && creature->second.peaceful;
  found->second.picked = hostile || peaceful ? 0 : monster;
  found->second.picked_player = hostile ? player : 0;
  const uint32_t rival = found->second.target_player;
  const bool over = rival != 0 && !Hostile(id, rival);
  // The blows of a skill all go to the target that it started on, unless the
  // duel or the war with it is over.
  if (found->second.motion != Motion::kSkill || over) {
    TakePick(found->second);
  }
}

void World::TakePick(Player& player) {
  player.target = player.picked;
  player.target_player = player.picked_player;
}

void World::SetSaw(uint32_t id, std::chrono::nanoseconds ago) {
  if (const auto found = scene_.players().find(id);
      found != scene_.players().end()) {
    found->second.saw = scene_.clock() - ago;
    found->second.heard = scene_.clock();
  }
}

void World::UseSkill(uint32_t id, uint32_t skill) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return;
  }
  // One who sits gets up for it.
  if (const absl::Status stands = Stands(ground(), found->second);
      skill != 0 && found->second.sitting.seat == 0 && !stands.ok()) {
    scene_.Refuse(id, SentenceOf(stands));
    return;
  }
  const skills::Skill* wanted = FindSkill(scene_.content().skills, skill);
  if (wanted != nullptr && found->second.skills.contains(skill) &&
      !FitsGrip(*wanted, found->second.stats.grip)) {
    scene_.Refuse(id, GripAsked(*wanted));
    return;
  }
  found->second.input_skill = skill;
}

absl::Status World::Design(uint32_t id, const protocol::Design& design) {
  std::map<skills::Part::Kind, uint32_t> kinds;
  for (const uint32_t part : design.parts()) {
    const auto found = scene_.content().skills.parts.find(part);
    if (found == scene_.content().skills.parts.end() ||
        !kinds.emplace(found->second.kind(), part).second) {
      kinds.clear();
      break;
    }
  }
  const auto player = scene_.players().find(id);
  const bool made = !design.beats().empty();
  const uint32_t element = kinds[skills::Part::ELEMENT];
  const uint32_t number =
      made ? MadeId({.beats = {design.beats().begin(), design.beats().end()},
                     .element = element})
           : DesignedId(kinds[skills::Part::SHAPE], element,
                        kinds[skills::Part::MODIFIER]);
  const skills::Skill* designed = FindSkill(scene_.content().skills, number);
  if (made && (design.beats_size() < 2 ||
               design.parts_size() > (element != 0 ? 1 : 0) ||
               designed == nullptr || designed->effect().damage() == 0)) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A skill takes two to five moves, and one of them has to hit."));
  }
  if (player == scene_.players().end() || designed == nullptr) {
    return Refusal(
        absl::StatusCode::kInvalidArgument,
        Msg("A skill takes a shape, an element and at most one modifier."));
  }
  const uint32_t level = designed->level();
  if (LevelFor(player->second.experience).number < static_cast<int>(level)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can design that from level $0.", level));
  }
  if (player->second.skills.contains(number)) {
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
  player->second.skills.insert(number);
  player->second.designs[number] = name;
  scene_.Tell(id, Msg("You've designed $0.", Name(name)));
  return absl::OkStatus();
}

const skills::Skill* World::Usable(const Player& player, uint32_t id) const {
  if (!player.skills.contains(id) || player.cooldowns.contains(id)) {
    return nullptr;
  }
  const skills::Skill* found = FindSkill(scene_.content().skills, id);
  if (found == nullptr) {
    return nullptr;
  }
  const skills::Effect& effect = found->effect();
  if (!FitsGrip(*found, player.stats.grip) ||
      (effect.weapon() && player.stats.weapon == nullptr) ||
      (NeedsTarget(effect) && !Target(player, kAnyDistance).has_value())) {
    return nullptr;
  }
  return found;
}

void World::Start(Player& player, const skills::Skill& skill) {
  Begin(player, skill);
  Aim(player, player.effect.reach());
}

void World::Land(uint32_t id, Player& player, const skills::Effect& effect,
                 const skills::Blow& blow, int index, int blows) {
  if (index == 0) {
    scene_.Heal(id, player, static_cast<int>(effect.heal()));
  }
  if (effect.damage() == 0) {
    return;
  }
  const bool blast = effect.blast() > 0.0f;
  if (blast && index == 0) {
    player.blast = Target(player, effect.reach());
  }
  if (blast && !player.blast) {
    return;
  }
  Impact impact{.by = id,
                .player = player,
                .effect = effect,
                .blow = blow,
                .damage = DamageOf(player, effect, blow, index, blows),
                .middle = player.blast.value_or(At(player)),
                .reach = blast ? effect.blast() : effect.reach(),
                .aimed = battlefield_.field() != nullptr
                             ? battlefield_.field()->InFrontOf(player.target)
                             : player.target};
  if (effect.hops() && player.target != 0) {
    impact.aimed =
        HopAt(InReach(impact), impact.aimed, index).value_or(impact.aimed);
  }
  LandOnMonsters(impact);
  LandOnField(impact);
  LandOnPlayers(impact);
}

// Evading monsters are left out, or they could be killed from outside their
// leash.
bool World::Open(const Impact& impact, const Monster& monster) const {
  return monster.motion != Motion::kDead && !monster.evading &&
         !monster.peaceful &&
         scene_.Reaches(impact.middle, At(monster),
                        impact.reach + monster.girth);
}

bool World::Open(const Impact& impact, uint32_t unit, const Side& side,
                 const Monster& boss) const {
  return Fights(side.faction, impact.player.faction) &&
         battlefield_.field()->InFrontOf(unit) == unit && Open(impact, boss);
}

bool World::Open(const Impact& impact, const Side& side,
                 const Tower& tower) const {
  return Fights(side.faction, impact.player.faction) && tower.health > 0 &&
         scene_.Reaches(impact.middle, At(tower), impact.reach + tower.girth);
}

std::vector<uint32_t> World::InReach(const Impact& impact) const {
  std::vector<uint32_t> ids;
  for (const auto& [id, monster] : monsters_) {
    if (Open(impact, monster)) {
      ids.push_back(id);
    }
  }
  if (const Field* field = battlefield_.field(); field != nullptr) {
    field->units().view<const Unit, const Monster, const Side>().each(
        [&](const Unit& unit, const Monster& boss, const Side& side) {
          if (Open(impact, unit.id, side, boss)) {
            ids.push_back(unit.id);
          }
        });
    field->units()
        .view<const Unit, const Tower, const Side>(entt::exclude<Razed>)
        .each([&](const Unit& unit, const Tower& tower, const Side& side) {
          if (Open(impact, side, tower)) {
            ids.push_back(unit.id);
          }
        });
  }
  std::ranges::sort(ids);
  return ids;
}

RolledBlow World::RollFor(const Impact& impact, std::optional<int> dodge) {
  return RollBlow(scene_.content().combat, impact.player.stats, dodge,
                  impact.damage, scene_.rng());
}

void World::LandOnMonsters(const Impact& impact) {
  const skills::Effect& effect = impact.effect;
  for (auto& [id, monster] : monsters_) {
    if (!TakesIn(impact, impact.aimed, id, At(monster)) ||
        !Open(impact, monster)) {
      continue;
    }
    const RolledBlow rolled = RollFor(impact, monster.dodge);
    if (rolled.result != protocol::HIT_MISSED) {
      // No crowd control on bosses, or a group could push one out of its leash.
      if (!monster.boss()) {
        // The target stands in the middle of its blast, and goes back.
        const bool aimed = id == impact.aimed;
        if (KnocksBack(impact)) {
          Push(aimed ? At(impact.player) : impact.middle, monster,
               impact.blow.push());
        }
        Throw(monster, impact.blow.lift());
        monster.chilled = std::max<std::chrono::nanoseconds>(
            monster.chilled, std::chrono::milliseconds(effect.chill_ms()));
      }
      if (effect.burn_ms() > 0) {
        monster.burnt_by = impact.by;
        monster.burn = static_cast<int>(effect.burn());
        monster.burning = std::chrono::milliseconds(effect.burn_ms());
      }
    }
    Hurt(impact.by, impact.player, id, monster, rolled);
  }
}

void World::LandOnField(const Impact& impact) {
  if (battlefield_.field() == nullptr) {
    return;
  }
  entt::registry& units = battlefield_.field()->units();
  units.view<const Unit, Monster, const Side, Contest>().each(
      [&](const Unit& unit, Monster& boss, const Side& side, Contest& contest) {
        if (TakesIn(impact, impact.aimed, unit.id, At(boss)) &&
            Open(impact, unit.id, side, boss)) {
          Wound(impact.by, impact.player, unit.id, boss, contest,
                RollFor(impact, boss.dodge));
        }
      });
  units.view<const Unit, Tower, const Side, Contest>(entt::exclude<Razed>)
      .each([&](const Unit& unit, Tower& tower, const Side& side,
                Contest& contest) {
        if (TakesIn(impact, impact.aimed, unit.id, At(tower)) &&
            Open(impact, side, tower)) {
          Wound(impact.by, impact.player, unit.id, tower, contest,
                RollFor(impact, std::nullopt));
        }
      });
}

// Players are hit at their lag-compensated position, monsters at the current.
void World::LandOnPlayers(const Impact& impact) {
  const Player& player = impact.player;
  if (dueling_.Opponent(impact.by) == 0 && !wars_.AtWar(player.guild) &&
      !Lands()[player.land].battle) {
    return;
  }
  for (auto& [other, them] : scene_.players()) {
    if (them.motion == Motion::kDead || !Hostile(impact.by, other)) {
      continue;
    }
    const Position seen = Seen(player, other);
    if (TakesIn(impact, player.target_player, other, seen) &&
        scene_.Reaches(impact.middle, seen, impact.reach)) {
      Hurt(impact.by, other, them, RollFor(impact, them.stats.dodge));
    }
  }
}

void World::Burn(uint32_t id, Monster& monster, std::chrono::nanoseconds time) {
  if (monster.burning <= std::chrono::nanoseconds::zero()) {
    return;
  }
  const auto before = std::chrono::ceil<std::chrono::seconds>(monster.burning);
  monster.burning -= time;
  const auto player = scene_.players().find(monster.burnt_by);
  if (player == scene_.players().end() || monster.motion == Motion::kDead ||
      monster.evading) {
    monster.burning = std::chrono::nanoseconds::zero();
  } else if (std::chrono::ceil<std::chrono::seconds>(monster.burning) <
             before) {
    Hurt(monster.burnt_by, player->second, id, monster,
         {.damage = monster.burn});
  }
}

bool World::KnocksBack(const Impact& impact) {
  if (impact.blow.push() < kKnockback) {
    return true;
  }
  const float chance = impact.effect.has_push_chance()
                           ? impact.effect.push_chance()
                           : scene_.content().skills.push_chance;
  return chance >= 1.0f || std::bernoulli_distribution(chance)(scene_.rng());
}

void World::Push(Position from, Monster& monster, float metres) {
  const float distance = Distance(from, At(monster));
  // Less than this is what rounding leaves of kMostPushed.
  constexpr float kLeast = 0.01f;
  metres = std::min(metres, kMostPushed - monster.shoved);
  if (metres < kLeast || distance == 0.0f) {
    return;
  }
  monster.firm = kSteady;
  monster.pushed_from_x = monster.x;
  monster.pushed_from_z = monster.z;
  monster.push_x = (monster.x - from.x) / distance * metres;
  monster.push_z = (monster.z - from.z) / distance * metres;
  monster.pushed = std::chrono::nanoseconds::zero();
}

// Ease-out quadratic over kPushTime.
bool World::Slide(Monster& monster, std::chrono::nanoseconds time) {
  if (monster.pushed >= kPushTime) {
    RunDown(monster.firm, time);
    if (monster.firm == std::chrono::nanoseconds::zero()) {
      monster.shoved = 0.0f;
    }
    return false;
  }
  const auto share = [](std::chrono::nanoseconds pushed) {
    const float left = 1.0f - std::chrono::duration<float>(pushed) /
                                  std::chrono::duration<float>(kPushTime);
    return 1.0f - left * left;
  };
  const float before = share(monster.pushed);
  monster.pushed =
      std::min<std::chrono::nanoseconds>(monster.pushed + time, kPushTime);
  const float eased = share(monster.pushed);
  // Counted as it slides, since a later push cuts this one short.
  monster.shoved +=
      (eased - before) * std::hypot(monster.push_x, monster.push_z);
  Position at = At(monster);
  const Position to =
      ground().Inside(monster.pushed_from_x + monster.push_x * eased,
                      monster.pushed_from_z + monster.push_z * eased);
  Hurry(monster, ground(), at, to.x, to.z);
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
    RunDown(monster.steady, time);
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
                 Monster& monster, const RolledBlow& blow) {
  player.calm = {};
  const int taken = std::min(blow.damage, monster.health);
  // A miss provokes it too.
  monster.threat[id] += std::max(taken, 1);
  monster.health -= taken;
  Event& hit = scene_.Record(Event::Kind::kHit, id, player);
  hit.monster = monster.kind;
  hit.monster_id = monster_id;
  hit.amount = static_cast<uint32_t>(blow.damage);
  hit.result = blow.result;
  hit.roll = blow.roll;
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
  delve_.Kill(monster.kind);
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
    const auto found = scene_.players().find(helper);
    if (found == scene_.players().end() ||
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
  if (delve_.staged()) {
    AnnounceLast(monster, most, helped);
    return;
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

void World::AnnounceLast(const Monster& boss, const Player* most, int helped) {
  Announce(boss, [&](Part name) {
    if (most == nullptr) {
      return Msg("The $0 has fallen.", std::move(name));
    }
    if (helped < 2) {
      // Translators: $1 is who took the most of its health.
      return Msg("The $0 has fallen to $1.", std::move(name), Name(most->name));
    }
    // Translators: $1 is who took the most of its health, and $2 how many
    // others helped.
    return MsgN("The $0 has fallen to $1 and $2 other.",
                "The $0 has fallen to $1 and $2 others.",
                static_cast<uint64_t>(helped - 1), std::move(name),
                Name(most->name), helped - 1);
  });
}

void World::Wound(uint32_t id, Player& player, uint32_t unit, Monster& boss,
                  Contest& contest, const RolledBlow& blow) {
  player.calm = {};
  const int taken = std::min(blow.damage, boss.health);
  boss.threat[id] += std::max(taken, 1);
  boss.health -= taken;
  Credit(id, player, unit, boss.kind, contest, taken, blow);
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
                  Contest& contest, const RolledBlow& blow) {
  player.calm = {};
  const int taken = std::min(blow.damage, tower.health);
  tower.health -= taken;
  tower.quiet = {};
  tower.attackers[id] = Field::kAnswers;
  Credit(id, player, unit, tower.kind, contest, taken, blow);
}

void World::Credit(uint32_t id, const Player& player, uint32_t unit,
                   uint32_t kind, Contest& contest, int taken,
                   const RolledBlow& blow) {
  Taken& faction = contest.by_faction[player.faction];
  faction.health += taken;
  faction.last = steps_;
  faction.player = id;
  Event& hit = scene_.Record(Event::Kind::kHit, id, player);
  hit.monster = kind;
  hit.monster_id = unit;
  hit.amount = static_cast<uint32_t>(blow.damage);
  hit.result = blow.result;
  hit.roll = blow.roll;
}

void World::Reward(uint32_t id, Player& player, uint32_t monster_id,
                   const Monster& monster) {
  scene_.Record(Event::Kind::kKill, id, player).monster = monster.kind;
  const uint32_t experience =
      monster.corrupted
          ? Times(monster.experience,
                  scene_.content().corruption.creatures().reward())
          : monster.experience;
  if (Gain(player, experience)) {
    scene_.Record(Event::Kind::kLevel, id, player).level =
        static_cast<uint32_t>(LevelFor(player.experience).number);
  }
  bags_.Loot(id, player, monster_id, monster);
  quests_.Count(id, player, monster);
}

void World::Hurt(uint32_t from, uint32_t id, Player& player,
                 const RolledBlow& blow) {
  if (player.Unharmed()) {
    return;
  }
  player.calm = scene_.players().at(from).calm = {};
  if (blow.result == protocol::HIT_MISSED) {
    Event& missed = scene_.Record(Event::Kind::kHurt, id, player);
    missed.striker = from;
    missed.result = blow.result;
    return;
  }
  scene_.Interrupt(id, player);
  scene_.Dismount(player);
  player.no_mount = scene_.players().at(from).no_mount = kNoMount;
  // No experience or loot. Kills score for the killer's guild or faction.
  if (from != dueling_.Opponent(id)) {
    const int taken = std::min(blow.damage, player.health);
    player.health -= taken;
    Event& hurt = scene_.Record(Event::Kind::kHurt, id, player);
    hurt.striker = from;
    hurt.amount = static_cast<uint32_t>(taken);
    hurt.result = blow.result;
    if (player.health > 0) {
      return;
    }
    player.motion = Motion::kDead;
    player.respawn = kRespawnTime;
    player.way.clear();
    const Player& killer = scene_.players().at(from);
    const auto side = [this](uint32_t number) {
      const auto faction = scene_.content().factions.find(number);
      return faction != scene_.content().factions.end() ? Of(faction->second)
                                                        : Name("");
    };
    // Rivals are told without names, as over their heads.
    scene_.Record(Event::Kind::kDeath, id, player).cause =
        Rivals(killer, player)
            ? Msg("You were slain by a fighter of $0.", side(killer.faction))
            : Msg("You were slain by $0.", Name(killer.name));
    if (const War* war = wars_.Between(killer, player); war != nullptr) {
      wars_.Count({.war = war->id,
                   .killer = from,
                   .victim = id,
                   .guild = killer.guild});
    }
    if (Rivals(killer, player)) {
      battlefield_.Count(
          {.killer = from, .victim = id, .faction = killer.faction});
      if (battlefield_.field() != nullptr) {
        battlefield_.field()->Score(killer.faction, Field::kKillScore);
      }
      const Sentence killed = Msg("A fighter of $0 killed a fighter of $1.",
                                  side(killer.faction), side(player.faction));
      for (const auto& [other, them] : scene_.players()) {
        scene_.Tell(other, killed, protocol::CHANNEL_LAND);
      }
    }
    return;
  }
  // Duels end at 1 health.
  const int taken = std::min(blow.damage, player.health - 1);
  if (taken > 0) {
    player.health -= taken;
    Event& hurt = scene_.Record(Event::Kind::kHurt, id, player);
    hurt.striker = from;
    hurt.amount = static_cast<uint32_t>(taken);
    hurt.result = blow.result;
  }
  if (taken < blow.damage) {
    dueling_.Lose(id);
  }
}

void World::Hit(uint32_t id, Player& player, uint32_t kind, int blow) {
  if (player.Unharmed()) {
    return;
  }
  scene_.Interrupt(id, player);
  scene_.Dismount(player);
  Suffer(id, player, std::max(blow - player.stats.armour, 1), Harm::kBlow,
         kind);
}

Sentence World::CauseOf(Harm harm, uint32_t monster) const {
  switch (harm) {
    case Harm::kFire:
      return Msg("You burned to death.");
    case Harm::kCorruption:
      return Msg("You were slain by the corruption.");
    case Harm::kBlow:
      break;
  }
  const auto& kinds = scene_.content().monsters.kinds;
  const auto kind = kinds.find(monster);
  return kind != kinds.end()
             ? Msg("You were slain by the $0.", Of(kind->second))
             : Sentence();
}

void World::Suffer(uint32_t id, Player& player, int damage, Harm harm,
                   uint32_t monster) {
  player.calm = {};
  player.health = std::max(player.health - damage, 0);
  Event& hurt = scene_.Record(Event::Kind::kHurt, id, player);
  hurt.monster = monster;
  hurt.amount = static_cast<uint32_t>(damage);
  if (player.health > 0) {
    return;
  }
  scene_.Interrupt(id, player);
  player.motion = Motion::kDead;
  player.respawn = kRespawnTime;
  player.way.clear();
  player.burning = std::chrono::nanoseconds::zero();
  Event& death = scene_.Record(Event::Kind::kDeath, id, player);
  death.monster = monster;
  death.cause = CauseOf(harm, monster);
}

void World::Ignite(uint32_t id, Player& player, int burn,
                   std::chrono::nanoseconds lasting) {
  if (player.Unharmed() || player.motion == Motion::kDead || burn <= 0) {
    return;
  }
  const bool lit = player.burning <= std::chrono::nanoseconds::zero();
  player.burning = std::max(player.burning, lasting);
  player.burn = lit ? burn : std::max(player.burn, burn);
  if (lit) {
    player.burnt = std::chrono::nanoseconds::zero();
    Suffer(id, player, burn, Harm::kFire);
  }
}

void World::Scorch(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const Position at = At(player);
  const Terrain& tile = ground().At(at);
  if (const SwimRules& liquid = tile.shape().liquid;
      liquid.lava() && tile.Depth(at) > 0.0f) {
    const float share = tile.Dives(at) ? liquid.burn_dived : liquid.burn;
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
    Suffer(id, player, player.burn, Harm::kFire);
  }
  if (player.burning <= std::chrono::nanoseconds::zero()) {
    player.burning = std::chrono::nanoseconds::zero();
  }
}

void World::Sicken(uint32_t id, Player& player, std::chrono::nanoseconds time) {
  const Position at = At(player);
  const Blights& blights =
      blights_[ground().IndexAt(at.x.metres(), at.z.metres())];
  const corruption::Ground& corrupted = blights.ground();
  if (player.Unharmed() || player.motion == Motion::kDead ||
      corrupted.hurts() <= 0.0f || at.storey != 0 ||
      std::ranges::none_of(blights.patches(), [&at](const Blighted& patch) {
        return Covers(patch, at.x.metres(), at.z.metres());
      })) {
    player.sickened = std::chrono::nanoseconds::zero();
    return;
  }
  if (nanommo::InTheAir(ground(), at, player.air)) {
    return;
  }
  player.sickened += time;
  const std::chrono::milliseconds each(corrupted.hurts_ms());
  if (player.sickened >= each) {
    player.sickened -= each;
    Suffer(id, player,
           std::max(Times(MaxHealthOf(player), corrupted.hurts()), 1),
           Harm::kCorruption);
  }
}

void World::Recover(uint32_t id, Player& player,
                    std::chrono::nanoseconds time) {
  if (dueling_.Opponent(id) != 0) {
    player.calm = {};
    return;
  }
  const std::chrono::nanoseconds before = player.calm;
  player.calm += time;
  const int most = MaxHealthOf(player);
  if (player.motion != Motion::kDead && player.health < most) {
    player.health =
        std::min(player.health + Recovered(scene_.content().combat.recovery(),
                                           most, before, player.calm),
                 most);
  }
}

}  // namespace nanommo
