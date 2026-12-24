#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <numbers>
#include <string>
#include <utility>

#include "absl/strings/ascii.h"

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

}  // namespace

void World::Pick(uint32_t id, uint32_t monster, uint32_t player) {
  const auto found = players_.find(id);
  if (found == players_.end()) {
    return;
  }
  const bool hostile = player != 0 && Hostile(id, player);
  found->second.target = hostile ? 0 : monster;
  found->second.target_player = hostile ? player : 0;
}

void World::SetSaw(uint32_t id, std::chrono::nanoseconds ago) {
  if (const auto found = players_.find(id); found != players_.end()) {
    found->second.saw = clock_ - ago;
    found->second.heard = clock_;
  }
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

}  // namespace nanommo
