#ifndef NANOMMO_CLIENT_SCENERY_BUILDINGS_H_
#define NANOMMO_CLIENT_SCENERY_BUILDINGS_H_

#include <vector>

#include <raylib.h>

#include "client/render/camera.h"
#include "client/render/triangles.h"
#include "client/scenery/campfires.h"
#include "client/scenery/carpentry.h"
#include "client/scenery/shapes.h"
#include "common/content/factions.pb.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The frame's origin is the floor, or the street for a gatehouse.
struct Placed {
  world::Building building;
  uint32_t quirks = 0;
  Frame frame;
  /// In meters, how far the foundations reach below the floor.
  float foot = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  int index = 0;
};

std::vector<Placed> PlaceBuildings(const Terrain& terrain,
                                   const world::Town& town);

/// A windmill's sails, the cloth of a flag or a pennant, the flag of a faction
/// or a clock's hands.
struct Mover {
  enum class Kind { kSails, kCloth, kHung, kHands };
  Kind kind = Kind::kCloth;
  Vector3 at{};
  Vector3 ahead{};
  Vector3 right{};
  /// The sails' speed is in turns a minute in a light wind.
  int sails = 4;
  float length = 0.0f;
  float width = 0.0f;
  float turns = 0.0f;
  /// The share of the drop left at the free end, and the tails it's cut into.
  float fly = 0.0f;
  float drop = 0.0f;
  float narrows = 0.0f;
  int tails = 1;
  Color cloth = WHITE;
  Color band = BLANK;
  Color frame = BROWN;
  float phase = 0.0f;
  /// Of a flag that hangs, with `at` in the middle of the bar.
  factions::Emblem emblem = factions::EMBLEM_NONE;
};

/// All that stands in a town but for its wall.
struct Townscape {
  std::vector<Raised> pieces;
  std::vector<Mover> movers;
  std::vector<Chimney> chimneys;
};

Townscape RaiseTown(const Terrain& terrain, const std::vector<Placed>& placed,
                    const world::Town& town);

/// The boxes that a camera stays out of, one for each floor and each roof.
std::vector<Bulk> BulksOf(const Terrain& terrain,
                          const std::vector<Placed>& placed);

/// The same for the wall round the town, open at its ways in.
std::vector<Bulk> WallBulks(const Terrain& terrain);

/// The middle of each fir that wears a string of lights.
std::vector<Vector3> TreeLights(const std::vector<Placed>& placed);

/// Moving parts, as one mesh.
class Movers {
 public:
  Movers(std::vector<Mover> movers, Shader shader);
  ~Movers();

  Movers(const Movers&) = delete;
  Movers& operator=(const Movers&) = delete;

  /// The wind is in m/s, east and south, and the day from midnight, 0, to 1.
  void Update(float seconds, Vector2 wind, float day);

  void Draw() const;
  void Draw(const Shader& shader) const;

  int triangles() const { return shown_ / 3; }

  /// Round each of them, at each turn and in each wind.
  const std::vector<BoundingBox>& boxes() const { return boxes_; }

 private:
  void Add(const std::vector<Face>& faces);

  std::vector<Mover> movers_;
  std::vector<BoundingBox> boxes_;
  std::vector<float> turned_;
  float clock_ = 0.0f;
  Vector2 way_{0.6f, 0.8f};
  float strength_ = 0.0f;
  Model model_{};
  int most_ = 0;
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  int shown_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BUILDINGS_H_
