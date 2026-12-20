#ifndef NANOMMO_COMMON_TERRAIN_TERRAIN_H_
#define NANOMMO_COMMON_TERRAIN_TERRAIN_H_

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "absl/log/check.h"

#include "common/terrain/coordinate.h"

namespace nanommo {

/// A grid in one array, row after row, with grid[j, i] the i-th of row j,
/// viewing the array like a span. An index outside its row or column stops the
/// program, as a column past a row's end lands in the next row.
template <typename T>
class Grid {
 public:
  Grid(T* cells, int rows, int columns)
      : cells_(cells), rows_(rows), columns_(columns) {}

  T& operator[](int j, int i) const {
    CHECK(j >= 0 && j < rows_ && i >= 0 && i < columns_)
        << "grid[" << j << ", " << i << "] is outside its " << rows_
        << " rows of " << columns_;
    return cells_[j * columns_ + i];
  }

 private:
  T* cells_;
  int rows_;
  int columns_;
};

/// In metres from the middle of a land, as the land's data has its places.
/// A unit stands at a Position, in whole millimetres.
struct Place {
  float x = 0.0f;
  float z = 0.0f;
};

/// The place to the nearest millimetre.
constexpr Position PositionOf(Place place) {
  return {.x = place.x, .z = place.z};
}

/// The position in metres, for the terrain's heights, paths and towns.
constexpr Place PlaceOf(Position at) {
  return {.x = at.x.metres(), .z = at.z.metres()};
}

/// How tall a broad-leaved tree of the usual size is, in metres, before each
/// tree's own scale.
constexpr float kTreeHeight = 5.0f;

struct Tree {
  float x = 0.0f;
  float z = 0.0f;
  /// In radians, around the vertical.
  float yaw = 0.0f;
  /// How much taller or shorter it is than a tree of the usual size, which
  /// most are within half of, a few tall ones two times, and giants four to
  /// six times.
  float scale = 1.0f;
  /// Which of the land's wild species it is, by its place in the land's
  /// list followed by its old wood's, or -1 for the first broad-leaved tree,
  /// in a land without a list.
  int wild = -1;
};

/// A rock or a boulder lying on the ground, which the client grows from its
/// seed.
struct Rock {
  float x = 0.0f;
  float z = 0.0f;
  /// In metres across, from a stone a quarter of a metre wide to a boulder of
  /// four.
  float size = 1.0f;
  /// In radians, around the vertical.
  float yaw = 0.0f;
  /// Which rock grows there, the same on each machine.
  uint32_t seed = 0;
};

/// A size that a die rolls, from `smallest` up to `smallest + spread`.
struct Size {
  float smallest = 0.0f;
  float spread = 0.0f;
};

/// A lake out from the middle, at an angle the seed picks, deep in its
/// middle, in place of the puddles that low ground near the middle would hold.
struct Lake {
  /// About how many metres across, or 0 for none.
  float across = 0.0f;
  /// How far its middle is from the land's middle, in metres.
  float out = 0.0f;
  /// The heights of its beach and its bed, in metres.
  float beach = 0.0f;
  float bed = 0.0f;
  /// The height that low ground near the middle is lifted to, as grass.
  float dry = 0.0f;
};

/// An old wood across the middle from the lake, where trees grow tall and
/// into giants, while elsewhere they grow to a common size.
struct OldWood {
  /// About how many metres across, or 0 for tall trees and giants anywhere.
  float across = 0.0f;
  /// How far its middle is from the land's middle, in metres.
  float out = 0.0f;
  /// The shares of its trees that grow tall and into giants.
  float tall = 0.0f;
  float giants = 0.0f;
  /// The weights of the species that grow wild in it, in place of the
  /// land's, or none for the land's.
  std::vector<uint32_t> wild;
};

/// A town round the middle, which monsters keep out of.
struct Town {
  /// How far its wall is from the middle, in metres, or 0 for none.
  float radius = 0.0f;
  /// How much the wall bulges out and dips in, as a share of the radius.
  float bulge = 0.0f;
  /// How tall the bank under the wall is where noise is low, in metres, and
  /// about how much taller it grows where noise is high.
  float bank_low = 0.0f;
  float bank_rise = 0.0f;
  /// How wide each of the four ways in at the quarters is, in metres.
  float way_in = 0.0f;
  /// How far in from its line and out past it the wall stands in the way of
  /// players, in metres, or 0 for a town without a wall.
  float wall_in = 0.0f;
  float wall_out = 0.0f;
};

/// How big trees grow, as shares of a tree of the usual size.
struct TreeSizes {
  /// The shares of the trees that grow tall, and into giants.
  float tall = 0.0f;
  float giants = 0.0f;
  Size size;
  Size tall_size;
  /// A tree at least the giants' smallest keeps room round its trunk.
  Size giant_size;
  /// The heights in metres trees grow between, above the beach and below the
  /// rock.
  float lowest = 1.0f;
  float highest = 11.0f;
};

/// How rocks and boulders lie, on a grid of squares, at most one in each.
struct RockScatter {
  /// How wide each square is, in metres, or 0 for no rocks.
  float spacing = 0.0f;
  /// In metres past the clearing's edge, or a town's wall, where the first
  /// rocks lie, and where the first boulders do.
  float out = 0.0f;
  float boulders_out = 0.0f;
  /// The chance of a rock in a square, more where the ground is steep, high
  /// or by the sea, up to `most`.
  float chance = 0.0f;
  float steep = 0.0f;
  float high = 0.0f;
  float coast = 0.0f;
  float most = 0.0f;
  /// The share of rocks that are boulders, more where the ground is steep or
  /// high.
  float boulders = 0.0f;
  float rocky_boulders = 0.0f;
};

/// How the land rises and falls, in metres unless said.
struct Relief {
  /// The land's base height, how far the hills' noise lifts and sinks it, and
  /// how high the squared noise of the peaks lifts it.
  float height = 3.0f;
  float hills = 7.0f;
  float peaks = 60.0f;
  /// The size of a hill and of a mountain in the noise, above 0.
  float hill_scale = 90.0f;
  float peak_scale = 140.0f;
  /// How far out, as a share of half the island, the land starts sinking
  /// into the sea, over the next 0.4.
  float coast_falls = 0.55f;
  /// What the coast, the skerries, the volcano's foot and the causeway's
  /// sides fall to.
  float sea_floor = -12.0f;
  /// The top of the beach, where the lowest terrace starts.
  float beach_top = 1.5f;
};

/// The causeway out to the islet, whose flat top is this wide and high in
/// metres, falling to the sea floor over 8 m each side.
struct Causeway {
  float width = 6.0f;
  float height = 1.2f;
};

/// A channel of sea cut through the island, a fjord or a river, in metres.
struct Channel {
  /// How far the bed reaches either side of the middle at the head, and
  /// 160 m along from there.
  float narrowest = 3.0f;
  float widest = 15.0f;
  /// How far past the bed the banks take to rise to the land, above 0.
  float banks = 14.0f;
  /// The height of the bed, below the sea.
  float bed = -2.5f;
  /// The line it follows from its head, the first place, or none for a fjord
  /// the seed winds in from the coast to 70 m from the middle.
  std::vector<Place> route;
  /// The depth the bed rises to where the town's four ways, continued out,
  /// cross it, or 0 for no fords.
  float ford = 0.0f;
};

/// A waterfall, off the cliff of a hill with a flat top into a pool at its
/// foot, which the sea fills, in metres.
struct Fall {
  /// In metres, how far back into the cliff the notch the stream falls down
  /// is cut, behind where its lip stands.
  static constexpr float kNotch = 2.5f;

