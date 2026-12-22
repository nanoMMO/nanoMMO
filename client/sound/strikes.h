#ifndef NANOMMO_CLIENT_SOUND_STRIKES_H_
#define NANOMMO_CLIENT_SOUND_STRIKES_H_

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "client/sound/synth.h"
#include "common/content/items.pb.h"
#include "common/content/monsters.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// What a swing is swung with.
enum class Arm { kSword, kGreatsword, kSpear, kAxe, kHammer, kStaff };

constexpr std::array<Arm, 6> kArms = {Arm::kSword,  Arm::kGreatsword,
                                      Arm::kSpear,  Arm::kAxe,
                                      Arm::kHammer, Arm::kStaff};

/// A sword for what's no weapon.
Arm ArmOf(const items::Look& look);

/// What a blow lands on.
enum class Substance { kFlesh, kBone, kShell, kStone };

constexpr std::array<Substance, 4> kSubstances = {
    Substance::kFlesh, Substance::kBone, Substance::kShell, Substance::kStone};

Substance SubstanceOf(const monsters::Look& look);

/// How a skill is used, which its look leaves open.
struct Manner {
  Arm arm = Arm::kSword;
  /// Whether a foe is picked, for the fx there.
  bool target = true;
  /// How far through its run of swings this one is, from 0 to 1.
  float run = 0.0f;
};

/// From -1 for red to 1 for blue. A cold one rings higher.
float Coldness(uint32_t color);

/// A part of a skill's sound, which starts at one time.
struct Phrase {
  /// In seconds from the skill's start.
  float at = 0.0f;
  Samples dry;
  /// What the room gives back.
  Samples wet;
  /// When all of it stops, to leave a gap ahead of the main blow.
  float until = std::numeric_limits<float>::infinity();
  /// In seconds, for the room to go quiet.
  float room = 0.0f;
};

/// From the skill's fx, in the order of their times. Each seed makes a slightly
/// different take.
std::vector<Phrase> Phrases(const skills::Skill& skill, const Manner& manner,
                            uint32_t seed);

/// All of them, from the skill's start.
Stereo Together(const std::vector<Phrase>& phrases);

Stereo SkillSound(const skills::Skill& skill, const Manner& manner,
                  uint32_t seed);

/// When its blows land, in seconds from its start, as they're heard.
std::vector<float> BlowsOf(const skills::Skill& skill);

/// What the thing that's struck adds to a blow, such as a skeleton's rattle.
Samples Struck(Substance substance, uint32_t seed);

/// The same from behind other fighters, without its edge.
Stereo Muffled(const Stereo& sound);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_STRIKES_H_
