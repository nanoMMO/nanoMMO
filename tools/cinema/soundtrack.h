#ifndef NANOMMO_TOOLS_CINEMA_SOUNDTRACK_H_
#define NANOMMO_TOOLS_CINEMA_SOUNDTRACK_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/renderer.h"
#include "client/sound/ambience.h"
#include "client/sound/mixer.h"
#include "client/sound/soundboard.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "tools/cinema/film.pb.h"

namespace nanommo::cinema {

/// Resamples the output of a mixer for slow motion.
class Slowed {
 public:
  explicit Slowed(Mixer& mixer) : mixer_(mixer) {}

  void Add(float rate, std::span<float> left, std::span<float> right);

 private:
  Vector2 Next();

  Mixer& mixer_;
  std::array<float, 64> left_{};
  std::array<float, 64> right_{};
  std::size_t used_ = 64;
  float at_ = 0.0f;
  Vector2 before_{0.0f, 0.0f};
  Vector2 next_{0.0f, 0.0f};
};

/// Sound of a shot, heard from where the camera looks.
class Soundtrack {
 public:
  /// The seed decides the calls of animals and the thunder.
  Soundtrack(const Shot& shot, const Content& content, const Terrain& terrain,
             int land, float fps, uint32_t seed);

  /// Adds a frame after Renderer::Animate(seconds). The land is silent without
  /// a sky.
  void Hear(Renderer& renderer, float speed, float seconds,
            const std::optional<protocol::Sky>& sky);

  /// Adds the music of the shot and writes a WAV file.
  void Write(const std::string& path);

 private:
  struct Stereo {
    std::vector<float> left;
    std::vector<float> right;

    void Resize(std::size_t samples) {
      left.resize(samples, 0.0f);
      right.resize(samples, 0.0f);
    }
  };

  void HearLand(Renderer& renderer, const protocol::Sky& sky, Vector3 right,
                std::size_t to);
  void AddMusic();

  const Shot& shot_;
  const Terrain& terrain_;
  int land_;
  float fps_;
  int frames_ = 0;
  Ambience ambience_;
  Soundboard board_;
  Slowed slowed_;
  /// Of the figures and their skills.
  Stereo heard_;
  /// Of the land and the weather.
  Stereo bed_;
};

}  // namespace nanommo::cinema

#endif  // NANOMMO_TOOLS_CINEMA_SOUNDTRACK_H_
