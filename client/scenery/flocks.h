#ifndef NANOMMO_CLIENT_SCENERY_FLOCKS_H_
#define NANOMMO_CLIENT_SCENERY_FLOCKS_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/survey.h"
#include "client/scenery/undergrowth.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Birds that take off as a player nears, butterflies round the flowers and
/// what else flies over a biome.
class Flocks {
 public:
  struct Flyer {
    Vector3 at{};
    /// In m/s, or 0 on the ground.
    Vector3 way{};
    /// Where it sits, or the middle of its circle on the ground.
    Vector3 perch{};
    float yaw = 0.0f;
    float phase = 0.0f;
    float beat = 0.0f;
    /// Seconds until it takes off after the first of its flock.
    float late = 0.0f;
    float size = 1.0f;
    Color color{};
    bool sits = false;
  };

  struct Flock {
    /// In the biome's flyers.
    int kind = 0;
    Vector2 home{};
    uint32_t seed = 0;
    /// Seconds left in the air.
    float air = 0.0f;
    float clock = 0.0f;
    std::vector<Flyer> flyers;
  };

  /// The plants are what PlacePlants gave for the biome.
  Flocks(const Terrain& terrain, const Survey& survey,
         std::span<const Planted> planted, const world::Biome& biome,
         Shader shader);
  ~Flocks();

  Flocks(const Flocks&) = delete;
  Flocks& operator=(const Flocks&) = delete;

  /// The dark goes from 0 by day to 1 at night.
  void Update(float seconds, const Terrain& terrain, Vector3 eye, float dark,
              const std::vector<Figure>& figures);

  /// What the last Update moved.
  void Draw();

  const std::vector<Flock>& flocks() const { return flocks_; }
  int triangles() const { return shown_ / 3; }

 private:
  void Fly(Flock& flock, float seconds, const Terrain& terrain,
           bool disturbed) const;
  void Add(const Flyer& flyer, const world::Flyers& kind, float scale);
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color);

  world::Biome biome_;
  std::vector<Flock> flocks_;
  Shader shader_;
  /// Made as it first draws, since moving them takes no window.
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FLOCKS_H_
