#ifndef NANOMMO_CLIENT_RENDER_SHADE_H_
#define NANOMMO_CLIENT_RENDER_SHADE_H_

#include <raylib.h>

namespace nanommo {

/// Multiplies red, green and blue by `shade`, up to white. Keeps the alpha.
Color Shade(Color color, float shade);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SHADE_H_