  /// Where the middle of its cliff's edge is, and the way it falls, in
  /// radians clockwise from north.
  float x = 0.0f;
  float z = 0.0f;
  float facing = 0.0f;
  /// How high its lip is over the sea.
  float height = 0.0f;
  /// How wide the falling stream is.
  float width = 0.0f;
  /// How far across its pool is, from the foot of the cliff out.
  float pool = 0.0f;

  /// How far back its hill's flat top goes from the lip, and how far it
  /// reaches either side of the stream's middle.
  float back() const;
  float side() const;
  /// How far a place is out in front of its lip, below 0 behind it, and
  /// across to the right of its middle, looking out.
  std::pair<float, float> Out(float px, float pz) const;
  /// Where a place out in front of its lip and across from its middle is.
  std::pair<float, float> At(float out, float across) const;
};

/// The ground a building stands on, which players and monsters walk round:
/// a rectangle reaching `half_x` either side of its middle across its front
/// and `half_z` to its front and back, its front facing `yaw` radians
/// clockwise from north, or a circle of radius `half_x` when `round`.
struct Footprint {
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float yaw = 0.0f;
  bool round = false;
  /// One of the town's ways in, from 0 for the north one clockwise to 3 for
  /// the west, where its wall crosses the way, with `x` across the way and
  /// `z` out from the wall, or -1 for a place from the land's middle.
  int way = -1;
};

/// What sets one land's island apart from another's, past the middle, where
/// players start, which each keeps as it is, and what grows and lies on it.
/// The content's world file fills it in for each land (ShapeOf). The defaults
/// make a round island, bare of trees that grow tall and of rocks.
struct IslandShape {
  /// How deep into the sea players can wade, in metres.
  float wading = 0.0f;
  /// How far the treeless middle goes, in metres.
  float clearing = 0.0f;
  /// How far, in metres, the gentle middle takes to give way to the land's
  /// own slopes, from 4 m inside the clearing, and the share of the hills'
  /// height the middle keeps.
  float clearing_fade = 24.0f;
  float clearing_flat = 0.15f;
  /// How far across the islet off the south-east shore is, in metres, at the
  /// end of a causeway, or 0 for none.
  float islet = 0.0f;
  /// The causeway out to the islet.
  Causeway causeway;
  /// How far, in metres, noise pushes the coast in and out, into bays and
  /// headlands.
  float warp = 0.0f;
  /// How much longer the island is from north-west to south-east than across,
  /// where 1 is round.
  float stretch = 1.0f;
  /// How many metres of rock off the coast rise into skerries and islets.
  float skerries = 0.0f;
  /// How high, in metres, sharp ridges stand over the hills.
  float ridges = 0.0f;
  /// A volcano, where it stands, how high it is, and how wide its crater,
  /// whose floor is under the sea, or a height of 0 for none.
  float cone_x = 0.0f;
  float cone_z = 0.0f;
  float cone = 0.0f;
  float crater = 0.0f;
  /// The ground in level steps this many metres high, or 0 for slopes.
  float terraces = 0.0f;
  /// A ridge in a ring this far from the middle, in metres, like an
  /// amphitheatre's, broken by gaps to walk through, or 0 for none.
  float ring = 0.0f;
  Lake lake;
  OldWood old_wood;
  Town town;
  TreeSizes trees;
  RockScatter rocks;
  /// How the land rises and falls, apart from what the parts above add.
  Relief relief;
  /// Fjords and rivers.
  std::vector<Channel> channels;
  /// Waterfalls, of the land's own sea.
  std::vector<Fall> falls;
  /// The ground the town's buildings stand on.
  std::vector<Footprint> buildings;
  /// The weights of the species that grow wild on the island, which a tree
  /// rolls its own die for, or none for broad-leaved trees alone.
  std::vector<uint32_t> wild;
};

/// The ground everyone walks on. The server and the clients each make it
/// from the same seed, so only the seed goes over the network.
class Terrain {
 public:
  /// In metres. Each cell of the grid is two triangles.
  static constexpr float kCell = 2.0f;

