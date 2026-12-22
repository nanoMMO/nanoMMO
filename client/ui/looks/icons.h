#ifndef NANOMMO_CLIENT_UI_LOOKS_ICONS_H_
#define NANOMMO_CLIENT_UI_LOOKS_ICONS_H_

#include <cstdint>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "client/ui/looks/hand.h"

namespace nanommo::looks {

/// One move of the hand, on a square of 100 by 100.
struct Mark {
  enum class Kind {
    /// A body, and one in the icon's other color.
    kBody,
    kOther,
    /// Bodies with a gap cut round them, for what lies over another body.
    kOver,
    kOtherOver,
    /// Lines of the body's color.
    kLine,
    kFlick,
    /// Cut away from the bodies. A score's thin at both ends.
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

/// By its name in icons.cc, such as "thrust". Empty for one that isn't there.
const Icon& IconNamed(std::string_view name);
std::vector<std::string_view> IconNames();

struct IconInks {
  ImU32 body = IM_COL32_WHITE;
  ImU32 other = IM_COL32_WHITE;
  ImU32 cut = IM_COL32_BLACK;
  /// How far apart the cuts that shade its bodies are, of 100, or 0 for none.
  float hatched = 0.0f;
};

/// Turned about its middle, in radians.
void DrawIcon(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
              const IconInks& inks, float turn = 0.0f);

/// The icon's bodies alone in one color, grown by some pixels.
void DrawSilhouette(ImDrawList* draw, const Icon& icon, ImVec2 centre,
                    float size, ImU32 color, float grown, float turn = 0.0f);

/// A mark's path on the screen.
Path Placed(const Path& path, ImVec2 centre, float size, float turn = 0.0f);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_ICONS_H_
