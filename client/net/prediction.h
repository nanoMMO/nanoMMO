#ifndef NANOMMO_CLIENT_NET_PREDICTION_H_
#define NANOMMO_CLIENT_NET_PREDICTION_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

/// Client-side prediction with server reconciliation of the player's movement.
///
/// ```
///  keys --Input{sequence=43}--------------------------> server
///    |                                                    | one input a tick
///    +--Walk()--> pending_ [41][42][43]                   |
///    |               |                                    |
///    |               v                                    |
///    |            Correct() <--World{acked=41, x_cm, z_cm}+
///    |               | 1. drop pending inputs <= acked
///    |               | 2. at_ = server position
///    |               | 3. replay [42][43] with WalkAlong()
///    |               v
///    +--Lead()--> drawn = at_ + error_ + lead_
/// ```
///
/// error_ is the old minus the new prediction, which Settle() blends out over
/// two ticks.
class Prediction {
 public:
  /// Applies one tick of input and queues it for replay. `rise` is a swimmer's
  /// vertical input, from -1 to 1.
  void Walk(const Terrain& terrain, uint32_t sequence, float direction_x,
            float direction_z, bool run, float seconds, float rise = 0.0f);

  /// Reconciles with a snapshot. Errors under 2 m blend out, larger ones snap.
  void Correct(const Terrain& terrain, Position at, uint32_t acked,
               float seconds);

  void Settle(float seconds);

  /// Sets lead_, the walk since the last tick with the keys held now. Swimmers
  /// drift without keys.
  void Lead(const Terrain& terrain, float direction_x, float direction_z,
            bool run, float seconds, float rise = 0.0f);

  /// Prediction, and the drawn position in meters.
  Coordinate x() const { return at_.x; }
  Coordinate z() const { return at_.z; }
  int storey() const { return at_.storey; }
  Coordinate height() const { return at_.height; }
  float shown_x() const { return at_.x.metres() + error_x_ + lead_x_; }
  float shown_z() const { return at_.z.metres() + error_z_ + lead_z_; }
  float shown_height() const {
    return at_.height.metres() + error_height_ + lead_height_;
  }
  bool placed() const { return placed_; }

  /// Inputs sent and not yet acked.
  std::size_t pending() const { return pending_.size(); }

  /// Colliders on top of the terrain, such as the walls of a lobby.
  void set_built(Built built) { built_ = std::move(built); }
  void set_pace(const Pace& pace) { pace_ = pace; }

 private:
  struct Keys {
    uint32_t sequence = 0;
    float x = 0.0f;
    float z = 0.0f;
    bool run = false;
    float rise = 0.0f;
  };
  std::deque<Keys> pending_;
  Position at_;
  float error_x_ = 0.0f;
  float error_z_ = 0.0f;
  float error_height_ = 0.0f;
  // Speed at which the error closes, in m/s.
  float closing_ = 0.0f;
  float lead_x_ = 0.0f;
  float lead_z_ = 0.0f;
  float lead_height_ = 0.0f;
  bool placed_ = false;
  Built built_;
  Pace pace_;
};

/// The snapshot with the player's predicted position, motion and yaw.
protocol::World Predicted(const protocol::World& world,
                          const Prediction& prediction, float direction_x,
                          float direction_z, bool run);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTION_H_
