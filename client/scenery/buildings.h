#ifndef NANOMMO_CLIENT_SCENERY_BUILDINGS_H_
#define NANOMMO_CLIENT_SCENERY_BUILDINGS_H_

#include <raylib.h>

#include <vector>

#include "client/render/triangles.h"
#include "client/scenery/palisade.h"
#include "client/scenery/shapes.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A building of the town where it stands, with the defaults filled in, on
/// the ground. Its frame's origin is its floor, at the highest ground under
/// it, or for a gatehouse, at the street through its arch.
struct Placed {
  world::Building building;
  Frame frame;
  /// How far below the floor the lowest ground under it is, in metres, which
  /// its foundations reach down past.
  float foot = 0.0f;
  /// How far it reaches across its front and out of it, from its middle.
  float half_x = 0.0f;
  float half_z = 0.0f;
  /// Which building of the town it is, for the dice that shade its stones.
  int index = 0;
};

/// The town's buildings on the ground, a gatehouse at a way in where the
/// wall crosses the way, as wide as the way.
std::vector<Placed> PlaceBuildings(const Terrain& terrain,
                                   const world::Town& town);

/// What of each building stands still, as a piece of the chunk it stands in.
std::vector<Piece> BuildingPieces(const std::vector<Placed>& placed,
                                  const world::Town& town);

/// What of the buildings moves, a windmill's sails, which turn faster in a
/// stronger wind, and the cloth of a flag or of a tower's pennant, which flies
/// the way the wind blows, ripples, and hangs down in a calm, and the puffs
/// of smoke from a house's chimney, which rise, swell and drift downwind.
struct Mover {
  enum class Kind { kSails, kCloth, kSmoke };
  Kind kind = Kind::kCloth;
  /// The sails' hub, the top of the pole the cloth hangs from, or the top of
  /// the chimney.
  Vector3 at{};
  /// Out of the sails' front, which they turn round, and across it.
  Vector3 ahead{};
  Vector3 right{};
  /// The sails' count, length and width, and how many turns they make in a
  /// minute in a light wind.
  int sails = 4;
  float length = 0.0f;
  float width = 0.0f;
  float turns = 0.0f;
  /// How far the cloth flies out and hangs down, how much of the drop is
  /// left at its free end, as a pennant narrows, and how many tails that end
  /// is cut into.
  float fly = 0.0f;
  float drop = 0.0f;
  float narrows = 0.0f;
  int tails = 1;
  /// The cloth's colour, or the smoke's, its bands' along its edges, or blank
  /// for none, and
  /// the sails' frames'.
  Color cloth = WHITE;
  Color band = BLANK;
  Color frame = BROWN;
  /// Where in its swing it starts, so that no two move together.
  float phase = 0.0f;
};

std::vector<Mover> BuildingMovers(const std::vector<Placed>& placed,
                                  const world::Town& town);

/// Where the strings of lights on the town's firs cast their glow from, in
/// the middle of each fir that wears them.
std::vector<Vector3> TreeLights(const std::vector<Placed>& placed);

/// The moving parts of the town's buildings, as one mesh that each frame
/// fills again.
class Movers {
 public:
  Movers(std::vector<Mover> movers, Shader shader);
  ~Movers();

  Movers(const Movers&) = delete;
  Movers& operator=(const Movers&) = delete;

  /// Moves them on by the seconds in the wind, in metres a second east and
  /// south, and fills the mesh.
  void Update(float seconds, Vector2 wind);

  void Draw() const;

  int triangles() const { return shown_ / 3; }

 private:
  void Add(const std::vector<Face>& faces);

  std::vector<Mover> movers_;
  /// How far round each windmill's sails have turned, in radians.
  std::vector<float> turned_;
  float clock_ = 0.0f;
  /// The way the cloth flies, which follows the wind's, and how hard the
  /// wind blows, both eased.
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
