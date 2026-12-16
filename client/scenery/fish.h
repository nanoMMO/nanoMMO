#ifndef NANOMMO_CLIENT_SCENERY_FISH_H_
#define NANOMMO_CLIENT_SCENERY_FISH_H_

#include <raylib.h>

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Fish {
 public:
  Fish(const Terrain& terrain, const world::Shoals& shoals, Shader shader);
  ~Fish();

  Fish(const Fish&) = delete;
  Fish& operator=(const Fish&) = delete;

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
    Vector2 dart{};
  };

  struct Shoal {
    Vector2 home{};
    Vector2 at{};
    Vector2 to{};
    float yaw = 0.0f;
    uint32_t seed = 0;
    int rolls = 0;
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
