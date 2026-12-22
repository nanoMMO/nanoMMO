#ifndef NANOMMO_CLIENT_SCENERY_LILIES_H_
#define NANOMMO_CLIENT_SCENERY_LILIES_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/wake.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct Lily {
  Vector2 home{};
  /// In meters, from its middle to its rim.
  float radius = 0.2f;
  float yaw = 0.0f;
  Color color = GREEN;
  /// The petals of one in bloom.
  std::optional<Color> bloom;
};

/// Up to the lake's count, in patches where the water is 0.3 to 1.5 m deep.
std::vector<Lily> PlaceLilies(const Terrain& terrain, const world::Lake& lake);

/// The lily pads on a land's lake.
class Lilies {
 public:
  Lilies(const Terrain& terrain, const world::Lake& lake, const Look& look,
         Shader shader);
  ~Lilies();

  Lilies(const Lilies&) = delete;
  Lilies& operator=(const Lilies&) = delete;

  /// Whoever wades pushes them aside, and ripples rock them. now is on the
  /// sea's clock.
  void Update(float seconds, float now, const Terrain& terrain, Vector3 eye,
              const std::vector<Figure>& figures,
              std::span<const Ripple> ripples);

  void Draw() const;

  int triangles() const { return shown_ / 3; }

 private:
  struct Pad {
    Lily lily;
    Vector2 at{};
    Vector2 speed{};
    float spin = 0.0f;
    float phase = 0.0f;
    // From 0 to 1, how much it rocks.
    float rocked = 0.0f;
  };

  void Move(Pad& pad, float seconds, float now,
            const std::vector<Figure>& figures,
            std::span<const Ripple> ripples) const;
  void Add(const Pad& pad, float now, const Terrain& terrain);

  std::vector<Pad> pads_;
  Liquid sea_;
  Model model_{};
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LILIES_H_
