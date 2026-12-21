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

struct Trip {
  float to_x = 0.0f;
  float to_z = 0.0f;
  float closest = std::numeric_limits<float>::infinity();
  int stuck = 0;
  /// In meters from the end, how close counts as there.
  float there = 3.0f;
};

Place RandomGate(std::mt19937& random, int land);

/// Within 170 meters of the middle, or one time in five, through the gate.
Trip RandomTrip(std::mt19937& random, const Place& gate);

/// In meters, inside the Meadows' wall.
inline constexpr float kTownStroll = 14.0f;

/// Within `reach` meters of the middle, spread evenly.
Trip NearTrip(std::mt19937& random, float reach);

inline Trip TownTrip(std::mt19937& random) {
  return NearTrip(random, kTownStroll);
}

/// std::nullopt once it's there, or has stopped getting closer.
std::optional<protocol::Input> Travel(Trip& trip, float x, float z);

/// In meters past the edge of a monster's skill.
inline constexpr float kClear = 1.0f;

/// The way out of a monster's coming skill, if the bot's in one.
std::optional<protocol::Input> StepOut(
    const MonsterTable& table,
    const std::map<uint32_t, protocol::Monster>& monsters, float x, float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WANDER_H_
