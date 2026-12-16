#ifndef NANOMMO_TOOLS_BOT_WANDER_H_
#define NANOMMO_TOOLS_BOT_WANDER_H_

#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <random>

#include "common/content/monsters.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

protocol::Input RandomDirection(std::mt19937& random);

std::chrono::milliseconds RandomHold(std::mt19937& random);

/// Somewhere a bot heads for, across the island.
struct Trip {
  float to_x = 0.0f;
  float to_z = 0.0f;
  float closest = std::numeric_limits<float>::infinity();
  int stuck = 0;
  /// How close to the end counts as there, in metres.
  float there = 3.0f;
};

/// One of the land's gates, at random, as players go through each of them.
Place RandomGate(std::mt19937& random, int land);

/// A place within 170 metres of the middle, where most of the island is, or
/// on one trip in five, the middle of the gate, which takes the bot to
/// another land, as players go there too.
Trip RandomTrip(std::mt19937& random, const Place& gate);

/// How far from the middle of a land a bot that strolls round its town goes,
/// in metres, well inside the Meadows' wall.
inline constexpr float kTownStroll = 14.0f;

/// A place within `reach` metres of the land's middle, spread evenly.
Trip NearTrip(std::mt19937& random, float reach);

/// A place in the town round the land's middle, for a bot that strolls there
/// as someone looking round does, at a walk.
inline Trip TownTrip(std::mt19937& random) {
  return NearTrip(random, kTownStroll);
}

/// Running towards the end of the trip, from x and z, or nothing once the bot
/// is there, or has stopped getting closer.
std::optional<protocol::Input> Travel(Trip& trip, float x, float z);

/// How far past the edge of a monster's skill on its way a bot keeps, in
/// metres, so that it doesn't step back in as the skill lands.
inline constexpr float kClear = 1.0f;

/// Running out of a monster's coming skill while the bot at x and z is in it or
/// within kClear of its end, as players learn to, straight away from the
/// monster or out of a cone's side where that's nearer. Monsters are by id.
std::optional<protocol::Input> StepOut(
    const MonsterTable& table,
    const std::map<uint32_t, protocol::Monster>& monsters, float x, float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WANDER_H_
