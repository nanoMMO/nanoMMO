#ifndef NANOMMO_CLIENT_SCENERY_FISH_H_
#define NANOMMO_CLIENT_SCENERY_FISH_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The shoals of fish in a land's shallows.
class Fish {
 public:
  /// Up to the biome's count, 12 m apart and in water 0.3 to 0.8 m deep.
  Fish(const Terrain& terrain, const world::Shoals& shoals, Shader shader);
  ~Fish();

  Fish(const Fish&) = delete;
  Fish& operator=(const Fish&) = delete;

  /// Startles shoals near players. Up to 160 fish show, within 45 m of the eye.
  void Update(float seconds, const Terrain& terrain, Vector3 eye,
              const std::vector<Figure>& figures);

  void Draw() const;

  int triangles() const { return shown_ / 3; }

 private:
  struct Swimmer {
    Vector2 at{};
    Vector2 slot{};
    float yaw = 0.0f;
    float length = 0.2f;
    float phase = 0.0f;
    float beat = 0.0f;
    Color color = WHITE;
    // In m/s away from a startle, which dies away.
    Vector2 dart{};
  };

  // It roams up to 5 m from its home.
  struct Shoal {
    Vector2 home{};
    Vector2 at{};
    Vector2 to{};
    float yaw = 0.0f;
    uint32_t seed = 0;
    int rolls = 0;
    // Seconds until it has gathered again after a startle.
    float scared = 0.0f;
    std::vector<Swimmer> fish;
  };

  void Swim(Shoal& shoal, float seconds, const Terrain& terrain) const;
  static Vector2 Wander(Shoal& shoal, const Terrain& terrain);
  static void Startle(Shoal& shoal, Vector2 from, const Terrain& terrain);
  void Add(const Swimmer& fish, const Terrain& terrain);

  std::vector<Shoal> shoals_;
  float clock_ = 0.0f;
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FISH_H_
