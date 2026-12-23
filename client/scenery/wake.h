#ifndef NANOMMO_CLIENT_SCENERY_WAKE_H_
#define NANOMMO_CLIENT_SCENERY_WAKE_H_

#include <cstdint>
#include <map>
#include <vector>

namespace nanommo {

struct Ripple {
  float x = 0.0f;
  float z = 0.0f;
  /// In seconds on the sea's clock.
  float born = 0.0f;
  /// From 0 to 1.
  float strength = 0.0f;
  /// 0 for a ring. From 1 to Wake::kCourses for a swimmer's, which shows as the
  /// two arcs off that course.
  int course = 0;
};

/// The rings that waders leave, and the V of arcs behind a swimmer, worked out
/// by the client alone.
///
/// ```
///   )                 A ring of kSpeed c behind a swimmer of speed v touches
///     )  )            the V at an angle of acos(c / v) off the course.
///        )  ) -> v
///     )  )
///   )
/// ```
class Wake {
 public:
  /// sea.frag has it too.
  static constexpr int kMost = 96;
  /// In seconds, for a ring at its strongest. A weaker one lasts its share.
  static constexpr float kLife = 7.0f;
  /// In meters a second, how fast a ring widens.
  static constexpr float kSpeed = 0.7f;
  /// Steps of a swimmer's course in a full turn. sea.frag has it too.
  static constexpr int kCourses = 64;

  /// deep is in meters, and now is on the sea's clock.
  void Stir(uint64_t who, float x, float z, float deep, float now,
            bool swims = false);
  void Splash(float x, float z, float strength, float now);
  /// Keeps the newest near the eye.
  void Settle(float now, float eye_x, float eye_z);

  const std::vector<Ripple>& ripples() const { return ripples_; }

 private:
  struct Wader {
    float x = 0.0f;
    float z = 0.0f;
    float last = 0.0f;
    float seen = 0.0f;
  };

  std::map<uint64_t, Wader> waders_;
  std::vector<Ripple> ripples_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WAKE_H_
