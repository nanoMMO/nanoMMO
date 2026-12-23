#ifndef NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
#define NANOMMO_CLIENT_UI_DEATH_SCREEN_H_

#include <cstdint>

#include "client/ui/proclamation.h"
#include "client/ui/tips.h"

namespace nanommo {

/// Overlay for a dead player: dimmed world, title, tip and respawn button.
class DeathScreen {
 public:
  static constexpr float kDim = 0.6f;
  /// Seconds.
  static constexpr float kDarken = 1.0f;
  static constexpr float kReturn = 0.8f;

  void Update(float seconds, bool dead);

  /// Opacity of the overlay, [0, 1].
  float dark() const { return dark_; }

  /// Returns true when the respawn button is clicked.
  bool Build(bool dead, uint32_t wait_ms) const;

 private:
  float dark_ = 0.0f;
  bool was_dead_ = false;
  double clock_ = 0.0;
  Proclamation words_;
  Tips tips_{DeathTips()};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
