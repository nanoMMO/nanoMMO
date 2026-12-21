#ifndef NANOMMO_TOOLS_BOT_CAMPUS_H_
#define NANOMMO_TOOLS_BOT_CAMPUS_H_

#include <cstdint>
#include <limits>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "tools/bot/quests.h"

namespace nanommo {

/// In seconds left, from which the heralds send nobody.
inline constexpr uint32_t kLastMarch = 60;

inline constexpr float kAnywhere = std::numeric_limits<float>::infinity();

/// In meters, how near a rival is before a defender fights them first.
inline constexpr float kDefend = 6.0f;

/// One bot in two fights a rival near it before a standard's boss.
inline bool Defends(uint32_t number) { return number % 2 == 1; }

/// The standards a faction holds before its bots storm the towers.
inline constexpr uint32_t kStorm = 2;

/// 0 for none, and until the world says, which it does once a second.
uint32_t FactionOf(const protocol::World& seen);

/// To the herald for Campus Martius, while it's open over kLastMarch longer.
std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land);

/// By id, or 0. `within` is in meters.
uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z, float within = kAnywhere);

uint32_t Held(uint32_t faction, const protocol::World& seen);

/// By id, or 0. Towers are monsters, known by the look of their kind.
uint32_t NearestTower(const Content& content, uint32_t faction,
                      const protocol::World& seen, float x, float z);

/// The id of the tower or the standard's boss it goes for, or 0.
uint32_t Objective(const Content& content, uint32_t faction,
                   const protocol::World& seen, uint32_t number, float x,
                   float z);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_CAMPUS_H_
