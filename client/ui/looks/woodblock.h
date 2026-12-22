#ifndef NANOMMO_CLIENT_UI_LOOKS_WOODBLOCK_H_
#define NANOMMO_CLIENT_UI_LOOKS_WOODBLOCK_H_

#include <imgui.h>
#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// A square of the land in shapes, in the land's meters, printed on a texture
/// as the list fills up. North is the texture's first row.
class Woodblock {
 public:
  /// Starts to print, with clear paper unless the paper is `solid`.
  Woodblock(Place middle, float half, float pixels_a_meter, bool solid);

  Woodblock(const Woodblock&) = delete;
  Woodblock& operator=(const Woodblock&) = delete;

  ImVec2 At(float x, float z) const {
    return {(x - middle_.x + half_) * scale_, (z - middle_.z + half_) * scale_};
  }
  float Wide(float meters) const { return meters * scale_; }

  ImDrawList* list();

  /// Prints the rest. The sheet is the caller's to unload.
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
