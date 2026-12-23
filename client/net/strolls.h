#ifndef NANOMMO_CLIENT_NET_STROLLS_H_
#define NANOMMO_CLIENT_NET_STROLLS_H_

#include <cstdint>
#include <map>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Moves the NPCs between their entries, which the server sends once a second
/// and at each turn or stop.
///
/// ```
///   entry at A, to C in 3 s
///   A - - - - B - - - - - - - - > C
///             entry at B', to C in 2 s
///             drawn at B, with the gap to B' eased out
/// ```
class Strolls {
 public:
  /// Meters. A longer gap is a jump.
  static constexpr float kMostGap = 3.0f;

  /// Seconds that an NPC keeps walking on the spot, for the next leg to arrive.
  static constexpr double kGrace = 0.2;

  /// Sets drawn_x and drawn_z, and clears arrives_in of an NPC that is there.
  /// `now` is local time in seconds.
  void Show(protocol::World& world, double now);

 private:
  struct Leg {
    protocol::Npc entry;
    /// Local time at which the entry arrived.
    double since = 0.0;
    double drawn_at = 0.0;
    float x = 0.0f;
    float z = 0.0f;
    /// From the leg to where the NPC is drawn.
    float off_x = 0.0f;
    float off_z = 0.0f;
  };

  std::map<uint32_t, Leg> legs_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_STROLLS_H_
