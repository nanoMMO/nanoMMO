#ifndef NANOMMO_CLIENT_SCENERY_SPLASHES_H_
#define NANOMMO_CLIENT_SCENERY_SPLASHES_H_

#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Flat shapes that swimmers throw up from water and lava, in one mesh with the
/// land's shader. Drawn before the sea, which covers what is under its surface.
///
/// ```
///             '    .        drops on parabolas, embers over lava
///      \   |    |   /
///    ---\--|----|--/---     a crown of petals, 0.5 s
///         o  o              bubbles of a diver
/// ```
class Splashes {
 public:
  /// Seconds.
  static constexpr float kLasts = 0.5f;

  Splashes(const Liquid& liquid, bool lava, Shader shader);
  ~Splashes();

  Splashes(const Splashes&) = delete;
  Splashes& operator=(const Splashes&) = delete;

  /// Pictures a second, or 0 for one on each frame.
  void set_rate(float rate) { rate_ = rate; }

  /// Splashes where a figure starts to swim, dives, comes up or kicks. Divers
  /// leave bubbles.
  void Follow(const std::vector<Figure>& figures);

  /// Height of the waves at a place, in meters.
  using Surface = std::function<float(float x, float z)>;

  /// `size` is the radius of the crown in meters, `arc` the part of it in
  /// radians around `yaw`.
  void Throw(Vector3 at, float size, float yaw = 0.0f,
             float arc = 2.0f * std::numbers::pi_v<float>);

  void Update(float seconds, const Surface& surface);

  void Draw() const;

  int triangles() const { return shown_ / 3; }

 private:
  struct Crown {
    Vector3 at{};
    float size = 0.0f;
    float yaw = 0.0f;
    float arc = 0.0f;
    float age = 0.0f;
    uint32_t seed = 0;
  };

  struct Drop {
    enum class Kind { kWater, kEmber, kBubble };
    Kind kind = Kind::kWater;
    Vector3 at{};
    Vector3 speed{};
    /// Radius in meters.
    float size = 0.0f;
    float age = 0.0f;
    float phase = 0.0f;
  };

  struct Swimmer {
    Swim swim = Swim::kNone;
    float strokes = 0.0f;
    /// Seconds on clock_, of the last bubbles.
    float bubbled = 0.0f;
    bool seen = false;
  };

  float Roll();
  void Spatter(const Crown& crown);
  void Bubble(Vector3 at);
  void Add(const Crown& crown);
  void Add(const Drop& drop);
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color color);
  void Upload();

  Shader shader_;
  bool lava_;
  Color pale_;
  Color tint_;
  float rate_ = 0.0f;
  float clock_ = 0.0f;
  /// Seconds since the last picture.
  float held_ = 0.0f;
  bool fresh_ = false;
  uint32_t rolls_ = 0;
  std::map<uint64_t, Swimmer> swimmers_;
  std::vector<Crown> crowns_;
  std::vector<Drop> drops_;
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SPLASHES_H_
