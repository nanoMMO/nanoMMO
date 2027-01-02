#ifndef NANOMMO_CLIENT_FIGURES_COVER_H_
#define NANOMMO_CLIENT_FIGURES_COVER_H_

#include <optional>
#include <span>

#include <raylib.h>

#include "client/figures/flits.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// Where the bodies that a skill strikes would hide the strokes from the
/// camera. In meters from the eye along the view.
///
/// ```
///   eye ---- front [ body ] ---- back ---->
///              ^ strokes up to `back` go here
/// ```
struct HiddenDepths {
  float front = 0.0f;
  float back = 0.0f;
};

struct Viewpoint {
  Vector3 eye;
  /// Normalized.
  Vector3 forward;
};

/// nullopt without bodies. The front stays behind the caster when the caster
/// is the nearest, or the strokes would paint over them.
std::optional<HiddenDepths> CoverOf(const Viewpoint& sight, Vector3 caster,
                                    std::span<const Stature> struck);

/// The depth to draw at, which grows with `depth`.
float Uncovered(float depth, const HiddenDepths& cover);

/// Whether an art stands in the air by the target. Those on the ground and
/// those that belong behind the target stay where they are.
bool StandsBefore(skills::Fx::Kind kind);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_COVER_H_