  static constexpr float kSeaLevel = 0.0f;

  /// The trees grow on a grid of squares this size, at most one in each.
  static constexpr float kTreeSpacing = 4.0f;

  /// How close to the middle of a trunk a player can stand, for a tree up to
  /// 1.4 times as tall as one of the usual size, and further for a taller
  /// tree's thicker trunk (TrunkReach).
  static constexpr float kTrunk = 0.5f;

  /// Rocks at least this many metres across stand in a player's way, while
  /// smaller ones can be stepped over.
  static constexpr float kBoulder = 1.2f;

  /// How close to a building's walls a player can stand, in metres.
  static constexpr float kBuildingRoom = 0.3f;

  /// The board we had: flat, twelve metres across, for the tests.
  Terrain();

  /// An island 512 m across, of the shape, with its trees and rocks, the same
  /// on each machine for the same seed and shape.
  Terrain(uint32_t seed, const IslandShape& shape);

  /// On the triangles between the grid's corners, as the client draws them.
  float Height(float x, float z) const;

  /// Whether a player can stand there, which is on the grid, out of the sea,
  /// and outside the trees' trunks, the boulders, the buildings and the
  /// town's wall.
  bool Walkable(float x, float z) const;

  /// Whether the ground is free there, as for Walkable, leaving the town's
  /// wall out of it, which is what the wall stands on.
  bool GroundFree(float x, float z) const;

