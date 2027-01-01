#ifndef NANOMMO_SERVER_WORLD_WORLD_HELPERS_H_
#define NANOMMO_SERVER_WORLD_WORLD_HELPERS_H_

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include "absl/status/status.h"

#include "common/protocol/messages.h"
#include "common/terrain/ground.h"
#include "server/world/levels.h"
#include "server/world/world.h"

// Shared by the world*.cc files, which define the members of World.
namespace nanommo {

inline float Distance(const Player& player, const Monster& monster) {
  return std::hypot(monster.x - player.x, monster.z - player.z);
}

inline float Distance(const Player& a, const Player& b) {
  return std::hypot(b.x - a.x, b.z - a.z);
}

inline float Distance(Position a, Position b) {
  return std::hypot(b.x - a.x, b.z - a.z);
}

inline float Distance(const Player& player, Position place) {
  return std::hypot(place.x - player.x, place.z - player.z);
}

inline absl::Status Dead() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You can't, while you're dead."));
}

// Ends a jump, a fall, a flight or a rest on a seat at `at`.
inline void SetDown(Player& player, Position at) {
  MoveTo(player, at);
  player.sitting = {};
  player.air = {.tired = player.air.tired,
                .presses = player.air.presses,
                .dash = player.air.dash};
}

// Refuses what needs both feet on the ground.
inline absl::Status Stands(const WorldGround& ground, const Player& player) {
  if (ground.At(At(player)).Swims(At(player))) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're swimming."));
  }
  if (player.air.wings) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're flying."));
  }
  if (player.sitting.seat != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You have to get up first."));
  }
  return absl::OkStatus();
}

inline void RunDown(std::chrono::nanoseconds& left,
                    std::chrono::nanoseconds time) {
  left = std::max(left - time, std::chrono::nanoseconds::zero());
}

inline void RunDown(std::map<uint32_t, std::chrono::nanoseconds>& cooldowns,
                    std::chrono::nanoseconds time) {
  for (auto it = cooldowns.begin(); it != cooldowns.end();) {
    it->second -= time;
    it = it->second <= std::chrono::nanoseconds::zero() ? cooldowns.erase(it)
                                                        : std::next(it);
  }
}

// "A", "A and B" or "A, B and C", built from the end.
inline Part List(std::vector<Part> things) {
  Part list = std::move(things.back());
  things.pop_back();
  if (!things.empty()) {
    // Translators: The last two of a list, such as what a monster dropped.
    list = Of(Msg("$0 and $1", std::move(things.back()), std::move(list)));
    things.pop_back();
  }
  while (!things.empty()) {
    // Translators: One of a list, and the rest of it after a comma.
    list = Of(Msg("$0, $1", std::move(things.back()), std::move(list)));
    things.pop_back();
  }
  return list;
}

template <typename Number>
Number Times(Number number, float factor) {
  return static_cast<Number>(std::lround(static_cast<double>(number) * factor));
}

inline Part Gold(uint64_t gold) {
  return Of(MsgN("$0 aureus", "$0 aurei", gold, gold));
}

inline absl::Status NoPurse() {
  return Refusal(absl::StatusCode::kResourceExhausted,
                 Msg("That's more aurei than can be carried."));
}

// Returns true on a level-up, which restores full health.
inline bool Gain(Player& player, uint32_t experience) {
  const int level = LevelFor(player.experience).number;
  player.experience += experience;
  if (LevelFor(player.experience).number > level) {
    if (player.motion != Motion::kDead) {
      player.health = MaxHealthOf(player);
    }
    return true;
  }
  return false;
}

// "30 seconds", "a minute" or "2 minutes".
inline Sentence InWords(std::chrono::nanoseconds time) {
  const auto seconds = static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::seconds>(time).count());
  // Translators: How long until a boss rises again.
  if (seconds % 60 != 0) {
    return MsgN("$0 second", "$0 seconds", seconds, seconds);
  }
  // Translators: How long until a boss rises again.
  return MsgN("a minute", "$0 minutes", seconds / 60, seconds / 60);
}

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WORLD_HELPERS_H_
