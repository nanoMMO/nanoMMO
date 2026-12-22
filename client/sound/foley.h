#ifndef NANOMMO_CLIENT_SOUND_FOLEY_H_
#define NANOMMO_CLIENT_SOUND_FOLEY_H_

#include <array>
#include <cstdint>

#include "client/sound/synth.h"
#include "common/content/skills.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

enum class Ground { kGrass, kSand, kRock, kSnow, kAsh, kStone, kWater };

constexpr std::array<Ground, 7> kGrounds = {
    Ground::kGrass, Ground::kSand,  Ground::kRock, Ground::kSnow,
    Ground::kAsh,   Ground::kStone, Ground::kWater};

/// The chord, in hertz, greets a player who comes in.
struct LandSound {
  Ground sand;
  Ground grass;
  Ground rock;
  Ground snow;
  std::array<float, 3> chord;
};

/// By the land's place in Lands().
LandSound SoundOf(int land);

/// The water we wade in, the land's surface, or a castle's stone.
Ground GroundAt(const Terrain& terrain, int land, Position at);

/// Each seed makes a slightly different one.
Samples Step(Ground ground, uint32_t seed);

/// From -1 for red to 1 for blue. A cold one rings higher.
float Coldness(uint32_t color);

Samples FxSound(const skills::Fx& fx, uint32_t seed);

/// The fx at the target are in it when target is true.
Samples SkillSound(const skills::Look& look, uint32_t seed, bool target);

/// Going into a gate.
Samples Departure(uint32_t seed);

/// Coming out of a gate, or entering the world.
Samples Arrival(int land);

/// For a chat line with the player's name in it.
Samples Mention();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_FOLEY_H_
