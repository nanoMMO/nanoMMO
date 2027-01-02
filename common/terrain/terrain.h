#ifndef NANOMMO_COMMON_TERRAIN_TERRAIN_H_
#define NANOMMO_COMMON_TERRAIN_TERRAIN_H_

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "common/terrain/box_grid.h"
#include "common/terrain/bridges.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/dunes.h"
#include "common/terrain/fort.h"
#include "common/terrain/groves.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/place.h"
#include "common/terrain/rock_shape.h"
#include "common/terrain/storeys.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// Ends the program for a Grid. Apart from it, since the message would keep the
/// compiler from inlining the reads, which a height takes four of.
[[noreturn]] void FailOutside(int j, int i, int rows, int columns);

/// 2D view of row-major cells, indexed [row, column]. Fails out of range.
template <typename T>
class Grid {
 public:
  Grid(T* cells, int rows, int columns)
      : cells_(cells), rows_(rows), columns_(columns) {}

  T& operator[](int j, int i) const {
    if (j < 0 || j >= rows_ || i < 0 || i >= columns_) [[unlikely]] {
      FailOutside(j, i, rows_, columns_);
    }
    return cells_[j * columns_ + i];
  }

 private:
  T* cells_;
  int rows_;
  int columns_;
};

/// Height of the tree model at scale 1. Meters.
constexpr float kTreeHeight = 5.0f;

struct Tree {
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  /// 1 is the usual size, a giant is up to 6.
  float scale = 1.0f;
  /// Index into the wild species of the land, then of the old wood, then of
  /// the groves at the seams, or -1.
  int wild = -1;
  /// Seed of the client's tree mesh.
  uint32_t seed = 0;
};

/// Seed of a tree that is planted there.
uint32_t TreeSeed(LocalPlace at);

struct Rock {
  float x = 0.0f;
  float z = 0.0f;
  /// Diameter in meters.
  float size = 1.0f;
  float yaw = 0.0f;
  /// Seed of the client's rock mesh.
  uint32_t seed = 0;
};

/// See Canyons in common/content/world.proto.
struct Canyons {
  struct Way {
    float half = 0.0f;
    std::vector<Place> through;
  };
  struct Court {
    Place middle;
    float radius = 0.0f;
    bool even = false;
    /// The yard of a fort, in place of the circle.
    std::optional<TurnedBox> yard;

    /// From its edge, negative inside.
    float Away(Place at) const;
  };
  float floor = 0.0f;
  float top = 0.0f;
  float cliff = 0.0f;
  float ragged = 0.0f;
  std::vector<Way> ways;
  std::vector<Court> courts;

  /// Meters to the closest of them, negative inside, without the noise of the
  /// walls.
  struct Away {
    float even = std::numeric_limits<float>::max();
    /// To a way or a court that isn't even.
    float ragged = std::numeric_limits<float>::max();
  };

  bool empty() const { return ways.empty() && courts.empty(); }
  Away From(LocalPlace at) const;
  /// The legs of the ways and the courts that are the closest to a place within
  /// `reach` of the middle. From() gives the same there.
  Canyons Near(LocalPlace middle, float reach) const;
};

/// See Lake in common/content/world.proto.
struct Lake {
  float across = 0.0f;
  float out = 0.0f;
  float beach = 0.0f;
  float bed = 0.0f;
  float dry = 0.0f;
  float ragged = 0.0f;
};

/// Center of the lake. The seed picks the direction.
LocalPlace LakeMiddle(uint32_t seed, const Lake& lake);

/// See OldWood in common/content/world.proto.
struct OldWood {
  float across = 0.0f;
  float out = 0.0f;
  float tall = 0.0f;
  float giants = 0.0f;
  /// Weights of the wild species. Empty uses the land's.
  std::vector<uint32_t> wild;
  /// Their heights at a scale of 1.
  std::vector<float> wild_heights;
};

/// See Town in common/content/world.proto.
struct Town {
  float radius = 0.0f;
  /// Radii in the north-east, south-east, south-west and north-west. Those of a
  /// round wall are 0.
  std::array<float, 4> corners{};
  float bulge = 0.0f;
  float bank_low = 0.0f;
  float bank_rise = 0.0f;
  float way_in = 0.0f;
  /// Collision of the wall inside and outside its center line. Meters.
  float wall_in = 0.0f;
  float wall_out = 0.0f;
  float wall_height = 0.0f;

