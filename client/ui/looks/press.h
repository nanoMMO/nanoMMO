#ifndef NANOMMO_CLIENT_UI_LOOKS_PRESS_H_
#define NANOMMO_CLIENT_UI_LOOKS_PRESS_H_

#include <imgui.h>
#include <raylib.h>

#include "client/ui/looks/carve.h"

namespace nanommo::looks {

/// How a picture is cut. The lengths are shares of its width.
struct PressCut {
  ImU32 ink = kInk;
  ImU32 body = kBone;
  float tint = 0.0f;
  float line = 0.012f;
  float gap = 0.05f;
  float around = 0.0f;
  /// Left clear round it, for the outline of one that fills its picture.
  float margin = 0.0f;
};

/// A picture drawn off the screen, as a woodcut, the same way up. One that
/// moves is cut in each frame, and the others are kept for a few seconds.
ImTextureID Printed(const Texture2D& picture, const PressCut& cut,
                    bool moves = false);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PRESS_H_
