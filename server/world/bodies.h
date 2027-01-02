#ifndef NANOMMO_SERVER_WORLD_BODIES_H_
#define NANOMMO_SERVER_WORLD_BODIES_H_

#include <cstdint>
#include <span>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/place.h"
#include "server/world/air.h"
#include "server/world/walking.h"

namespace nanommo {

/// Meters between the middles of two players, and of two riders.
inline constexpr float kRoomOnFoot = 0.9f;
inline constexpr float kRoomOfRider = 1.6f;

inline float RoomOf(const Pace& pace) {
  return pace.back > 0.0f ? kRoomOnFoot : kRoomOfRider;
}

/// A unit on foot, to those around it.
struct Body {
  uint32_t id = 0;
  Position at;
  /// Meters. Two bodies keep the mean of theirs between them.
  float room = kRoomOnFoot;
  /// Seconds since it last moved without a push.
  float stood = 0.0f;
  /// It gives way to newcomers too, see Bodies::Aside().
  bool fights = false;
};

/// Soft collision. It holds nobody up, and gives way where there are many.
///
/// ```
///   walks    Past()    turns up to kMostTurn, at the same speed
///                         o            two who meet both keep to the right
///                    ----´ `---->
///   stands   Aside()   moves off those who have stood there for longer
///                    o o  -->  o   o
/// ```
///
/// Someone who fights moves for newcomers as well, by a smaller share, or a
/// circle round one target would press the first fighters together.
///
/// The room shrinks with the overlap that a body already has with others, from
/// 0.9 m for two players to 0.77 m in a crowd.
class Bodies {
 public:
  void Fill(std::vector<Body> bodies);

  /// The direction, turned to pass those ahead of the body.
  Place Past(const Body& body, Place direction) const;

  /// Meters to where the body has room. The shares of two add up to the way
  /// between them.
  Place Aside(const Body& body) const;

  bool empty() const { return bodies_.empty(); }

 private:
  struct Beside {
    const Body* body = nullptr;
    /// From the middle of the asking body.
    float x = 0.0f;
    float z = 0.0f;
    float apart = 0.0f;
    float room = 0.0f;
  };
  struct Others {
    /// With the rooms shrunk.
    std::vector<Beside> beside;
    /// Sum of the shares by which they are inside the rooms.
    float overlap = 0.0f;
  };
  Others Around(const Body& body) const;

  /// By cell, by x and then z.
  std::vector<Body> bodies_;
  /// Meters. A turn starts within a cell of the other.
  float cell_ = kRoomOnFoot;
};

/// The body of a large monster. Players walk through it, and don't stay in it.
struct LargeBody {
  Position at;
  /// Meters from the middle to the side.
  float girth = 0.0f;
};

/// Meters from a body to the sides of the monsters that it stands in.
Place OutOf(std::span<const LargeBody> large, const Body& body);

/// Turns the keys of a body on foot past the others. Shared with the client's
/// prediction.
void PassOthers(const Bodies& others, const Body& body, const Air& air,
                Keys& keys);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BODIES_H_
