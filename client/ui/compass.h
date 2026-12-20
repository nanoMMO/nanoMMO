#ifndef NANOMMO_CLIENT_UI_COMPASS_H_
#define NANOMMO_CLIENT_UI_COMPASS_H_

#include <imgui.h>
#include <raylib.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "client/scenery/standards.h"

namespace nanommo {

/// Which way the camera looks, as a compass has it: in radians, clockwise from
/// north, which is up the map, along minus z, so that east, along plus x, is a
/// quarter turn.
float Heading(const Camera3D& camera);

/// Which way a place is from another, the same way.
float Bearing(Vector3 from, Vector3 to);

/// Where a bearing is across the compass, while the camera looks along the
/// heading: from -1 at the compass's left end to 1 at its right, with the
/// heading in the middle, or none when it's further round than half the span.
std::optional<float> CompassAt(float heading, float bearing, float span);

/// Something the compass shows the way to.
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
  /// In metres.
  float distance = 0.0f;
  ImU32 color = IM_COL32_WHITE;
};

/// What the compass points to from you, such as the monster you picked, NPCs
/// with a quest for you, gates in the sky of the land they lead to, standards
/// in their holder's colour, where you're walking to and a pin from a mark in
/// the chat.
std::vector<CompassMark> CompassMarks(
    const std::vector<Figure>& figures, int land, uint32_t target,
    std::optional<Vector3> destination,
    const std::vector<Banner>& standards = {},
    std::optional<Vector3> pin = std::nullopt);

/// The compass along the top of the screen, showing the half of the world ahead
/// of the camera. The picked monster and quests stay pinned to its ends while
/// behind you, to show which way to turn.
void DrawCompass(float heading, const std::vector<CompassMark>& marks,
                 const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_COMPASS_H_
