#ifndef NANOMMO_CLIENT_SCENERY_SPLASHES_H_
#define NANOMMO_CLIENT_SCENERY_SPLASHES_H_

#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/live_mesh.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/territory.h"

namespace nanommo {

/// Flat shapes that swimmers throw up from water and lava, in one mesh with the
/// land's shader. Drawn before the sea, which covers what is under the surface.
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

  /// Splashes where a figure starts to swim, dives, comes up or kicks. Divers
  /// leave bubbles, wet figures drip and burning ones throw embers. Those
  /// outside of the territory are in another land's water.
  void Follow(const std::vector<Figure>& figures,
              const Territory& territory = {});

  /// Height of the waves at a place, in meters.
  using Surface = std::function<float(float x, float z)>;

  /// `size` is the radius of the crown in meters, `arc` the part of it in
  /// radians around `yaw`.
  void Throw(Vector3 at, float size, float yaw = 0.0f,
             float arc = 2.0f * std::numbers::pi_v<float>);

  void Update(float seconds, const Surface& surface);

  void Draw() const { mesh_.Draw(); }

  int triangles() const { return mesh_.triangles(); }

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
    /// Height of the ground, where a drop ends.
    float end = -100.0f;
    float age = 0.0f;
    float phase = 0.0f;
  };

  struct Swimmer {
    Swim swim = Swim::kNone;
    float strokes = 0.0f;
    /// Seconds on clock_, of the last bubbles and the last crown.
    float bubbled = 0.0f;
    float threw = -1.0f;
    /// Parts of the next drop or ember, which falls at 1.
    float dripped = 0.0f;
    bool seen = false;
  };

  float Roll();
  /// Behind the claws of a mount that flies low.
  void Trail(const Figure& figure);
  void Spatter(const Crown& crown);
  void Bubble(Vector3 at);
  void Drip(const Figure& figure);
  void Add(const Crown& crown);
  void AddSheet(const Crown& crown);
  void Add(const Drop& drop);
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color color);

  bool lava_;
  Color pale_;
  Color tint_;
  float clock_ = 0.0f;
  float followed_ = 0.0f;
  /// Seconds since the last picture.
  float held_ = 0.0f;
  bool fresh_ = false;
  uint32_t rolls_ = 0;
  std::map<uint64_t, Swimmer> swimmers_;
  std::vector<Crown> crowns_;
  std::vector<Drop> drops_;
  LiveMesh mesh_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SPLASHES_H_
