#include "client/render/tally.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || \
    (defined(__APPLE__) && TARGET_OS_IPHONE)
#define NANOMMO_COUNTS_DRAWS 0
#else
#define NANOMMO_COUNTS_DRAWS 1
#endif

#if NANOMMO_COUNTS_DRAWS
// glad's function pointers in raylib, set when the window is created.
extern "C" {
extern void (*glad_glDrawArrays)(unsigned int mode, int first, int count);
extern void (*glad_glDrawArraysInstanced)(unsigned int mode, int first,
                                          int count, int instances);
extern void (*glad_glDrawElements)(unsigned int mode, int count,
                                   unsigned int type, const void* indices);
extern void (*glad_glDrawElementsInstanced)(unsigned int mode, int count,
                                            unsigned int type,
                                            const void* indices, int instances);
}
#endif

namespace nanommo {

namespace {

// Global, since OpenGL's functions have no user pointer.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
Tally tally;

#if NANOMMO_COUNTS_DRAWS
struct DrawCalls {
  void (*arrays)(unsigned int, int, int) = nullptr;
  void (*arrays_instanced)(unsigned int, int, int, int) = nullptr;
  void (*elements)(unsigned int, int, unsigned int, const void*) = nullptr;
  void (*elements_instanced)(unsigned int, int, unsigned int, const void*,
                             int) = nullptr;
};

// The ones that raylib loaded.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
DrawCalls loaded;

constexpr unsigned int kTriangles = 0x0004;
constexpr unsigned int kTriangleStrip = 0x0005;

void Count(unsigned int mode, int corners, int instances) {
  ++tally.draws;
  if (mode == kTriangles) {
    tally.triangles += corners / 3 * instances;
  } else if (mode == kTriangleStrip && corners > 2) {
    tally.triangles += (corners - 2) * instances;
  }
}

void DrawArrays(unsigned int mode, int first, int count) {
  Count(mode, count, 1);
  loaded.arrays(mode, first, count);
}

void DrawArraysInstanced(unsigned int mode, int first, int count,
                         int instances) {
  Count(mode, count, instances);
  loaded.arrays_instanced(mode, first, count, instances);
}

void DrawElements(unsigned int mode, int count, unsigned int type,
                  const void* indices) {
  Count(mode, count, 1);
  loaded.elements(mode, count, type, indices);
}

void DrawElementsInstanced(unsigned int mode, int count, unsigned int type,
                           const void* indices, int instances) {
  Count(mode, count, instances);
  loaded.elements_instanced(mode, count, type, indices, instances);
}

// Hooks glad's pointers, which raylib reloads with each window.
void Listen() {
  if (glad_glDrawArrays == nullptr || glad_glDrawArrays == DrawArrays) {
    return;
  }
  loaded.arrays = glad_glDrawArrays;
  loaded.arrays_instanced = glad_glDrawArraysInstanced;
  loaded.elements = glad_glDrawElements;
  loaded.elements_instanced = glad_glDrawElementsInstanced;
  glad_glDrawArrays = DrawArrays;
  glad_glDrawArraysInstanced = DrawArraysInstanced;
  glad_glDrawElements = DrawElements;
  glad_glDrawElementsInstanced = DrawElementsInstanced;
}
#endif

}  // namespace

Tally DrawnSoFar() { return tally; }

void ResetTally() {
#if NANOMMO_COUNTS_DRAWS
  Listen();
#endif
  tally = {};
}

}  // namespace nanommo
