#ifndef NANOMMO_CLIENT_SCENERY_FISH_H_
#define NANOMMO_CLIENT_SCENERY_FISH_H_

#include <raylib.h>

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The shoals of fish in a land's shallows, which wander round their homes,
/// scatter from players coming near and gather again, drawn as one mesh of
/// small solid fish under the water.
class Fish {
 public:
  /// Places up to the biome's count of shoals at depths of 0.3 to 0.8 m, 12 m
  /// apart, with fewer far from the middle, each of 5 to 8 fish in one of the
  /// biome's colours. A biome without colours has none.
  Fish(const Terrain& terrain, const world::Shoals& shoals, Shader shader);
  ~Fish();

  Fish(const Fish&) = delete;
  Fish& operator=(const Fish&) = delete;

  /// Moves the shoals on by the seconds, startles those within 4.5 m of a
  /// player among the figures, and fills the mesh with the fish within 45 m
  /// of the eye, 160 at most.
  void Update(float seconds, const Terrain& terrain, Vector3 eye,
              const std::vector<Figure>& figures);

  /// Draws the fish the last Update filled the mesh with.
  void Draw() const;

  /// The triangles the last Update filled, for the frame's count.
  int triangles() const { return shown_ / 3; }

 private:
  // A fish, which follows its slot in the shoal, darts off when startled
  // and beats its tail faster the faster it goes.
  struct Swimmer {
    Vector2 at{};
    // Where it keeps in the shoal, from the shoal's middle, facing ahead.
    Vector2 slot{};
    float yaw = 0.0f;
    float length = 0.2f;
    float phase = 0.0f;
    float beat = 0.0f;
    Color color = WHITE;
    // Its speed away from a startle, in metres a second, which dies away.
    Vector2 dart{};
  };

  // A shoal, which roams up to 5 m from its home in the shallows.
  struct Shoal {
    Vector2 home{};
    Vector2 at{};
    Vector2 to{};
    float yaw = 0.0f;
    uint32_t seed = 0;
    // How many numbers it has drawn from its seed, for the next.
    int rolls = 0;
    // Seconds until it has gathered again after a startle.
    float scared = 0.0f;
    std::vector<Swimmer> fish;
  };

  // Moves the shoal towards where it's going, faster while scared, and its
  // fish after their slots, keeping them off the shore.
  void Swim(Shoal& shoal, float seconds, const Terrain& terrain) const;
  // A place in the shallows within the shoal's roam of its home, or its home.
  static Vector2 Wander(Shoal& shoal, const Terrain& terrain);
  // Sends the shoal 6 m away from the place, through the shallows, with its
  // fish darting apart.
  static void Startle(Shoal& shoal, Vector2 from, const Terrain& terrain);
  // Adds the fish's triangles to the mesh's buffers.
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
