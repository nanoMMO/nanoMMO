#ifndef NANOMMO_CLIENT_PLATFORM_CONTROLS_H_
#define NANOMMO_CLIENT_PLATFORM_CONTROLS_H_

#include <array>

#include "client/platform/double_tap.h"
#include "client/platform/key_table.h"

namespace nanommo {

inline constexpr float kSlowestCamera = 0.25f;
inline constexpr float kFastestCamera = 3.0f;

/// How the keys, the mouse and the fingers turn into the actions of Input.
struct ControlSettings {
  /// Times the usual speed, [kSlowestCamera, kFastestCamera].
  float camera_speed = 1.0f;
  /// Up on the mouse or the keys lowers the camera.
  bool tilt_turned = false;
  /// A press of the key starts the run and the next one ends it.
  bool run_stays = false;
  /// A press of the key that walks ahead keeps the player walking.
  bool walk_stays = false;

  /// See UseKeys().
  KeyTable keys;

  bool operator==(const ControlSettings&) const = default;
};

/// What the keys that walk and run do, for a player who can't hold them.
///
/// ```
///   run_stays    key    __--____--____--__
///                runs   __------__------__
///
///   walk_stays   ahead  __--____________--__
///                left   __________--________
///                walks  __--------__________      a second key ends it, and
///                                                 ahead starts it again
/// ```
class StayingKeys {
 public:
  /// Once per frame, with the keys that are down.
  void Update(const std::array<bool, DoubleTap::kKeys>& walk, bool run,
              const ControlSettings& settings);

  void Halt() { walks_ = false; }

  bool runs() const { return runs_; }
  /// Ahead, with the key up or down. False without walk_stays.
  bool walks() const { return walks_; }

 private:
  std::array<bool, DoubleTap::kKeys> walk_down_{};
  bool run_down_ = false;
  bool runs_ = false;
  bool walks_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_CONTROLS_H_
