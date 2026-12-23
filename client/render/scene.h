#ifndef NANOMMO_CLIENT_RENDER_SCENE_H_
#define NANOMMO_CLIENT_RENDER_SCENE_H_

#include <cstdint>

#include <raylib.h>

#include "client/figures/animator.h"

namespace nanommo {

inline constexpr int kShirtColors = 6;

/// Wraps around the number of colors.
Color ShirtColor(uint32_t shirt);

/// For characters created before shirt colors existed.
Color PlayerColor(uint32_t id);

/// The shirt of a player, else Figure::color.
Color ColorOf(const Figure& figure);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SCENE_H_
