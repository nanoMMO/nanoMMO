#ifndef NANOMMO_CLIENT_UI_COMPASS_H_
#define NANOMMO_CLIENT_UI_COMPASS_H_

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "client/scenery/standards.h"
#include "client/ui/looks/chart.h"
#include "common/terrain/place.h"

namespace nanommo {

/// Radians clockwise from north, which is -z.
float Heading(const Camera3D& camera);

float Bearing(Vector3 from, Vector3 to);

/// Position on the strip from -1 to 1, nullopt outside span.
std::optional<float> CompassAt(float heading, float bearing, float span);

struct CompassMark {
  enum class Kind {
    kTarget,
    kQuest,
    kTurnIn,
    kMeet,
    kPlace,
    kHaunt,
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

/// What the compass can point at, apart from the figures.
struct CompassGoals {
  /// Index into Lands(), for the gates there.
  int land = 0;
  uint32_t target = 0;
  std::optional<Vector3> destination = std::nullopt;
  std::optional<Vector3> pin = std::nullopt;
  std::span<const Banner> standards = {};
  std::span<const Place> to_visit = {};
  /// The closest one gets a mark until the player is in it.
  std::span<const looks::Haunt> haunts = {};
};

std::vector<CompassMark> CompassMarks(const std::vector<Figure>& figures,
                                      const CompassGoals& goals);

/// Marks for the target and quests outside the span stick to the ends.
void DrawCompass(float heading, const std::vector<CompassMark>& marks,
                 const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_COMPASS_H_
