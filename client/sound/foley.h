#ifndef NANOMMO_CLIENT_SOUND_FOLEY_H_
#define NANOMMO_CLIENT_SOUND_FOLEY_H_

#include <array>
#include <cstdint>

#include "client/sound/synth.h"
#include "common/content/skills.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// What a foot comes down on, which is how the step sounds.
enum class Ground { kGrass, kSand, kRock, kSnow, kAsh, kStone, kWater };

constexpr std::array<Ground, 7> kGrounds = {
    Ground::kGrass, Ground::kSand,  Ground::kRock, Ground::kSnow,
    Ground::kAsh,   Ground::kStone, Ground::kWater};

/// How a land sounds: what each of its surfaces is underfoot, and the chord
/// that greets a player who comes into it, in hertz.
struct LandSound {
  Ground sand;
  Ground grass;
  Ground rock;
  Ground snow;
  std::array<float, 3> chord;
};

/// The sound of the land, by its place in Lands(), from its biome in the world
/// file, such as the Meadows' C major or the Crypt's diminished chord, which
/// doesn't settle.
LandSound SoundOf(int land);

/// What's underfoot there: the water we wade in, or the land's surface.
Ground GroundAt(const Terrain& terrain, int land, float x, float z);

/// One footstep: the heel, then the rest of the foot. Each seed makes one a
/// little different from the others.
Samples Step(Ground ground, uint32_t seed);

/// How cold the fx's colour is, from -1 for red to 1 for blue: a cold one
/// rings higher, and a warm one lower.
float Coldness(uint32_t color);

/// The sound of one of a skill's fx, from when it starts.
Samples FxSound(const skills::Fx& fx, uint32_t seed);

/// All the sounds of a skill's fx, each at its time: those at the target
/// with a monster picked, as the fx are drawn.
Samples SkillSound(const skills::Look& look, uint32_t seed, bool target);

/// Going through a gate: a rush up, as the screen covers the world.
Samples Departure(uint32_t seed);

/// Coming out into a land, as we enter the world or come through a gate, which
/// is air rising into a deep thump, and a low drone on the land's root.
Samples Arrival(int land);

/// Two soft bell notes, a fifth apart, for a line in the chat with the
/// player's name in it.
Samples Mention();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_FOLEY_H_