  /// Meters from the middle to the wall toward a place, without the bulge.
  float Side(LocalPlace at) const;
  /// Meters across the wall per meter away from the middle there, (0, 1].
  float Square(LocalPlace at) const;
  /// Meters that the wall is farther out toward a place than at the gates.
  float Beyond(LocalPlace at) const { return Side(at) - radius; }
  /// Meters from the middle to the corners, with the bulge.
  float Farthest() const;

 private:
  struct At {
    float side = 0.0f;
    float square = 1.0f;
  };
  At Course(LocalPlace at) const;
};

/// See Rocks in common/content/world.proto.
struct RockScatter {
  /// Cell size of the scatter grid in meters. 0 disables rocks.
  float spacing = 0.0f;
  float out = 0.0f;
  float boulders_out = 0.0f;
  float chance = 0.0f;
  float steep = 0.0f;
  float high = 0.0f;
  float coast = 0.0f;
  float most = 0.0f;
  float boulders = 0.0f;
  float rocky_boulders = 0.0f;
};

/// See Relief in common/content/world.proto. Meters unless noted.
struct Relief {
  /// Base height, and amplitudes of the hill and peak noise.
  float height = 3.0f;
  float hills = 7.0f;
  float peaks = 60.0f;
  /// Wavelengths of the noise. Above 0.
  float hill_scale = 90.0f;
  float peak_scale = 140.0f;
  /// Where the coast starts, as a fraction of half the island's size.
  float coast_falls = 0.55f;
  float sea_floor = -12.0f;
  /// Base height of the terraces.
  float beach_top = 1.5f;
};

/// River or fjord. Meters.
struct Channel {
  /// Half width of the bed at the head and from 160 m on.
  float narrowest = 3.0f;
  float widest = 15.0f;
  /// Width of the banks. Above 0.
  float banks = 14.0f;
  /// Height of the bed, negative below the sea.
  float bed = -2.5f;
  /// Center line from the head. Empty for a fjord generated from the seed.
  std::vector<Place> route;
  /// Depth of the bed at the town's gates. 0 for no fords.
  float ford = 0.0f;
};

/// Waterfall. Meters.
struct Fall {
  /// Depth of the notch in the cliff.
  static constexpr float kNotch = 2.5f;

  /// Edge of the cliff. facing is in radians, clockwise from north.
  float x = 0.0f;
  float z = 0.0f;
  float facing = 0.0f;
  /// Height of the lip above the sea.
  float height = 0.0f;
  float width = 0.0f;
  /// Diameter of the pool.
  float pool = 0.0f;

  /// Extent of the hill behind the lip and to each side.
  float back() const;
  float side() const;
  /// Converts a position to distances in front of the lip and to its right.
  std::pair<float, float> Out(float px, float pz) const;
  /// Inverse of Out().
  std::pair<float, float> At(float out, float across) const;
};

/// A level place in a slope, dug where the fall of a floating island lands.
/// Meters.
///
/// ```
///   ___ land
///      \.
///       \ cut
///        \_~~~~~~~~~~~_ level
///          \__bed__/  `.  filled
///          |<-----  2 radius   `--.___ land
/// ```
struct Basin {
  float x = 0.0f;
  float z = 0.0f;
  /// Of the water.
  float radius = 0.0f;
  /// Height of the ground around the water.
  float level = 0.0f;
  /// Index into SkyIslands::streams().
  int stream = 0;
};

/// Collision shape of a building. A round one uses half_x as its radius.
struct Footprint {
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float yaw = 0.0f;
  bool round = false;
  /// The ground shows under what stands there.
  bool clear = false;
  /// Town gate the position is relative to, or -1 for the land's center.
  int way = -1;
  /// Above the highest ground under it. 0 for one that's closed at all heights.
  float top = 0.0f;
  /// Whether a body can stand on the top. It slides off others.
  bool carries = true;
  /// Clearance to a body's middle.
  float room = 0.3f;
  /// A HouseRoom has the walls, and the ground stays covered.
  bool hollow = false;
};

