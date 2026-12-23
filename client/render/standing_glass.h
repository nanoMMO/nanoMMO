#ifndef NANOMMO_CLIENT_RENDER_STANDING_GLASS_H_
#define NANOMMO_CLIENT_RENDER_STANDING_GLASS_H_

#include <optional>

#include <raylib.h>

#include "client/render/wires.h"

namespace nanommo {

/// Wireframe view that a terminal sets off, for this client alone.
///
/// ```
///   Touch() --> wave out --> held --> kHolds s --> wave back --> idle
/// ```
class StandingGlass {
 public:
  /// Seconds from the touch to the start of the wave back.
  static constexpr float kHolds = 10.0f;

  /// `at` is the terminal in world x and z. Ignored unless idle.
  void Touch(int terminal, Vector2 at);

  /// Sets the look of the wires. `own` is the look that the player chose, which
  /// stays when the time is up. Its waves start at `here`.
  void Update(float seconds, WireLook own, Vector2 here, Wires& wires);

  /// Until the wave is back.
  bool idle() const { return !terminal_; }

  /// The terminal in use, or 0.
  int terminal() const { return terminal_.value_or(0); }

  /// How far its pane is lit, from 0 to 1. Fades in and out over 0.8 s.
  float lit() const;

 private:
  std::optional<int> terminal_;
  Vector2 at_{0.0f, 0.0f};
  float since_ = 0.0f;
  /// Set once the wave is on its way back, or left to the player's own look.
  std::optional<float> over_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_STANDING_GLASS_H_
