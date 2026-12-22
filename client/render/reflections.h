#ifndef NANOMMO_CLIENT_RENDER_REFLECTIONS_H_
#define NANOMMO_CLIENT_RENDER_REFLECTIONS_H_

#include <raylib.h>

namespace nanommo {

/// The camera as still water at this height shows it, turned left to right.
Camera3D Mirrored(const Camera3D& camera, float height);

/// The projection with its near side laid along that height, which cuts away
/// what's below it. The camera is below it too.
Matrix CutBelow(const Matrix& projection, const Matrix& view, float height);

/// What the water mirrors, at half the size of the frame it's in.
class Reflections {
 public:
  Reflections() = default;
  ~Reflections();

  Reflections(const Reflections&) = delete;
  Reflections& operator=(const Reflections&) = delete;

  /// Until End, draws go into the picture. False when the GPU can't.
  bool Begin();

  /// Goes back to drawing where Begin found us.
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