  /// Whether the town's wall stands in the way there, which leaves its four
  /// ways in open.
  bool InTheWall(float x, float z) const;

  /// Whether the place is inside the land's town, which monsters keep out of.
  bool InTown(float x, float z) const {
    return town() > 0.0f && std::hypot(x, z) < TownEdge(x, z);
  }
  /// How far the town's wall is from the middle, before its bulges, or 0 for
  /// a land without a town.
  float town() const { return shape_.town.radius; }
  /// How far the town's wall is from the middle, out the way to x, z, which
  /// bulges and dips about the town's size, or 0 for a land without a town.
  float TownEdge(float x, float z) const;

  /// Where the town's wall crosses one of its ways in, from 0 for the north
  /// one clockwise to 3 for the west, on the ground.
  Place WayIn(int way) const;

  /// The ground the town's buildings stand on, each from the land's middle,
  /// those at a way in placed where the wall crosses it.
  const std::vector<Footprint>& footprints() const { return footprints_; }

  /// Whether a building stands on the place, or within a body's 0.3 m of it.
  bool InABuilding(float x, float z) const;

  const std::vector<Tree>& trees() const { return trees_; }

  /// How close to the middle of the tree's trunk a player can stand.
  static float TrunkReach(const Tree& tree);

  /// The rocks and boulders, from the biggest down, and the stones beside the
  /// boulders after them.
  const std::vector<Rock>& rocks() const { return rocks_; }

  /// How close to the middle of a boulder a player can stand, a little inside
  /// its widest reach, as its sides slope in towards the ground.
  static float RockReach(const Rock& rock);

  /// The height at a corner of the grid, from 0 to cells() along each side.
  float Corner(int i, int j) const {
    return Grid<const float>(corners_.data(), cells_ + 1, cells_ + 1)[j, i];
  }

  uint32_t seed() const { return seed_; }

  /// What it was made from.
  const IslandShape& shape() const { return shape_; }

  /// Along each side.
  int cells() const { return cells_; }

  /// From the middle to each side of the grid.
  float half_size() const { return cells_ * kCell / 2.0f; }

  /// Half a metre short of each side, so that players stay on the grid.
  float edge() const { return half_size() - 0.5f; }

 private:
  void Plant();
  bool InATree(float x, float z) const;
  /// Lays the rocks after the trees, which they keep clear of, from dice of
  /// their own, which leave the ground and the trees as they were.
  void Scatter();
  bool OnABoulder(float x, float z) const;
  /// Whether a trunk is closer to the place than `room` metres past its reach.
  bool NearATrunk(float x, float z, float room) const;

  uint32_t seed_ = 0;
  IslandShape shape_;
  /// The old wood's middle and how far it reaches, with no reach for none.
  float wood_x_ = 0.0f;
  float wood_z_ = 0.0f;
  float wood_reach_ = 0.0f;
  int cells_ = 0;
  std::vector<float> corners_;
  std::vector<Tree> trees_;
  // For each square of the trees' grid, the tree in it, or -1.
  std::vector<int> tree_in_;
  int tree_squares_ = 0;
  std::vector<Footprint> footprints_;
  // How far from the middle along x or z the furthest footprint reaches.
  float footprints_reach_ = 0.0f;
  std::vector<Rock> rocks_;
  // For each square of the rocks' grid, the boulder whose middle is in it,
  // or -1, for the boulders alone, as the smaller rocks block nobody.
  std::vector<int> boulder_in_;
  int rock_squares_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TERRAIN_H_
