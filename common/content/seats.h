#ifndef NANOMMO_COMMON_CONTENT_SEATS_H_
#define NANOMMO_COMMON_CONTENT_SEATS_H_

#include <cstdint>
#include <set>
#include <vector>

#include "common/content/skills.pb.h"
#include "common/content/world.pb.h"
#include "common/terrain/place.h"

namespace nanommo {

/// Meters from a seat within which a client offers it.
inline constexpr float kSeatReach = 1.5f;

/// A place to sit on a bench, a chair or a throne.
struct Seat {
  enum class Kind { kBench, kChair, kThrone };

  Kind kind = Kind::kBench;
  /// From 1, in the order of the land's content.
  uint32_t id = 0;
  skills::Emote::Seated seated = skills::Emote::BENCH;
  Place at;
  int storey = 0;
  /// Meters over the floor.
  float height = 0.0f;
  /// Of the one who sits, in radians as Player::yaw.
  float yaw = 0.0f;
  /// A bench without a back or a table, on which players sit toward the side
  /// that they came from.
  bool both = false;
};

/// The seats of a land, which the server and the clients both derive from the
/// content. They are where LandAt() has the land.
///
/// ```
///   town     Prop BENCH, Automaton.chair
///   castle   Fitting BENCH, one per kSeatRoom of the length
///            Fitting THRONE
/// ```
std::vector<Seat> SeatsOf(const world::Land& land);

/// The closest one within reach meters on the storey that isn't in `taken`, by
/// id, or nullptr.
const Seat* NearestSeat(const std::vector<Seat>& seats, Place from, int storey,
                        float reach, const std::set<uint32_t>& taken = {});

/// The seat that somebody at a place sits on, or 0.
uint32_t SeatAt(const std::vector<Seat>& seats, Place at, int storey);

/// The yaw of a player who comes from `from`, in the same coordinates.
float YawOn(const Seat& seat, Place from);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SEATS_H_
