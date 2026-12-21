#ifndef NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
#define NANOMMO_CLIENT_UI_DEATH_SCREEN_H_

#include <cstdint>

#include "client/ui/proclamation.h"
#include "client/ui/tips.h"

namespace nanommo {

/// What a dead player sees, a darkened world under "Carpe diem" proclaimed
/// and held while they're dead, with a countdown, then a click to come back,
/// and a tip on staying alive under it, another one each death.
/// The screen fades in from dark as they return in the middle of the land,
/// hiding the jump.
class DeathScreen {
 public:
  /// How dark the world gets while they're dead, from 0 to 1.
  static constexpr float kDim = 0.6f;
  /// In seconds: how long the world takes to darken, and to come back.
  static constexpr float kDarken = 1.0f;
  static constexpr float kReturn = 0.8f;

  /// Moves on by the frame's time, from whether the player's dead.
  void Update(float seconds, bool dead);

  /// How dark the world is, from 0 to 1.
  float dark() const { return dark_; }

  /// Darkens the world, and while the player's dead, draws the window, with
  /// how long they have to wait, in milliseconds. Returns true once they ask
  /// to come back.
  bool Build(bool dead, uint32_t wait_ms) const;

 private:
  float dark_ = 0.0f;
  bool was_dead_ = false;
  // In seconds, the frames' time added up, which the words go by.
  double clock_ = 0.0;
  Proclamation words_;
  Tips tips_{DeathTips()};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