/// Flat-topped rock in a lake, the base of a castle. Meters.
struct Crag {
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float corner = 0.0f;
  /// Height above the sea. 0 for no crag.
  float top = 0.0f;
  /// Noise amplitude of the edge, and width of the cliff.
  float ragged = 0.0f;
  float cliff = 0.0f;
  /// Width of the surrounding water, and height of its bed.
  float lake = 0.0f;
  float bed = 0.0f;
  float shore = 0.0f;
};

/// See SkyIsland in common/content/world.proto. Meters unless noted.
struct SkyIsland {
  /// Over the edge of the island. facing is in turns, clockwise from north.
  struct Fall {
    float facing = 0.0f;
    float width = 0.0f;
  };

  float x = 0.0f;
  float z = 0.0f;
  /// Mean height of the top above the sea.
  float height = 0.0f;
  /// Length, and the width as a fraction of it.
  float across = 0.0f;
  float wide = 1.0f;
  /// Direction of the length. Turns, clockwise from north.
  float facing = 0.0f;
  /// From the top to the lowest tip.
  float deep = 0.0f;
  /// Noise amplitude of the outline, as a fraction of its radius.
  float ragged = 0.0f;
  float hills = 0.0f;
  /// Diameter of the level circle at the center.
  float open = 0.0f;
  /// Probability of a tree and of a rock per square of 4 m.
  float trees = 0.0f;
  float rocks = 0.0f;
  /// Amplitude of the vertical motion. Client-side.
  float bob = 0.0f;
  uint32_t seed = 0;
  std::vector<Fall> falls;

  /// Largest distance from the center to the edge.
  float reach() const { return 0.5f * across * (1.0f + ragged); }
};

/// Circle leveled to a height, blended into the terrain over `fade`. Meters.
struct Pad {
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  float height = 0.0f;
  float fade = 0.0f;
  /// Radius without trees.
  float open = 0.0f;
};

/// Ground under a landmark or a field, without trees and boulders.
struct LandmarkGround {
  float x = 0.0f;
  float z = 0.0f;
  float reach = 0.0f;
};

/// See Terminal in common/content/world.proto.
struct Terminal {
  /// Collision radius in meters.
  static constexpr float kReach = 0.5f;
  /// Upper bound of the drawn height.
  static constexpr float kTall = 2.6f;

  float x = 0.0f;
  float z = 0.0f;
};

/// Rules of the plane at Terrain::kSeaLevel. Speeds in m/s.
struct SwimRules {
  /// Depth of the soles of a floating body. Players swim where the ground is
  /// deeper. 0 keeps them on foot.
  float floats = 0.0f;
  /// Share of the pace at that depth, down from 1 at the shore.
  float pace = 1.0f;
  /// Vertical speeds with the input held, and without it.
  float dive = 0.0f;
  float rise = 0.0f;
  float buoyancy = 0.0f;
  /// Push away from the edge of the grid, as a share of the fastest swim. Grows
  /// from 0 at current_from meters inside the edge.
  float current = 0.0f;
  float current_from = 0.0f;
  /// Lava. Shares of the full health lost per second, afloat and dived.
  float burn = 0.0f;
  float burn_dived = 0.0f;
  /// Seconds of burning after leaving it.
  float burn_lasts = 0.0f;

  bool lava() const { return burn > 0.0f; }
};

/// See Jump in common/content/world.proto. Meters and seconds.
struct JumpRules {
  /// With the key held. 0 for no jumps.
  float height = 0.0f;
  float rising = 1.0f;
  float falling = 1.0f;
  float let_go = 1.0f;
  float fastest_fall = 0.0f;
  float steering = 0.0f;
  float coasting = 0.0f;
  float early = 0.0f;
  float late = 0.0f;
};

/// See Flight in common/content/world.proto.
struct FlightRules {
  /// Level over the sea. 0 for a land where wings don't carry.
  float ceiling = 0.0f;
  float steering = 0.0f;
  float coasting = 0.0f;
  float lifting = 0.0f;
  float clearance = 0.0f;
  float lift = 0.0f;
  float thins = 1.0f;
  float over_town = 0.0f;
  float town_slope = 1.0f;
  float wades = 0.0f;
  float settle = 0.0f;
  float rest = 0.0f;
};

