#ifndef NANOMMO_CLIENT_NET_PREDICTION_H_
#define NANOMMO_CLIENT_NET_PREDICTION_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/ground.h"
#include "server/world/air.h"
#include "server/world/bodies.h"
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
/// two ticks. A dash starts from the drawn position of the frame before, with
/// the way of the first part of a tick as an error.
class Prediction {
 public:
  /// Applies one tick of input and queues it for replay.
  void Walk(const WorldGround& ground, uint32_t sequence, const Keys& keys,
            float seconds);

  /// Reconciles with a snapshot. Errors under 2 m blend out, larger ones snap.
  void Correct(const WorldGround& ground, Position at, uint32_t acked,
               float seconds, const Air& air = {});

  void Settle(float seconds);

  /// Sets lead_, the move since the last tick with the keys held now. Swimmers
  /// drift without keys.
  void Lead(const WorldGround& ground, const Keys& keys, float seconds);

  /// Prediction, and the drawn position in meters.
  Coordinate x() const { return at_.x; }
  Coordinate z() const { return at_.z; }
  int storey() const { return at_.storey; }
  int shown_storey() const { return at_.storey + lead_storey_; }
  Coordinate height() const { return at_.height; }
  float shown_x() const { return at_.x.metres() + error_x_ + lead_x_; }
  float shown_z() const { return at_.z.metres() + error_z_ + lead_z_; }
  /// Above Rest() at the shown place, which the slope of the ground moves under
  /// a jump.
  float shown_height() const {
    return at_.height.metres() + error_height_ + lead_height_;
  }
  /// In the air or on top of a solid, as drawn.
  bool aloft() const { return aloft_; }
  /// On wings.
  bool flies() const { return air_.wings; }
  /// Of a mount with wings, from 0 to 1.
  float tired() const { return air_.tired; }
  /// As drawn.
  const Dash& dash() const { return dash_; }
  /// The keys held now walk backwards, see Backs().
  bool backs() const { return backs_; }
  bool placed() const { return placed_; }

  /// Inputs sent and not yet acked.
  std::size_t pending() const { return pending_.size(); }

  /// Colliders on top of the terrain, such as the walls of a lobby.
  void set_built(Built built) { built_ = std::move(built); }
  void set_pace(const Pace& pace) { pace_ = pace; }
  /// The server moves the player onto a seat and off it, through solids that
  /// Walk() and Lead() would step out of. The drawn position follows it.
  void set_held(bool held) { held_ = held; }
  /// The other players, and the client's body.
  void set_others(std::vector<Body> others, const Body& own) {
    bodies_.Fill(std::move(others));
    own_ = own;
  }
  const Pace& pace() const { return pace_; }

 private:
  struct Sent {
    uint32_t sequence = 0;
    Keys keys;
  };
  void Step(const WorldGround& ground, Position& at, Air& air, const Keys& keys,
            float seconds) const;
  void LookAhead(const WorldGround& ground, const Keys& keys, float seconds);
  // Takes the difference to the drawn position of the last frame as the error.
  void HoldDrawn();

  std::deque<Sent> pending_;
  Position at_;
  Air air_;
  float error_x_ = 0.0f;
  float error_z_ = 0.0f;
  float error_height_ = 0.0f;
  // Speed at which the error closes, in m/s.
  float closing_ = 0.0f;
  float lead_x_ = 0.0f;
  float lead_z_ = 0.0f;
  float lead_height_ = 0.0f;
  int lead_storey_ = 0;
  bool placed_ = false;
  bool aloft_ = false;
  bool backs_ = false;
  bool held_ = false;
  // Keys::jumps of the last Lead().
  uint32_t led_ = 0;
  Dash dash_;
  // Drawn position after the last Lead().
  float drawn_x_ = 0.0f;
  float drawn_z_ = 0.0f;
  Built built_;
  Pace pace_;
  Bodies bodies_;
  Body own_;
};

/// The client's player's position and state in the air. Exact to the millimeter
/// in the air, where the snapshot has them.
std::pair<Position, Air> OwnIn(const protocol::World& world,
                               const protocol::Player& you);

/// The snapshot with the player's predicted position, motion and yaw.
protocol::World Predicted(const protocol::World& world,
                          const Prediction& prediction, float direction_x,
                          float direction_z, bool run);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTION_H_
