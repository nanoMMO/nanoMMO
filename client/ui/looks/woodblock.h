#ifndef NANOMMO_CLIENT_UI_LOOKS_WOODBLOCK_H_
#define NANOMMO_CLIENT_UI_LOOKS_WOODBLOCK_H_

#include <imgui.h>
#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// Renders ImGui shapes to a texture that covers a square of the land. North
/// is the first texture row.
class Woodblock {
 public:
  /// The background is paper if solid, else transparent.
  Woodblock(Place middle, float half, float pixels_a_meter, bool solid);

  Woodblock(const Woodblock&) = delete;
  Woodblock& operator=(const Woodblock&) = delete;

  ImVec2 At(float x, float z) const {
    return {(x - middle_.x + half_) * scale_, (z - middle_.z + half_) * scale_};
  }
  float Wide(float meters) const { return meters * scale_; }

  ImDrawList* list();

  /// Renders the remaining shapes. The caller unloads the texture.
  RenderTexture2D Finish();

 private:
  void Print();
  void Clean();

  Place middle_;
  float half_;
  float scale_;
  RenderTexture2D sheet_{};
  ImDrawList list_;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_WOODBLOCK_H_
