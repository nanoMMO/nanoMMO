#ifndef NANOMMO_CLIENT_RENDER_FINISH_H_
#define NANOMMO_CLIENT_RENDER_FINISH_H_

#include <raylib.h>

#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Sets the uniforms of finish.glsl, which draws the lines and the paper over a
/// frame, except those of its wires.glsl. `frame` has its depth in a texture.
/// `line_width` is in pixels at 1080p, and `aloft` is Renderer::Aloft(). Call
/// it with the shader active, before the clip planes change.
void ShadeFinish(const Uniforms& shader, const RenderTexture2D& frame,
                 const Camera3D& camera, const Atmosphere& atmosphere,
                 float line_width, float aloft);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_FINISH_H_
