#ifndef NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_
#define NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_

#include <cstdint>
#include <string_view>

#include <imgui.h>

namespace nanommo::looks {

/// What the picture over a quest is of.
struct Scene {
  enum class Land : uint8_t { kHills, kVolcano, kVault, kColonnade };

  /// The quest's, which places what's in it.
  uint32_t seed = 0;
  Land land = Land::kHills;
  /// An icon of icons.cc, of what's hunted, and how many of them.
  std::string_view quarry = "skull";
  uint32_t count = 1;
};

/// Printed on a sheet of paper, whose edge stands out past the box.
void DrawScene(ImDrawList* draw, ImVec2 min, ImVec2 max, const Scene& scene);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_