/// See Dash in common/content/world.proto. Meters and seconds.
struct DashRules {
  /// 0 for no dashes.
  float distance = 0.0f;
  float lasts = 0.0f;
  float cooldown = 0.0f;
};

/// See Crossing in common/content/world.proto. Radius 0 for none. Meters.
struct Crossing {
  float x = 0.0f;
  float z = 0.0f;
  /// Radius of the area without monsters.
  float radius = 0.0f;
};

/// Generator parameters of a land. Filled by ShapeOf(). Meters unless noted.
/// The places are those of the land, and Terrain::shape() has them in the
/// world.
struct IslandShape {
  /// Water depth that monsters, NPCs and paths on land go into.
  float wading = 0.0f;
  SwimRules liquid;
  JumpRules jump;
  FlightRules flight;
  DashRules dash;
  float clearing = 0.0f;
  /// Radius of the clearing, blend width, and the fraction of hills it keeps.
  float clearing_fade = 24.0f;
  float clearing_flat = 0.15f;
  /// Noise amplitude of the coastline.
  float warp = 0.0f;
  /// Aspect ratio along the north-west to south-east diagonal.
  float stretch = 1.0f;
  float skerries = 0.0f;
  /// Height of the ridges.
  float ridges = 0.0f;
  Dunes dunes;
  /// Volcano. Position, height and crater radius. Height 0 for none.
  float cone_x = 0.0f;
  float cone_z = 0.0f;
  float cone = 0.0f;
  float crater = 0.0f;
  /// Height of a terrace. 0 for smooth slopes.
  float terraces = 0.0f;
  /// Radius of a ring of ridges. 0 for none.
  float ring = 0.0f;
  Lake lake;
  OldWood old_wood;
  Town town;
  TreeSizes trees;
  RockScatter rocks;
  Relief relief;
  std::vector<Channel> channels;
  std::vector<Fall> falls;
  std::vector<SkyIsland> sky_islands;
  Crag crag;
  Canyons canyons;
  std::vector<Pad> pads;
  Crossing crossing;
  /// Floors and walls above the ground, a plan for each structure. The castle's
  /// is the first if there's a crag.
  std::vector<StoreyPlan> storeys;
  /// Without the end heights and the piles.
  std::vector<Bridge> bridges;
  /// Without their level.
  std::vector<HouseRoom> rooms;
  std::vector<Footprint> buildings;
  std::vector<Terminal> terminals;
  std::vector<LandmarkGround> landmarks;
  /// Weights of the wild species. Empty for the default tree.
  std::vector<uint32_t> wild;
  /// Their heights at a scale of 1. kTreeHeight where missing.
  std::vector<float> wild_heights;
  /// Empty for a separate land.
  TileJoin join;
};

/// Distance to a route, and position along it from its first place.
std::pair<float, float> FromRoute(const std::vector<Place>& route, float x,
                                  float z);

class SkyIslands;
/// Height of the land before the bridges level it.
float NaturalHeight(uint32_t seed, const IslandShape& shape, LocalPlace at);

/// Height field and static collision of a land. Deterministic, which lets the
/// server and the clients generate it from the seed instead of sending it.
///
/// ```
///   corner() +-----------+     The land is generated around (0, 0) and then
///            |           |     moved, which gives it the same ground at each
///            |     o middle()  middle. All that a Terrain takes and returns
///            |           |     is in the world, but for LocalPlace.
///            +-----------+
/// ```
class Terrain {
 public:
  /// Meters. A cell is two triangles.
  static constexpr float kCell = 2.0f;

  static constexpr float kSeaLevel = 0.0f;

  /// Meters. Grid with at most one tree per square.
  static constexpr float kTreeSpacing = 4.0f;

  /// Collision radius of a trunk at scale 1. Meters. See TrunkReach().
  static constexpr float kTrunk = 0.5f;

  /// Diameter in meters above which a rock blocks movement.
  static constexpr float kBoulder = kBoulderSize;

  /// Clearance around buildings. Meters.
  static constexpr float kBuildingRoom = Footprint().room;

