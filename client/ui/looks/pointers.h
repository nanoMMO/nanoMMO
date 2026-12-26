#ifndef NANOMMO_CLIENT_UI_LOOKS_POINTERS_H_
#define NANOMMO_CLIENT_UI_LOOKS_POINTERS_H_

#include <cstdint>
#include <vector>

namespace nanommo::looks {

/// Shapes of the mouse pointer.
enum class Pointer {
  kArrow,
  kHand,
  kSword,
  kTalk,
  kBeam,
  kStretchEW,
  kStretchNS,
  kStretchNESW,
  kStretchNWSE,
  kMove,
  kForbidden,
};
inline constexpr int kPointers = 11;

/// Size of a pointer in points.
inline constexpr int kPointerSize = 32;

struct PointerPicture {
  /// Pixels along an edge.
  int side = 0;
  /// Pixel that clicks.
  int hot_x = 0;
  int hot_y = 0;
  /// Four bytes per pixel, rows from the top, straight alpha.
  std::vector<uint8_t> rgba;
};

/// Rasterizes on the CPU, in a few milliseconds at 64 pixels.
PointerPicture DrawPointer(Pointer pointer, int side);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_POINTERS_H_
