#ifndef NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
#define NANOMMO_CLIENT_UI_DEATH_SCREEN_H_

#include <cstdint>
#include <string>

#include "client/net/slow_time.h"
#include "client/ui/proclamation.h"
#include "client/ui/tips.h"

namespace nanommo {

class DeathScreen {
 public:
  static constexpr float kDim = 0.6f;
  /// Seconds.
  static constexpr float kDarken = SlowTime::kLasts;
  static constexpr float kReturn = 0.8f;

  /// `potion` is whether the bag has one that heals.
  void Update(float seconds, bool dead, bool potion = false);

  /// What the player died of, shown until they come back.
  void Tell(std::string cause);
  const std::string& cause() const { return cause_; }

  /// Opacity of the overlay, [0, 1].
  float dark() const { return dark_; }

  /// Opacity of the damage numbers, which make way for the title, [0, 1].
  float numbers() const { return numbers_; }

  /// True when the player asks to come back, with the button or as Action::kUse
  /// went `down` once the wait is over.
  bool Build(bool dead, uint32_t wait_ms, bool down) const;

 private:
  float dark_ = 0.0f;
  float numbers_ = 1.0f;
  bool was_dead_ = false;
  double clock_ = 0.0;
  std::string cause_;
  /// Opacity of the cause, [0, 1].
  float told_ = 0.0f;
  /// Opacity of the button and the tip, [0, 1].
  float offered_ = 0.0f;
  Proclamation words_;
  Tips tips_{DeathTips()};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DEATH_SCREEN_H_
