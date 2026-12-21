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

/// Where you are before the server says so. Tick inputs walk you at once, as
/// the server will, and a server world puts you where it has you after its last
/// applied input and replays the rest. You're drawn between ticks too, since
/// the camera follows you and the world would otherwise jump with each tick.
class Prediction {
 public:
  /// A tick of the keys sent with the sequence: a direction, which is zero
  /// for standing still, and whether you run.
  void Walk(const Terrain& terrain, uint32_t sequence, float direction_x,
            float direction_z, bool run, float seconds);

  /// Where the server has you, after the input it acked, and how long each of
  /// its ticks is. A small difference from where we had you goes away over a
  /// moment, and a large one, such as going through a gate, at once.
  void Correct(const Terrain& terrain, Position at, uint32_t acked,
               float seconds);

  /// Closes what the last corrections moved, at an even pace, over the
  /// frame's time.
  void Settle(float seconds);

  /// Draws you the part of a tick ahead that has gone by since the last, with
  /// the keys held now, which the next tick then walks in full.
  void Lead(const Terrain& terrain, float direction_x, float direction_z,
            bool run, float seconds);

  /// Where we have you, and where to draw you, in metres, with what's left of
  /// a correction still to fade.
  Coordinate x() const { return x_; }
  Coordinate z() const { return z_; }
  float shown_x() const { return x_.metres() + error_x_ + lead_x_; }
  float shown_z() const { return z_.metres() + error_z_ + lead_z_; }
  bool placed() const { return placed_; }

  /// Inputs sent and not yet acked.
  std::size_t pending() const { return pending_.size(); }

  /// The walls and columns your predicted steps stop at, as the server's
  /// do, such as your faction's lobby in Campus Martius.
  void set_built(Built built) { built_ = std::move(built); }
  void set_pace(const Pace& pace) { pace_ = pace; }

 private:
  struct Keys {
    uint32_t sequence = 0;
    float x = 0.0f;
    float z = 0.0f;
    bool run = false;
  };
  std::deque<Keys> pending_;
  Coordinate x_;
  Coordinate z_;
  float error_x_ = 0.0f;
  float error_z_ = 0.0f;
  // How fast the difference closes, in metres a second.
  float closing_ = 0.0f;
  float lead_x_ = 0.0f;
  float lead_z_ = 0.0f;
  bool placed_ = false;
  Built built_;
  Pace pace_;
};

/// The server world with you where the prediction draws you, walking, running
/// or standing as your keys say and facing their way, unless the server has you
/// swinging or steers you.
protocol::World Predicted(const protocol::World& world,
                          const Prediction& prediction, float direction_x,
                          float direction_z, bool run);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTION_H_
