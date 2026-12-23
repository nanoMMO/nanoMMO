#ifndef NANOMMO_CLIENT_RENDER_REFLECTIONS_H_
#define NANOMMO_CLIENT_RENDER_REFLECTIONS_H_

#include <raylib.h>

namespace nanommo {

/// Camera mirrored at the plane y = height.
Camera3D Mirrored(const Camera3D& camera, float height);

/// Oblique near-plane clipping at y = height, which removes geometry below the
/// water. The camera has to be below the plane.
Matrix CutBelow(const Matrix& projection, const Matrix& view, float height);

/// Planar water reflection at half resolution, RGBA16F.
class Reflections {
 public:
  Reflections() = default;
  ~Reflections();

  Reflections(const Reflections&) = delete;
  Reflections& operator=(const Reflections&) = delete;

  /// Redirects drawing to the texture. False if the GPU doesn't support it.
  bool Begin();

  /// Restores the previous framebuffer.
  void End();

  unsigned int texture() const { return picture_.texture.id; }

 private:
  void Resize(int width, int height);

  RenderTexture2D picture_{};
  int width_ = 0;
  int height_ = 0;
  unsigned int outer_ = 0;
  int outer_width_ = 0;
  int outer_height_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_REFLECTIONS_H_
