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

/// Walks you by your inputs at once, and replays them over the server's worlds.
class Prediction {
 public:
  /// A tick of the keys sent with the sequence.
  void Walk(const Terrain& terrain, uint32_t sequence, float direction_x,
            float direction_z, bool run, float seconds);

  /// A small correction fades, and a large one is a jump.
  void Correct(const Terrain& terrain, Position at, uint32_t acked,
               float seconds);

  void Settle(float seconds);

  /// Draws you part of a tick ahead with the keys held now.
  void Lead(const Terrain& terrain, float direction_x, float direction_z,
            bool run, float seconds);

  /// In meters for the shown places, with the correction still to fade.
  Coordinate x() const { return at_.x; }
  Coordinate z() const { return at_.z; }
  int storey() const { return at_.storey; }
  float shown_x() const { return at_.x.metres() + error_x_ + lead_x_; }
  float shown_z() const { return at_.z.metres() + error_z_ + lead_z_; }
  bool placed() const { return placed_; }

  /// Inputs sent and not yet acked.
  std::size_t pending() const { return pending_.size(); }

  /// The walls your steps stop at, such as a lobby's in Campus Martius.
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
  Position at_;
  float error_x_ = 0.0f;
  float error_z_ = 0.0f;
  // In m/s.
  float closing_ = 0.0f;
  float lead_x_ = 0.0f;
  float lead_z_ = 0.0f;
  bool placed_ = false;
  Built built_;
  Pace pace_;
};

/// The server's world, with you where the prediction has you.
protocol::World Predicted(const protocol::World& world,
                          const Prediction& prediction, float direction_x,
                          float direction_z, bool run);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTION_H_