  /// Height difference that hits cross between storeys, in meters. More than
  /// the rise of a Dais, since the ground beside one is up to 0.3 m uneven.
  static constexpr float kLevel = 2.5f;

  /// Position::height below which a swimmer counts as under water. Meters.
  static constexpr float kUnder = 0.3f;

  /// Maximum difference of Position::height of a hit. Deeper divers are out of
  /// reach from the surface. Meters.
  static constexpr float kSunk = 1.0f;

  /// Flat square of 12 m, for tests.
  Terrain();

  /// Island of 512 m, with its (0, 0) at `middle` in the world, which is a
  /// whole number of cells from the world's. The join of a shape names the same
  /// middle.
  Terrain(uint32_t seed, const IslandShape& shape, Place middle = {});

  /// Tops of floating islands, on the same grid. See SkyIslands::ground().
  /// `out` is the signed distance to the edge at each corner, negative inside.
  /// Trees and rocks are at most one per square of kTreeSpacing. `streams` are
  /// in shape().channels. All three are around (0, 0) and move to `middle`.
  Terrain(uint32_t seed, std::vector<Channel> streams,
          std::vector<float> corners, std::vector<float> out,
          std::vector<Tree> trees, std::vector<Rock> rocks, Place middle);

  /// The land's (0, 0) in the world.
  Place middle() const { return middle_; }
  Place InWorld(LocalPlace at) const {
    return {.x = middle_.x + at.x, .z = middle_.z + at.z};
  }
  LocalPlace Local(float x, float z) const {
    return {.x = x - middle_.x, .z = z - middle_.z};
  }
  float FromMiddle(float x, float z) const {
    return std::hypot(x - middle_.x, z - middle_.z);
  }

  /// Interpolated on the triangles of the rendered mesh.
  float Height(float x, float z) const;

  /// On foot, in water up to the wading depth.
  bool Walkable(float x, float z) const;

  /// True for SkyIslands::ground().
  bool hovering() const { return !out_.empty(); }

  /// False past the edges of floating islands. Exact to the rendered triangles.
  bool HasGround(float x, float z) const {
    return out_.empty() || Between(out_, x, z) <= 0.0f;
  }

  /// Whether there can be ground between two corners of a rectangle. Exact to a
  /// cell of the grid.
  bool HasGroundIn(Place least, Place most) const;

  struct Heights {
    float lowest = 0.0f;
    float highest = 0.0f;
  };
  /// Of the ground between two corners of a rectangle. Exact to a cell of the
  /// grid, where there can be lower and higher ground outside.
  Heights HeightsIn(Place least, Place most) const;

  /// Meters to the edge of the nearest floating island at a grid corner,
  /// negative inside. Negative infinity on a land's ground.
  float OutAt(int i, int j) const {
    return out_.empty()
               ? -std::numeric_limits<float>::infinity()
               : Grid<const float>(out_.data(), cells_ + 1, cells_ + 1)[j, i];
  }

  /// nullptr without floating islands.
  const SkyIslands* sky() const { return sky_.get(); }
  /// Raises each of sky()'s islands by meters, for a client that draws them on
  /// the move. HeightUnder(), Under() and Top() follow it, here and in copies
  /// made after the first call. Movement needs a terrain without it.
  void set_drift(std::vector<float> lifts);

  /// Depth without a limit, for swimmers.
  static constexpr float kAnyDepth = std::numeric_limits<float>::infinity();

  /// Walkable() with another depth limit. `level` is the height of the soles,
  /// which decides what's in the way of a swimmer.
  bool Passable(float x, float z, float deepest, float level) const;

  /// Whether a player can swim there, afloat.
  bool Swimmable(float x, float z) const;

  /// nullptr if the land has the ground alone.
  const Storeys* storeys() const { return storeys_.get(); }

  /// A copy with the doorways open that need up to that many stages of a
  /// dungeon, see Doorway::after. They're shut at first.
  Terrain Opened(int stages) const;

  /// The castle's part of storeys(), or nullptr.
  const Storeys::Site* castle() const {
    return shape_.crag.top > 0.0f && storeys_ != nullptr
               ? &storeys_->sites().front()
               : nullptr;
  }

