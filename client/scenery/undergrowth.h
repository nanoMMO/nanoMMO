#ifndef NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_
#define NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/breeze.h"
#include "client/scenery/survey.h"
#include "client/scenery/tread.h"
#include "common/content/resources.h"
#include "common/content/scatter.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where one of a biome's plants grows on a land, which outlives it.
class Habitat {
 public:
  Habitat(const Terrain& terrain, const Survey& survey,
          const world::Plant& plant);
  /// `origin` is that of the plant's land, which is the terrain or a neighbor.
  Habitat(const Terrain& terrain, const Survey& survey,
          const world::Plant& plant, const NoiseOrigin& origin);

  /// How thick it grows there, from 0 to 1, whatever stands in the way.
  float At(float x, float z) const;

  /// The plant in a cell of the Scatter.
  std::optional<Sprout> In(int i, int j, Scatter::Room room) const;
  const Scatter& scatter() const { return scatter_; }

 private:
  /// Whether an inland plant has fresh water nearby.
  bool Allows(float x, float z) const;

  const Survey& survey_;
  Scatter scatter_;
};

struct Planted {
  Vector3 at{};
  /// In meters, how much it rises east and south.
  Vector2 slope{};
  /// As a multiple of the usual size.
  float scale = 1.0f;
  float yaw = 0.0f;
  float dice = 0.0f;
  /// In the biome's plants, and in the plant's colors.
  int plant = 0;
  int color = 0;
  /// ResourceNode id, or 0 for scenery.
  uint32_t node = 0;
};

using Plants = google::protobuf::RepeatedPtrField<world::Plant>;

/// The plants of a biome, and after them those of the neighbors in order.
Plants PlantsOf(const world::Biome& biome, const Borderland& borderland);

/// Over all of a land, the same for a seed on each machine. `plants` are those
/// of the land. The neighbors' grow by Borderland::Plants(), at the places that
/// they have in the neighbor's pattern, with the numbers that PlantsOf()
/// gives them. Those that `nodes` has come from there, for the server to know
/// them by their ids, and stay on their side of a seam.
std::vector<Planted> PlacePlants(const Terrain& terrain, const Survey& survey,
                                 const Plants& plants,
                                 const Borderland& borderland = {},
                                 const ResourceNodes* nodes = nullptr);

/// A ResourceNode as it stands on the ground.
struct Harvestable {
  /// The id of the node, and the id of the resources::Resource.
  uint32_t node = 0;
  uint32_t resource = 0;
  Vector3 at{};
  /// Meters.
  float size = 0.0f;
  Color color{};
  bool gone = false;
};

/// Along the foot of a town's stone wall, as the wall's verges say.
std::vector<Planted> PlaceVerges(
    const Terrain& terrain, const world::Town& town,
    const google::protobuf::RepeatedPtrField<world::Plant>& plants);

/// Behind the line of a plowed field, all of one size and turned alike.
std::vector<Planted> PlaceRows(const Terrain& terrain,
                               const world::PlowedField& field,
                               const Plants& plants);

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
  /// Without nodes, a plant that can be harvested elsewhere is scenery here.
  Undergrowth(ProgramPool& programs, const Terrain& terrain,
              const Survey& survey, const world::Biome& biome,
              const world::Land& own, const Borderland& borderland = {},
              const ResourceNodes* nodes = nullptr);
  ~Undergrowth();

  Undergrowth(const Undergrowth&) = delete;
  Undergrowth& operator=(const Undergrowth&) = delete;

  /// For the light, the shadow map and the fog, as Grass::shader.
  const Program& program() const { return program_; }

  void Update(float seconds, const Breeze& breeze);

  /// As Grass::set_lift().
  void set_lift(std::function<float(float, float)> lift) {
    lift_ = std::move(lift);
  }

  /// Inside BeginMode3D. A tread bends what's round the player. Plants under
  /// the corrupted ground aren't drawn.
  void Draw(const Camera3D& camera, const Matrix& view_projection,
            const Atmosphere& atmosphere, const Tread* tread,
            const Blight& blight, GrassDetail detail);

  /// Breaks the nodes in `gone` down to Resource.stub, and lets the others
  /// grow back. `at_once` skips the animation.
  void set_harvested(const std::set<uint32_t>& gone, bool at_once);

  /// The first node on the ray within `far` meters of `from`, unless it's gone.
  std::optional<Harvestable> PickNode(Ray ray, Vector3 from, float far) const;
  std::optional<Harvestable> NearestNode(Vector3 from, float reach) const;
  /// Also one that is gone.
  std::optional<Harvestable> NodeOf(uint32_t id) const;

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

  /// Where plants.vert has a member of Instance, which the layout there says.
  /// Asking the driver would wait for all shaders that it compiles.
  struct Attribute {
    int at = 0;
    int parts = 0;
    std::size_t offset = 0;
  };
  static constexpr std::array<Attribute, 3> kAttributes = {
      {{.at = 10, .parts = 4, .offset = offsetof(Instance, place)},
       {.at = 11, .parts = 3, .offset = offsetof(Instance, own)},
       {.at = 12, .parts = 4, .offset = offsetof(Instance, lay)}}};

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
    /// The furthest that one of the plants in it shows from.
    float seen = 0.0f;
    int first = 0;
    int count = 0;
  };

  struct Node {
    Vector3 at{};
    float size = 0.0f;
    Color color{};
    uint32_t resource = 0;
    float stub = 0.0f;
    /// Index into lights_, or -1, with the full glow.
    int light = -1;
    float glow = 0.0f;
    bool gone = false;
    /// Share of the size that shows.
    float left = 1.0f;
  };

  static Harvestable Shown(uint32_t id, const Node& node);
  void Resize(Node& node, float left);

  void Gather(const Camera3D& camera, const Matrix& view_projection,
              const Atmosphere& atmosphere, const Tread* tread,
              const Blight& blight, GrassDetail detail);

  std::vector<Planted> planted_;
  std::function<float(float, float)> lift_;
  std::vector<Tile> tiles_;
  std::vector<PlantLight> lights_;
  std::map<uint32_t, Node> nodes_;
  std::set<uint32_t> changing_;
  std::vector<Kind> kinds_;
  Program program_;
  unsigned int vertices_ = 0;
  unsigned int corners_ = 0;
  /// In turns, since the GPU may still draw from the last frame's.
  std::array<unsigned int, kBuffers> buffers_{};
  int turn_ = 0;
  std::vector<Instance> upload_;
  Breeze breeze_;
  int draws_ = 0;
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_UNDERGROWTH_H_
