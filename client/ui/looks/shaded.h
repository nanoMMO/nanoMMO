#ifndef NANOMMO_CLIENT_UI_LOOKS_SHADED_H_
#define NANOMMO_CLIENT_UI_LOOKS_SHADED_H_

#include <imgui.h>

#include "client/render/program.h"

namespace nanommo::looks {

/// Shaders of the interface.
struct InterfaceShaders {
  Program smoke{nullptr, "smoke.frag"};
  Program slab{nullptr, "slab.frag"};
  Program chalked{nullptr, "chalked.frag"};
};

/// Kept until the process ends. The first call hands them to the compiler,
/// without waiting for it, and needs a window.
const InterfaceShaders& Shaders();

/// Shapes of a draw list that go through one of them, between two callbacks.
///
/// ```
///   AddCallback(begin, &data, sizeof(data))   begin calls BeginShaded()
///   shapes                                    drawn in the batch of raylib
///   AddCallback(EndShaded)
/// ```
///
/// The shader has the uniforms
///   noise   tiling noise, four octaves of 8 to 64 cells in red, 32 in green
///   screen  height of the frame in pixels, and the pixels of a point
///   box     top left and size in points
///
/// min and max are the box in units of the display.
void BeginShaded(const Program& program, ImVec2 min, ImVec2 max);
void EndShaded(const ImDrawList* list, const ImDrawCmd* command);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_SHADED_H_
