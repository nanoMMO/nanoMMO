#ifndef NANOMMO_CLIENT_RENDER_PLAN_H_
#define NANOMMO_CLIENT_RENDER_PLAN_H_

#include <array>

#include <raylib.h>

namespace nanommo {

/// Top-down render targets of a square of the land, sampled by world position.
class Plan {
 public:
  static constexpr int kMost = 2;

  /// `format` is an rlPixelFormat, `across` is in meters.
  Plan(int pixels, float across, int pictures, int format);
  ~Plan();

  Plan(const Plan&) = delete;
  Plan& operator=(const Plan&) = delete;

  /// False if the GPU doesn't support the format as a render target.
  bool ready() const { return framebuffer_ != 0; }
  float across() const { return across_; }
  /// From the next Begin().
  void set_across(float across) { across_ = across; }
  int pixels() const { return pixels_; }
  unsigned int texture(int picture) const { return textures_[picture]; }

  /// Redirects drawing to the textures, centered at `middle`.
  void Begin(Vector2 middle);
  /// Restores the previous framebuffer.
  void End();

  /// Full-screen pass. The vertex shader has to be whole.vert.
  void Fill(Shader shader) const;

  /// Instanced quads, placed by the vertex shader with gl_InstanceID.
  void DrawSquares(Shader shader, int squares) const;

  /// Center x and z, and 1 / across. Uniform for the lookup.
  Vector3 place() const { return {middle_.x, middle_.y, 1.0f / across_}; }

  /// Binds a texture to a texture unit.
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
