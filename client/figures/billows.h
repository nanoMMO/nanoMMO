#ifndef NANOMMO_CLIENT_FIGURES_BILLOWS_H_
#define NANOMMO_CLIENT_FIGURES_BILLOWS_H_

#include <array>
#include <cstddef>
#include <vector>

#include <raylib.h>

#include "client/render/program.h"

namespace nanommo {

/// Clouds of fire and smoke in flat tones, gathered through a frame.
///
/// All lobes are instances of one ball. billows.glsl has the bumps as a union
/// of balls, which billows.vert moves the corners by and billows.frag shades.
/// Whole lobes have a shader without discard, which lets the GPU skip the ones
/// behind them.
class Billows {
 public:
  enum class Pass { kFrame, kReflection, kShadow };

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
  std::array<const Program*, 2> programs() const { return {&whole_, &torn_}; }

  void Clear();
  void Add(const Lobe& lobe);

  int lobes() const;
  int triangles() const;

  /// Once per frame, before the first Draw. The nearest to `eye` are drawn
  /// first.
  void Send(Vector3 eye);
  void Draw(Pass pass) const;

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

  struct Batch {
    std::vector<Instance> lobes;
    std::array<unsigned int, kBuffers> arrays{};
    std::array<unsigned int, kBuffers> buffers{};
    /// In instances.
    std::array<int, kBuffers> rooms{};
  };

  void Bind(Batch& batch) const;
  void Draw(const Batch& batch, const Program& program, const Ball& ball) const;

  Program whole_;
  Program torn_;
  Program shadow_;
  unsigned int corners_ = 0;
  unsigned int indices_ = 0;
  std::size_t sent_ = 0;
  Ball fine_;
  Ball coarse_;
  /// Whole lobes, and those with holes.
  std::array<Batch, 2> batches_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BILLOWS_H_
