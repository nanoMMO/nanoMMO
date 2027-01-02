#ifndef NANOMMO_CLIENT_FIGURES_SUMMONS_H_
#define NANOMMO_CLIENT_FIGURES_SUMMONS_H_

#include <algorithm>
#include <cstdint>
#include <optional>

#include "client/figures/animator.h"

namespace nanommo {

/// Seconds that petals gather before the figure in them fades in.
inline constexpr float kGathering = 0.35f;

/// Meters from the camera's target up to which petals show who comes and goes.
inline constexpr float kPetalsShow = 40.0f;

/// A mount or a pet beside the player, by the clock of the renderer in seconds.
///
/// ```
///  clock   since       + kGathering        + kForming
///  petals   |-- gather --|
///  body                  |------ forms ------|
///
///  clock   left          + Animator::kCrumble
///  petals   |-- scatter ---|
///  body     |-- crumbles --|
/// ```
struct Summons {
  static constexpr float kForming = 0.9f;

  /// The item that calls it, or 0 for none.
  uint32_t item = 0;
  float since = 0.0f;
  std::optional<float> left;

  /// `there` for one that the player brings into view, which has formed.
  static Summons Of(uint32_t item, float clock, bool there) {
    return {.item = item,
            .since = there ? clock - 2.0f * (kGathering + kForming) : clock};
  }

  /// Seconds since the petals met. Negative while they gather.
  float Formed(float clock) const { return clock - since - kGathering; }

  /// Share of the body that is still missing, [0, 1].
  float Missing(float clock) const {
    return 1.0f - std::clamp(Formed(clock) / kForming, 0.0f, 1.0f);
  }

  bool Gone(float clock) const {
    return left && clock - *left > Animator::kCrumble;
  }
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SUMMONS_H_
