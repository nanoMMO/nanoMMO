#ifndef NANOMMO_CLIENT_SOUND_FOLEY_H_
#define NANOMMO_CLIENT_SOUND_FOLEY_H_

#include <array>
#include <cstdint>

#include "client/sound/synth.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

enum class Ground { kGrass, kSand, kRock, kSnow, kAsh, kStone, kWater, kWood };

constexpr std::array<Ground, 8> kGrounds = {
    Ground::kGrass, Ground::kSand,  Ground::kRock,  Ground::kSnow,
    Ground::kAsh,   Ground::kStone, Ground::kWater, Ground::kWood};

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

/// The water we wade in, the land's surface, a castle's stone, or the wood of
/// a bridge.
Ground GroundAt(const Terrain& terrain, int land, Position at);

/// Each seed makes a slightly different one.
Samples Step(Ground ground, uint32_t seed);

/// Leather as a weapon goes onto a back, and some steel as it's drawn.
Samples Slide(bool drawn, uint32_t seed);

/// Going into a gate.
Samples Departure(uint32_t seed);

/// Coming out of a gate, or entering the world.
Samples Arrival(int land);

/// Something put in the bag, with the ring of coins for gold.
Samples PickUp(bool gold, uint32_t seed);

/// For a chat line with the player's name in it.
Samples Mention();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_FOLEY_H_
