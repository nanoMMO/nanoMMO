#ifndef NANOMMO_CLIENT_UI_LOOKS_ICONS_H_
#define NANOMMO_CLIENT_UI_LOOKS_ICONS_H_

#include <cstdint>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "client/ui/looks/hand.h"

namespace nanommo::looks {

/// One stroke or shape, in a box of 100 x 100.
struct Mark {
  enum class Kind {
    /// Filled, in the first or the second color.
    kBody,
    kOther,
    /// Filled, with a gap around it, for shapes on top of others.
    kOver,
    kOtherOver,
    /// Line in the first color. kFlick is tapered.
    kLine,
    kFlick,
    /// Cut out of the shapes below. kScore narrows at both ends, kNick at one,
    /// and kRing is a closed outline.
    kHole,
    kScore,
    kNick,
    kRing,
  };
  Kind kind = Kind::kBody;
  float width = 0.0f;
  Path path;
};

struct Icon {
  std::vector<Mark> marks;
};

/// Looks up a name of icons.cc, such as "thrust". Empty icon if unknown.
const Icon& IconNamed(std::string_view name);
std::vector<std::string_view> IconNames();

struct IconInks {
  ImU32 body = IM_COL32_WHITE;
  ImU32 other = IM_COL32_WHITE;
  ImU32 cut = IM_COL32_BLACK;
  /// Distance between shading strokes in icon units, 0 for no shading.
  float hatched = 0.0f;
};

/// turn in radians, around the center.
void DrawIcon(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
              const IconInks& inks, float turn = 0.0f);

/// The filled shapes and lines in one color, extended by grown pixels.
void DrawSilhouette(ImDrawList* draw, const Icon& icon, ImVec2 centre,
                    float size, ImU32 color, float grown, float turn = 0.0f);

/// Icon coordinates to screen coordinates.
Path Placed(const Path& path, ImVec2 centre, float size, float turn = 0.0f);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_ICONS_H_
