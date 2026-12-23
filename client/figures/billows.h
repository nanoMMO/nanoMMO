#ifndef NANOMMO_CLIENT_FIGURES_BILLOWS_H_
#define NANOMMO_CLIENT_FIGURES_BILLOWS_H_

#include <array>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// Clouds of fire and smoke in flat tones, gathered through a frame.
///
/// All lobes are instances of one ball. billows.glsl has its bumps as a union
/// of balls, which billows.vert moves the corners by and billows.frag shades.
class Billows {
 public:
  struct Lobe {
    Vector3 at{};
    /// Meters.
    float radius = 1.0f;
    Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
    /// [0, 1], from smoke to white-hot.
    float heat = 0.0f;
    /// [0, 1], 0 for a lobe that has broken up.
    float left = 1.0f;
    /// Height of the bumps, [0, 1].
    float lumps = 1.0f;
    /// [0, 1].
    float seed = 0.0f;
    /// Middle of the fire. The sides toward it are hotter.
    Vector3 core{};
    /// Firelight on the smoke, [0, 1].
    float lit = 0.0f;
    Color smoke = GRAY;
  };

  Billows();
  ~Billows();

  Billows(const Billows&) = delete;
  Billows& operator=(const Billows&) = delete;

  /// Takes the uniforms of world.frag for the light and the fog, and styleLight
  /// and styleShade.
  Shader shader() const { return shader_; }

  void Clear() { lobes_.clear(); }
  void Add(const Lobe& lobe);

  int lobes() const { return static_cast<int>(lobes_.size()); }
  int triangles() const;

  /// Once per frame, before the first Draw. The nearest to `eye` are drawn
  /// first, which hides most of the others from the fragment shader.
  void Send(Vector3 eye);
  /// Once per pass. `coarse` is for the shadow map and the reflections.
  void Draw(bool coarse) const;

 private:
  /// The GPU may still read the buffers of the last frames.
  static constexpr int kBuffers = 3;

  struct Instance {
    Vector4 place;
    Vector4 turn;
    Vector4 state;
    Vector4 core;
    Color smoke;
  };

  /// Range of the index buffer.
  struct Ball {
    int first = 0;
    int count = 0;
  };

  void Bind(int buffer);

  Shader shader_;
  int mvp_ = -1;
  std::array<int, 5> attributes_{};
  unsigned int corners_ = 0;
  unsigned int indices_ = 0;
  std::array<unsigned int, kBuffers> arrays_{};
  std::array<unsigned int, kBuffers> buffers_{};
  std::array<int, kBuffers> rooms_{};
  int sent_ = 0;
  Ball fine_;
  Ball coarse_;
  std::vector<Instance> lobes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BILLOWS_H_
