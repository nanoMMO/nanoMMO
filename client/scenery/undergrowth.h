#ifndef NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_
#define NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/survey.h"
#include "client/scenery/tread.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where one of a biome's plants grows on a land, which outlives it.
class Habitat {
 public:
  Habitat(const Terrain& terrain, const Survey& survey,
          const world::Plant& plant);

  /// How thick it grows there, from 0 to 1, whatever stands in the way.
  float At(float x, float z) const;

  /// Its own, by its name.
  uint32_t seed() const { return seed_; }

 private:
  const Terrain& terrain_;
  const Survey& survey_;
  const world::Plant& plant_;
  uint32_t seed_;
  /// The least noise of its drifts.
  float over_ = 0.0f;
};

struct Planted {
  Vector3 at{};
  /// In meters, how much it rises east and south.
  Vector2 slope{};
  /// As a multiple of its usual size.
  float scale = 1.0f;
  float yaw = 0.0f;
  float dice = 0.0f;
  /// In the biome's plants, and in its own colors.
  int plant = 0;
  int color = 0;
};

/// Over all of a land, the same for a seed on each machine.
std::vector<Planted> PlacePlants(
    const Terrain& terrain, const Survey& survey,
    const google::protobuf::RepeatedPtrField<world::Plant>& plants);

/// Along the foot of a town's stone wall, as the wall's verges say.
std::vector<Planted> PlaceVerges(
    const Terrain& terrain, const world::Town& town,
    const google::protobuf::RepeatedPtrField<world::Plant>& plants);

/// Of a plant that lights what's round it.
struct PlantLight {
  Vector3 at{};
  Color color{};
  float glow = 0.0f;
  float reach = 0.0f;
};

/// The nearest to an eye, whose glow fades before another takes their turn.
std::vector<PlantLight> NearestLights(std::span<const PlantLight> lights,
                                      Vector3 eye, std::size_t most);

class Blight;

/// What grows and lies between the grass, instanced.
class Undergrowth {
 public:
  Undergrowth(const Terrain& terrain, const Survey& survey,
              const world::Biome& biome, const world::Town& town);
  ~Undergrowth();

  Undergrowth(const Undergrowth&) = delete;
  Undergrowth& operator=(const Undergrowth&) = delete;

  /// For the light, the shadow map and the fog, as Grass::shader.
  Shader shader() const { return shader_; }

  /// The wind is in m/s, east and south.
  void Update(float seconds, Vector2 wind);

  /// As Grass::set_lift().
  void set_lift(std::function<float(float, float)> lift) {
    lift_ = std::move(lift);
  }

  /// Inside BeginMode3D. A tread bends what's round the player. Plants under
  /// the corrupted ground aren't drawn.
  void Draw(const Camera3D& camera, const Matrix& view_projection,
            const Atmosphere& atmosphere, const Tread* tread,
            const Blight& blight, GrassDetail detail);

  const std::vector<Planted>& plants() const { return planted_; }

  const std::vector<PlantLight>& lights() const { return lights_; }

  /// Of the last Draw.
  int draws() const { return draws_; }
  int triangles() const { return triangles_; }

 private:
  /// Of a plant, each with a simpler one for afar after them.
  static constexpr int kShapes = 2;
  static constexpr int kBuffers = 3;

  /// Attributes of plants.vert.
  struct Instance {
    Vector4 place;
    Vector3 own;
    Vector4 lay;
  };

  struct Stretch {
    int first = 0;
    int count = 0;
  };

  struct Kind {
    float seen = 0.0f;
    float glow = 0.0f;
    bool bends = false;
    float tall = 0.0f;
    std::vector<float> colors;
    std::array<Stretch, 2 * kShapes> shapes;
    std::array<std::vector<Instance>, 2 * kShapes> shown;
  };

  struct Tile {
    BoundingBox box{};
    /// The furthest that one of its plants shows from.
    float seen = 0.0f;
    int first = 0;
    int count = 0;
  };

  void Set(const char* name, const void* value, int type);
  void Gather(const Camera3D& camera, const Matrix& view_projection,
              const Atmosphere& atmosphere, const Tread* tread,
              const Blight& blight, GrassDetail detail);

  std::vector<Planted> planted_;
  std::function<float(float, float)> lift_;
  std::vector<Tile> tiles_;
  std::vector<PlantLight> lights_;
  std::vector<Kind> kinds_;
  Shader shader_;
  std::map<std::string, int> places_;
  unsigned int vertices_ = 0;
  unsigned int corners_ = 0;
  /// In turns, since the GPU may still draw from the last frame's.
  std::array<unsigned int, kBuffers> buffers_{};
  int turn_ = 0;
  std::vector<Instance> upload_;
  std::array<int, 3> attributes_{};
  float clock_ = 0.0f;
  Vector2 way_{1.0f, 0.0f};
  float force_ = 0.0f;
  float drift_ = 0.0f;
  int draws_ = 0;
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_
