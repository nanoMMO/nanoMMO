#include "client/figures/blows.h"

#include <algorithm>
#include <cmath>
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

bool InReach(const skills::Skill& skill, const items::Weapon* weapon,
             const Figure& attacker, const Figure& other,
             const std::vector<Figure>& figures) {
  // Tolerance for the interpolation delay of other figures, in meters.
  constexpr float kSlack = 0.5f;
  const skills::Effect& effect = skill.effect();
  if (effect.blast() > 0.0f) {
    const Figure* middle = MiddleOf(attacker, figures);
    return middle != nullptr &&
           std::hypot(other.position.x - middle->position.x,
                      other.position.z - middle->position.z) <=
               effect.blast() + kSlack;
  }
  const float reach = (effect.weapon() && weapon != nullptr ? weapon->reach()
                                                            : effect.reach()) +
                      kSlack;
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
  return figure.to != protocol::MOTION_DEAD || figure.to_time < kJustDied;
}

}  // namespace

// The hold grows by half per meter of push or lift.
std::vector<Beat> BeatsOf(const skills::Skill& skill,
                          const items::Weapon* weapon) {
  static constexpr float kHeaviest = 2.5f;
  auto weight = [](float push, float lift) {
    return std::min(1.0f + 0.5f * (push + std::abs(lift)), kHeaviest);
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
                               const std::vector<Figure>& figures) {
  std::vector<uint32_t> struck;
  if (!Damages(skill)) {
    return struck;
  }
  for (const Figure& other : figures) {
    if (other.monster && Strikable(other) &&
        (skill.effect().all() || skill.effect().blast() > 0.0f ||
         other.id == attacker.target) &&
        InReach(skill, weapon, attacker, other, figures)) {
      struck.push_back(other.id);
    }
  }
  return struck;
}

bool StrikesRival(const skills::Skill& skill, const items::Weapon* weapon,
                  const Figure& attacker, const std::vector<Figure>& figures) {
  return attacker.target_player != 0 && Damages(skill) &&
         std::ranges::any_of(figures, [&](const Figure& other) {
           return !other.monster && !other.npc &&
                  other.id == attacker.target_player && Strikable(other) &&
                  InReach(skill, weapon, attacker, other, figures);
         });
}

}  // namespace nanommo
