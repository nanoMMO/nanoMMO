#ifndef NANOMMO_SERVER_WORLD_SEATING_H_
#define NANOMMO_SERVER_WORLD_SEATING_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <vector>

#include "absl/status/status.h"

#include "common/content/seats.h"
#include "server/world/scene.h"

namespace nanommo {

/// Benches, chairs and thrones that players sit on. Most seats are inside of a
/// solid or next to one, where a body can't be. Hold() keeps a player there
/// without Move(), and brings them back to where they stood.
///
/// ```
///   Sit(seat) --> from ===> at    walks, jumps, attacks or is hit
///                          |  \                  |
///                          rests <-- Hold()      +--> at ===> from, then
///                          Move()
/// ```
class Seating {
 public:
  /// Meters. More than a client offers, since it's ahead of the server.
  static constexpr float kReach = kSeatReach + 0.5f;

  explicit Seating(Scene& scene) : scene_(scene) {}

  /// By the id of a Seat of the player's land.
  absl::Status Sit(uint32_t id, uint32_t seat);

  /// Moves a player on the way to a seat or from it. False for the others.
  bool Hold(uint32_t id, Player& player, std::chrono::nanoseconds time);

  /// Of a land by the index into Lands(), by id.
  const std::vector<Seat>& SeatsIn(int land);

 private:
  bool Taken(int land, uint32_t seat) const;

  Scene& scene_;
  std::map<int, std::vector<Seat>> seats_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_SEATING_H_
