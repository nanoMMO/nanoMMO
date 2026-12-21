#ifndef NANOMMO_CLIENT_RENDER_SCENE_H_
#define NANOMMO_CLIENT_RENDER_SCENE_H_

#include <cstdint>

#include <raylib.h>

namespace nanommo {

inline constexpr int kShirtColors = 6;

/// Wrapped round to the colors there are.
Color ShirtColor(uint32_t shirt);

/// For a character from before there was a color to choose.
Color PlayerColor(uint32_t id);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SCENE_H_
