#ifndef NANOMMO_CLIENT_RENDER_PORTRAIT_H_
#define NANOMMO_CLIENT_RENDER_PORTRAIT_H_

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/program.h"
#include "client/render/renderer.h"

namespace nanommo {

/// A picture of a figure for the interface, with the lines of the world and a
/// light contour for the dark pages.
///
/// ```
///   Renderer::DrawPreview() ---> model_, RGBA8 and depth, 2x the size
///                                  |
///                                  v
///                 portrait.frag: lines and paper of finish.glsl, the
///                                contour, and the mean of 4 pixels
///                                  |
///                                  v
///                                picture_, RGBA8 on a transparent ground
/// ```
class Portrait {
 public:
  Portrait();
  ~Portrait();

  Portrait(const Portrait&) = delete;
  Portrait& operator=(const Portrait&) = delete;

  /// Pixels of the picture. Call before the frame.
  void Draw(const Renderer& renderer, const Figure& figure,
            const Camera3D& camera, int width, int height);

  /// Upside down, as OpenGL has it. The id is 0 before the first Draw().
  Texture2D texture() const { return picture_.texture; }

 private:
  void Resize(int width, int height);

  Program program_;
  RenderTexture2D model_{};
  RenderTexture2D picture_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PORTRAIT_H_