  /// One for each fall of a floating island that lands on dry, open ground.
  const std::vector<Basin>& basins() const { return basins_; }

  /// Resolved bridges. Their plans follow those of the shape in storeys().
  const std::vector<Bridge>& bridges() const { return bridges_; }

  /// The rooms of the houses with a door, with their level.
  const std::vector<HouseRoom>& rooms() const { return rooms_; }

  /// Index into rooms() of the one that holds a position, with the walls moved
  /// out by `grow`, or -1.
  int RoomWith(float x, float z, float grow = 0.0f) const;

  /// Height of the storey's floor, or of the ground if it has none there.
  float Height(Position at) const;

  /// Resting height of the soles, on the storey or afloat, and Level() with
  /// Position::height added.
  ///
  /// ```
  ///   bank                       height   Level()
  ///  ------+
  ///         \  wading        ~~~~~~~~~~~~~~~~~~~~~~ kSeaLevel
  ///          \_______                0   -floats, afloat, Rest()
  ///                  \          -0.90   dived
  ///                   \_______________   Height(), the lowest Level()
  /// ```
  float Rest(Position at) const;
  float Level(Position at) const { return Rest(at) + at.height.metres(); }

  /// Meters from the surface down to the soles. 0 when dry.
  float Depth(Position at) const;

  /// Too deep to stand. False on a floor above the water.
  bool Swims(Position at) const;

  /// Swims with the head under the surface.
  bool Dives(Position at) const {
    return at.height.metres() < -kUnder && Swims(at);
  }

  /// `at` with a diver no deeper than the bed.
  Position Clamped(Position at) const;

  /// Vertical room at a place for a body in the air with its soles at `level`,
  /// or nullopt where it can't be. It opens above places to stand or swim, and
  /// above the tops of low solids.
  std::optional<Room> RoomAt(int storey, Coordinate x, Coordinate z,
                             float level) const;

  /// Whether the soles are above the floor, in the air or on top of a solid.
  static bool Aloft(Position at) { return at.height > Coordinate(); }

  /// `at` with the soles down on the floor. A dive stays.
  static Position Grounded(Position at) {
    at.height = std::min(at.height, Coordinate());
    return at;
  }

  /// Meters above the floor, or above the solid under a body, that melee
  /// reaches.
  static constexpr float kOverhead = 2.0f;

  /// `at` at the height that melee counts. 0 up to kOverhead, which ignores
  /// jumps, then the meters above it.
  Position Within(Position at) const;

  /// Meters from a place over a boulder to its edge, which is as near as a body
  /// on foot gets. 0 elsewhere.
  float Inset(Position at) const;

  bool Walkable(Position at) const;

  /// `at` if walkable, else the ground, else the lowest walkable floor.
  std::optional<Position> Standing(Position at) const;

  /// `at` afloat where only a swimmer can be, on top of the solid under it,
  /// else Standing().
  std::optional<Position> Placed(Position at) const;

  /// Storey at the end of a step, or nullopt if blocked. Without `deepest`, up
  /// to the wading depth.
  std::optional<int> Step(Position from, Coordinate x, Coordinate z) const {
    return Step(from, x, z, shape_.wading);
  }
  std::optional<int> Step(Position from, Coordinate x, Coordinate z,
                          float deepest) const;

  /// Highest surface at or below y, with a tolerance of one step. Includes the
  /// tops of floating islands.
  float HeightUnder(float x, float y, float z) const;
  Position Under(float x, float y, float z) const;

  /// Height of the ground or of the highest roof or floor, for rain and what
  /// lies in the open. See Storeys::Top() for `from`.
  float Top(float x, float z, float from) const;

  /// Whether the position is on the top of a floating island.
  bool OnSkyIsland(Position at) const;

  /// Walkable() without the town wall.
  bool GroundFree(float x, float z) const;

  /// False in the four gates.
  bool InTheWall(float x, float z) const;
  float wall_height() const { return shape_.town.wall_height; }

  /// Lowest level of a flyer at x, z over and around the town. -infinity
  /// elsewhere.
  float LowestFlight(float x, float z) const;

