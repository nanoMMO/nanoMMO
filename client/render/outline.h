#ifndef NANOMMO_CLIENT_RENDER_OUTLINE_H_
#define NANOMMO_CLIENT_RENDER_OUTLINE_H_

#include <raylib.h>

namespace nanommo {

/// Cel-shading outlines as raylib's example draws them, the model drawn again a
/// little bigger, inside out and dark, which shows round its edges. One shader
/// is for models with bones and one for those without.
struct Outline {
  Shader still;
  Shader skinned;
};

/// Draws a model with an outline's shader, inside out: with its front faces
/// culled, its back faces show, behind the model.
void DrawOutline(const Model& model, const Matrix& transform, Shader shader);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_OUTLINE_H_
