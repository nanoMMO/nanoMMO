#include "client/figures/blows.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace nanommo {

namespace {

// Seconds after death in which a monster still counts as hit.
constexpr float kJustDied = 0.2f;

bool Damages(const skills::Skill& skill) {
  return skill.effect().damage() != 0 || skill.effect().weapon();
}

// The target, around which Effect.blast hits. nullptr if it's gone.
const Figure* MiddleOf(const Figure& attacker,
                       const std::vector<Figure>& figures) {
  const auto found = std::ranges::find_if(figures, [&](const Figure& other) {
    return attacker.target_player != 0
               ? !other.monster && !other.npc &&
                     other.id == attacker.target_player
               : other.monster && other.id == attacker.target;
  });
  return found != figures.end() ? &*found : nullptr;
}

bool InReach(const skills::Effect& effect, const items::Weapon* weapon,
             const Figure& attacker, const Figure& other,
             const std::vector<Figure>& figures) {
  // Tolerance for the interpolation delay of other figures, in meters.
  constexpr float kSlack = 0.5f;
  if (effect.blast() > 0.0f) {
    const Figure* middle = MiddleOf(attacker, figures);
    return middle != nullptr &&
           std::hypot(other.position.x - middle->position.x,
                      other.position.z - middle->position.z) <=
               effect.blast() + other.girth + kSlack;
  }
  const float reach = (effect.weapon() && weapon != nullptr ? weapon->reach()
                                                            : effect.reach()) +
                      other.girth + kSlack;
  const float dx = other.position.x - attacker.position.x;
  const float dz = other.position.z - attacker.position.z;
  if (std::hypot(dx, dz) > reach) {
    return false;
  }
  if (effect.arc() <= 0.0f) {
    return true;
  }
  const float off =
      std::abs(std::remainder(std::atan2(dx, dz) - attacker.yaw, 2.0f * PI));
  return off <= effect.arc() * DEG2RAD / 2.0f;
}

bool Strikable(const Figure& figure) {
  return !figure.peaceful &&
         (figure.to != protocol::MOTION_DEAD || figure.to_time < kJustDied);
}

}  // namespace

// The hold grows by 1.25 per meter of push and by half per meter of lift.
std::vector<Beat> BeatsOf(const skills::Skill& skill,
                          const items::Weapon* weapon) {
  static constexpr float kHeaviest = 2.5f;
  auto weight = [](float push, float lift) {
    return std::min(1.0f + 1.25f * push + 0.5f * std::abs(lift), kHeaviest);
  };
  const skills::Effect& effect = skill.effect();
  std::vector<Beat> beats;
  for (const skills::Blow& blow : effect.blows()) {
    beats.push_back({.at = static_cast<float>(blow.at_ms()) / 1000.0f,
                     .weight = weight(blow.push(), blow.lift())});
  }
  if (beats.empty()) {
    const float pace = effect.pace() > 0.0f ? effect.pace() : 1.0f;
    const float hit = effect.weapon() && weapon != nullptr
                          ? pace * static_cast<float>(weapon->hit_ms())
                          : static_cast<float>(effect.hit_ms());
    beats.push_back(
        {.at = hit / 1000.0f, .weight = weight(effect.push(), 0.0f)});
  }
  return beats;
}

std::vector<uint32_t> StruckBy(const skills::Skill& skill,
                               const items::Weapon* weapon,
                               const Figure& attacker,
                               const std::vector<Figure>& figures, int beat) {
  std::vector<uint32_t> struck;
  if (!Damages(skill)) {
    return struck;
  }
  if (skill.effect().hops()) {
    if (const auto hop = HopOf(skill, attacker, figures, beat)) {
      struck.push_back(*hop);
    }
    return struck;
  }
  const skills::Effect effect = EffectAt(skill.effect(), beat);
  for (const Figure& other : figures) {
    if (other.monster && Strikable(other) &&
        (effect.all() || effect.blast() > 0.0f ||
         other.id == attacker.target) &&
        InReach(effect, weapon, attacker, other, figures)) {
      struck.push_back(other.id);
    }
  }
  return struck;
}

std::optional<uint32_t> HopOf(const skills::Skill& skill,
                              const Figure& attacker,
                              const std::vector<Figure>& figures, int beat) {
  std::vector<uint32_t> near;
  for (const Figure& other : figures) {
    // Without a tolerance, as one more monster would shift those after it.
    const float away = std::hypot(other.position.x - attacker.position.x,
                                  other.position.z - attacker.position.z);
    const bool ally = other.faction != 0 && other.faction == attacker.faction;
    if (attacker.target != 0 && other.monster && !ally && Strikable(other) &&
        away <= skill.effect().reach() + other.girth) {
      near.push_back(other.id);
    }
  }
  std::ranges::sort(near);
  return HopAt(near, attacker.target, beat);
}

std::vector<uint32_t> RivalsStruckBy(const skills::Skill& skill,
                                     const items::Weapon* weapon,
                                     const Figure& attacker,
                                     const std::vector<Figure>& figures,
                                     int beat, bool battle) {
  std::vector<uint32_t> struck;
  if (!Damages(skill)) {
    return struck;
  }
  const skills::Effect effect = EffectAt(skill.effect(), beat);
  const bool area = effect.all() || effect.blast() > 0.0f;
  for (const Figure& other : figures) {
    if (other.monster || other.npc || other.id == attacker.id) {
      continue;
    }
    const bool rival = battle && area && attacker.faction != 0 &&
                       other.faction != 0 && other.faction != attacker.faction;
    if ((rival || other.id == attacker.target_player) && Strikable(other) &&
        InReach(effect, weapon, attacker, other, figures)) {
      struck.push_back(other.id);
    }
  }
  return struck;
}

}  // namespace nanommo
