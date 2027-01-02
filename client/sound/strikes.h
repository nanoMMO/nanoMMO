#ifndef NANOMMO_CLIENT_SOUND_STRIKES_H_
#define NANOMMO_CLIENT_SOUND_STRIKES_H_

#include <cstdint>
#include <vector>

#include "client/sound/impacts.h"
#include "client/sound/synth.h"
#include "common/content/monsters.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// Parameters of a skill sound that the look leaves open.
struct Manner {
  Arm arm = Arm::kSword;
  /// Adds the fx at the target.
  bool target = true;
  /// Position of a basic attack in the combo, [0, 1].
  float run = 0.0f;
};

/// [-1, 1], from red to blue. Cold colors get higher pitches.
float Coldness(uint32_t color);

/// True if the skill hits with the equipped weapon. False for a TRAIL that
/// throws a WAVE.
bool Bladed(const skills::Skill& skill);

/// Sound of a skill from the fx. A bladed skill comes in two parts, and a miss
/// plays the first alone. Each seed gives a different take.
///
///   CastSound  |--swish--charge--glow--------|
///   HitSound                  0 |--clang--|    from the first cut of the hit
///   HitSound                        1 |--clang--|
Stereo CastSound(const skills::Skill& skill, const Manner& manner,
                 uint32_t seed);
Stereo HitSound(const skills::Skill& skill, const Manner& manner, int beat,
                uint32_t seed);

/// Seconds from the start of a skill to each hit, by the fx for a
/// weapon skill.
std::vector<float> BeatTimes(const skills::Skill& skill);

/// Seconds from the start of the cast sound to the first cut, 0 without cuts.
float FirstCut(const skills::Skill& skill);

/// Layer that the material of the target adds to a HitSound, such as the rattle
/// of bones.
Samples Struck(monsters::Material material, uint32_t seed);

/// Low-passed version for the skills of other players.
Stereo Muffled(const Stereo& sound);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_STRIKES_H_