  bool InTown(float x, float z) const;
  /// Meters to the edge of the closest road over a neck, negative on it.
  /// Infinity for a separate land.
  float FromNeckRoads(float x, float z) const {
    return FromJoinRoads(shape_.join, {.x = x, .z = z});
  }
  bool AtCrossing(float x, float z) const {
    const Crossing& crossing = shape_.crossing;
    return std::hypot(x - crossing.x, z - crossing.z) < crossing.radius;
  }
  /// In the town or at the crossing, which monsters stay out of.
  bool Guarded(float x, float z) const {
    return InTown(x, z) || AtCrossing(x, z);
  }
  /// Mean radius of the town wall. 0 for no town.
  float town() const { return shape_.town.radius; }
  /// Radius of the wall in the direction of x, z. 0 for no town.
  float TownEdge(float x, float z) const;

  /// Center of a gate in the wall. 0 is north, then clockwise.
  Place WayIn(int way) const;
  /// On TownEdge(), in radians from the east to the south.
  Place WallAt(float angle) const;

  /// In the world, including those defined relative to a gate.
  const std::vector<Footprint>& footprints() const { return footprints_; }

  /// Meters to the crag's edge, negative on top. Infinity without a crag.
  float FromCrag(float x, float z) const;

  /// Meters into the rock beside the canyons, negative on their floor and
  /// without canyons.
  float FromCanyons(float x, float z) const;

  /// On a cliff of the crag, on the rock around the canyons or on a dyke.
  bool OnTheCliff(float x, float z) const;
  /// On the black rock along a seam, which flyers can cross. See Dyke.
  bool OnADyke(float x, float z) const;
  /// Includes the rooms of houses.
  bool InABuilding(float x, float z) const;
  bool AtATerminal(float x, float z) const {
    return TerminalAt(x, z) != nullptr;
  }

  const std::vector<Tree>& trees() const { return trees_; }

  static float TrunkReach(const Tree& tree);

  /// Meters from the bark of the nearest tree, or `far` if there's none nearer.
  float FromTrunks(float x, float z, float far) const;

  /// Meters from the foot to the tip.
  float TreeHeight(const Tree& tree) const;

  /// Boulders by descending size, then the stones around them.
  const std::vector<Rock>& rocks() const { return rocks_; }

  /// Collision radius. Smaller than half the size, since the sides slope.
  static float RockReach(const Rock& rock);

  /// Top by index into rocks(). At an infinite height for those below
  /// kBoulderSize.
  const RockTop& RockTopAt(int index) const { return rock_tops_[index]; }

  /// Lowest ground round a rock's foot, which keeps it from floating.
  float RockFoot(const Rock& rock) const;

  /// Slope of the ground across a rock, up along x and z. A rock on a slope
  /// above kLeaning leans with it.
  static constexpr float kLeaning = 1.0f;
  Place RockSlope(const Rock& rock) const;

  /// Height at a grid corner. i and j are in [0, cells()].
  float Corner(int i, int j) const {
    return Grid<const float>(corners_.data(), cells_ + 1, cells_ + 1)[j, i];
  }

  uint32_t seed() const { return seed_; }

  const IslandShape& shape() const { return shape_; }

  /// Cells per side.
  int cells() const { return cells_; }

  float half_size() const { return cells_ * kCell / 2.0f; }

  /// Northwest corner of the grid.
  Place corner() const {
    return {.x = middle_.x - half_size(), .z = middle_.z - half_size()};
  }
  /// Of the grid corner that Corner() has the height of.
  Place CornerAt(int i, int j) const {
    const Place from = corner();
    return {.x = from.x + i * kCell, .z = from.z + j * kCell};
  }

  /// Half extent of the walkable area around the middle, which keeps players on
  /// the grid. A tile is open up to its seams, see WorldGround.
  float edge() const { return half_size() - 0.5f; }

