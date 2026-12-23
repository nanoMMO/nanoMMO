#ifndef NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_
#define NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_

#include <cstdint>
#include <string_view>

#include <imgui.h>

namespace nanommo::looks {

/// Illustration of a quest.
struct Scene {
  enum class Land : uint8_t { kHills, kVolcano, kVault, kColonnade };

  /// Quest id, seeds the composition.
  uint32_t seed = 0;
  Land land = Land::kHills;
  /// Name in icons.cc and number of the monsters to kill.
  std::string_view quarry = "skull";
  uint32_t count = 1;
};

/// Drawn on paper that extends beyond the box.
void DrawScene(ImDrawList* draw, ImVec2 min, ImVec2 max, const Scene& scene);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_HEADPIECE_H_
