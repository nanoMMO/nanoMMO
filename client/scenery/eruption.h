#ifndef NANOMMO_CLIENT_SCENERY_ERUPTION_H_
#define NANOMMO_CLIENT_SCENERY_ERUPTION_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/basalt.h"

namespace nanommo {

/// What a volcano throws out, in meters and seconds: a fountain of lava, bombs
/// that land in the sea round it, and lightning in its ash.
class Eruption {
 public:
  static constexpr float kGravity = 9.0f;
  /// How long a splash and a bolt last.
  static constexpr float kSplash = 1.6f;
  static constexpr float kBolt = 0.42f;

  /// Something thrown, which falls back in an arc.
  struct Thrown {
    Vector3 from{0.0f, 0.0f, 0.0f};
    Vector3 speed{0.0f, 0.0f, 0.0f};
    float since = 0.0f;
    /// Until it lands or goes out.
    float flight = 1.0f;
    float size = 1.0f;

    Vector3 At(float t) const;
  };

  struct Splash {
    Vector3 at{0.0f, 0.0f, 0.0f};
    float since = 0.0f;
    float size = 1.0f;
    uint32_t seed = 0;
  };

  struct Bolt {
    /// The way down and its forks, each from the top.
    std::vector<std::vector<Vector3>> paths;
    Vector3 middle{0.0f, 0.0f, 0.0f};
    float since = 0.0f;
  };

  Eruption(const Volcano& volcano, int sparks, uint32_t seed);

  /// Throws more of it, from 0 to 1, which dies down over a few seconds.
  void Surge(float strength);

  /// Bombs land in one of the places, or none are thrown without one.
  void Update(float seconds, std::span<const Vector3> places);

  /// From 0, as it always is, to 1 in the middle of a surge.
  float strength() const { return strength_; }
  /// How bright the lightning is, from 0 to 1.
  float flash() const;

  const std::vector<Thrown>& sparks() const { return sparks_; }
  const std::vector<Thrown>& bombs() const { return bombs_; }
  const std::vector<Splash>& splashes() const { return splashes_; }
  const std::vector<Bolt>& bolts() const { return bolts_; }

  /// Those that struck since the last call, to hear them by.
  std::vector<Vector3> TakeStruck();

 private:
  float Next();
  float Between(float low, float high) { return low + (high - low) * Next(); }
  void Throw(Thrown& spark);
  void Launch(std::span<const Vector3> places);
  void Strike();

  Vector3 mouth_;
  float wide_;
  uint32_t seed_;
  int rolls_ = 0;
  float strength_ = 0.0f;
  float held_ = 0.0f;
  float next_bomb_ = 1.5f;
  float next_bolt_ = 2.5f;
  std::vector<Thrown> sparks_;
  std::vector<Thrown> bombs_;
  std::vector<Splash> splashes_;
  std::vector<Bolt> bolts_;
  std::vector<Vector3> struck_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ERUPTION_H_