 private:
  /// Interpolates a value per corner on the triangles of the rendered mesh.
  float Between(const std::vector<float>& corners, float x, float z) const;
  /// Columns and rows of the grid's corners, the last ones included.
  struct Patch {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
  };
  /// The cells that a rectangle touches.
  Patch PatchOf(Place least, Place most) const;
  /// Top of the island at x, z under set_drift(), if it's `from` or lower.
  std::optional<float> DriftingTop(float x, float z, float from) const;
  /// Before all that stands on the ground.
  void DigBasins();
  bool InABasin(float x, float z) const;
  /// Moves what has been generated around (0, 0), but for the storeys.
  void MoveTo(Place middle);
  /// Levels the ground at both ends of a bridge and sets its heights.
  void Resolve(Bridge& bridge);
  /// Gives the edges that touch another tile their height to the bit, which the
  /// bridges round.
  void Sew();
  void Plant();
  void IndexBoulders();
  bool InATree(float x, float z) const { return TreeAt(x, z) != nullptr; }
  const Tree* TreeAt(float x, float z) const;
  const Terminal* TerminalAt(float x, float z) const;
  /// Passable() without the town wall. `ground` is Height(x, z).
  bool Free(float x, float z, float ground, float deepest, float level) const;
  /// Free() without the structures.
  bool Clear(float x, float z, float ground, float deepest) const;
  /// Runs after Plant(), since rocks avoid trees.
  void Scatter();
  bool OnABoulder(float x, float z) const { return BoulderAt(x, z) != nullptr; }
  const Rock* BoulderAt(float x, float z) const;
  void IndexFootprints();
  void IndexCanyons();
  bool OnAFootprint(float x, float z, bool hollow) const;
  /// Within meters of a seam. A trunk over it would be in the way on one of its
  /// sides.
  bool BySeam(float z, float within) const;
  bool OnTheGrid(float x, float z) const {
    const LocalPlace at = Local(x, z);
    return std::abs(at.x) <= edge() &&
           (std::abs(at.z) <= edge() || BySeam(z, half_size() - edge()));
  }
  /// OnTheCliff() without the dykes.
  bool OnACrag(float x, float z) const;

  /// Unit vector down the face of the crag.
  std::pair<float, float> OffTheCrag(float x, float z) const;
  bool NearATrunk(float x, float z, float room) const;
  /// Puts the tops of the solids at x, z into the room. False if one of them is
  /// in the way at that level.
  bool Carry(float x, float z, float level, Room& room) const;

  uint32_t seed_ = 0;
  Place middle_;
  IslandShape shape_;
  // As they were given, for the noise of their edges.
  Crag local_crag_;
  Canyons local_canyons_;
  // By square, the parts of them that are the closest there.
  std::vector<Canyons> canyons_near_;
  int canyon_squares_ = 0;
  std::vector<Basin> basins_;
  std::vector<Bridge> bridges_;
  std::vector<HouseRoom> rooms_;
  // Shared by copies of the terrain.
  std::shared_ptr<const Storeys> storeys_;
  /// Center and radius of the old wood. Radius 0 for none.
  LocalPlace wood_;
  float wood_reach_ = 0.0f;
  int cells_ = 0;
  std::vector<float> corners_;
  // Signed distances to the edge of a floating island, or empty.
  std::vector<float> out_;
  std::shared_ptr<const SkyIslands> sky_;
  std::shared_ptr<std::vector<float>> drift_;
  std::vector<Tree> trees_;
  // Tree index by square, or -1.
  std::vector<int> tree_in_;
  int tree_squares_ = 0;
  std::vector<Footprint> footprints_;
  // Levels of their tops. Infinity for one that's closed at all heights.
  std::vector<float> tops_;
  // Least and most of TownEdge().
  float town_nearest_ = 0.0f;
  float town_farthest_ = 0.0f;
  // Highest top in the town.
  float town_top_ = 0.0f;
  // By index into footprints_, with their clearance.
  BoxGrid footprints_in_;
  std::vector<Rock> rocks_;
  // Tops of the boulders as levels, with their slopes along the land's axes.
  std::vector<RockTop> rock_tops_;
  // Boulder index by square, or -1.
  std::vector<int> boulder_in_;
  int rock_squares_ = 0;
};

/// For the belts of colors, grass and plants. Floating islands are in the grass
/// belt at all heights.
inline float BeltHeight(const Terrain& terrain, float height) {
  constexpr float kGrassy = 4.0f;
  return terrain.hovering() ? kGrassy : height;
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TERRAIN_H_
