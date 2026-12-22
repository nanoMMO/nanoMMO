#ifndef NANOMMO_CLIENT_RENDER_PLAN_H_
#define NANOMMO_CLIENT_RENDER_PLAN_H_

#include <array>

#include <raylib.h>

namespace nanommo {

/// Small pictures of a square of the land from straight above, which a frame
/// draws for its shaders to read by where they are.
class Plan {
 public:
  static constexpr int kMost = 2;

  /// The format is a rlPixelFormat, and across is in meters.
  Plan(int pixels, float across, int pictures, int format);
  ~Plan();

  Plan(const Plan&) = delete;
  Plan& operator=(const Plan&) = delete;

  /// The GPU may give no framebuffer for the format.
  bool ready() const { return framebuffer_ != 0; }
  float across() const { return across_; }
  int pixels() const { return pixels_; }
  unsigned int texture(int picture) const { return textures_[picture]; }

  /// Until End, draws go into the pictures, which are round this place.
  void Begin(Vector2 middle);
  /// Goes back to drawing where Begin found us.
  void End();

  /// Runs the shader for each pixel, which has whole.vert as its other half.
  void Fill(Shader shader) const;

  /// Runs it for that many squares of two triangles, which it places by number.
  void DrawSquares(Shader shader, int squares) const;

  /// The middle's x and z, and a meter as a share of the square.
  Vector3 place() const { return {middle_.x, middle_.y, 1.0f / across_}; }

  /// Holds a picture in one of the GPU's units, where shaders find it.
  void Bind(int picture, int slot) const;

 private:
  int pixels_;
  float across_;
  int pictures_;
  unsigned int framebuffer_ = 0;
  unsigned int corners_ = 0;
  std::array<unsigned int, kMost> textures_{};
  Vector2 middle_{0.0f, 0.0f};
  unsigned int outer_ = 0;
  int outer_width_ = 0;
  int outer_height_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PLAN_H_
