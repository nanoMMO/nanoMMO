#ifndef NANOMMO_CLIENT_UI_COMPASS_H_
#define NANOMMO_CLIENT_UI_COMPASS_H_

#include <cstdint>
#include <optional>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "client/scenery/standards.h"

namespace nanommo {

/// Radians clockwise from north, which is -z.
float Heading(const Camera3D& camera);

/// Radians, in the convention of Heading().
float Bearing(Vector3 from, Vector3 to);

/// Position on the strip from -1 to 1, nullopt outside span.
std::optional<float> CompassAt(float heading, float bearing, float span);

struct CompassMark {
  enum class Kind {
    kTarget,
    kQuest,
    kTurnIn,
    kGate,
    kDestination,
    kStandard,
    kPin
  };
  Kind kind = Kind::kTarget;
  float bearing = 0.0f;
  /// Meters.
  float distance = 0.0f;
  ImU32 color = IM_COL32_WHITE;
};

std::vector<CompassMark> CompassMarks(
    const std::vector<Figure>& figures, int land, uint32_t target,
    std::optional<Vector3> destination,
    const std::vector<Banner>& standards = {},
    std::optional<Vector3> pin = std::nullopt);

/// Marks for the target and quests outside the span stick to the ends.
void DrawCompass(float heading, const std::vector<CompassMark>& marks,
                 const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_COMPASS_H_
