#ifndef NANOMMO_COMMON_TERRAIN_TERRAIN_H_
#define NANOMMO_COMMON_TERRAIN_TERRAIN_H_

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "absl/log/check.h"

#include "common/terrain/coordinate.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// grid[j, i] is the i-th cell of row j, and stops the program out of range.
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

/// In meters, for a trunk of the usual size. TrunkReach() has the others.
struct Place {
  float x = 0.0f;
  float z = 0.0f;
};

/// To the nearest millimeter.
constexpr Position PositionOf(Place place) {
  return {.x = place.x, .z = place.z};
}

constexpr Place PlaceOf(Position at) {
  return {.x = at.x.metres(), .z = at.z.metres()};
}

/// In meters, before the tree's own scale.
constexpr float kTreeHeight = 5.0f;

struct Tree {
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  /// A share of the usual size, up to six for a giant.
  float scale = 1.0f;
  /// Its place in the land's wild species, and then its old wood's, or -1.
  int wild = -1;
};

struct Rock {
  float x = 0.0f;
  float z = 0.0f;
  /// In meters across.
  float size = 1.0f;
  float yaw = 0.0f;
  /// What the client grows the rock from.
  uint32_t seed = 0;
};

struct Size {
  float smallest = 0.0f;
  float spread = 0.0f;
};

/// As world.proto's Lake.
struct Lake {
  float across = 0.0f;
  float out = 0.0f;
  float beach = 0.0f;
  float bed = 0.0f;
  float dry = 0.0f;
};

/// Its x and z, at the angle the world's seed picks.
std::pair<float, float> LakeMiddle(uint32_t seed, const Lake& lake);

/// As world.proto's OldWood.
struct OldWood {
  float across = 0.0f;
  float out = 0.0f;
  float tall = 0.0f;
  float giants = 0.0f;
  /// The weights of its species, or none for the land's.
  std::vector<uint32_t> wild;
};

/// As world.proto's Town.
struct Town {
  float radius = 0.0f;
  float bulge = 0.0f;
  float bank_low = 0.0f;
  float bank_rise = 0.0f;
  float way_in = 0.0f;
  /// In meters, how far in and out of its line the wall blocks players.
  float wall_in = 0.0f;
  float wall_out = 0.0f;
  float wall_height = 0.0f;
};

/// As world.proto's Trees.
struct TreeSizes {
  float tall = 0.0f;
  float giants = 0.0f;
  Size size;
  Size tall_size;
  Size giant_size;
  float lowest = 1.0f;
  float highest = 11.0f;
};

/// As world.proto's Rocks.
struct RockScatter {
  /// 0 for no rocks.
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

/// In meters unless said.
struct Relief {
  /// The base height, and how far the noise of hills and peaks moves it.
  float height = 3.0f;
  float hills = 7.0f;
  float peaks = 60.0f;
  /// The size of a hill and of a mountain in the noise, above 0.
  float hill_scale = 90.0f;
  float peak_scale = 140.0f;
  /// Where the land starts sinking, as a share of half the island.
  float coast_falls = 0.55f;
  float sea_floor = -12.0f;
  /// The lowest terrace starts here.
  float beach_top = 1.5f;
};

/// In meters.
struct Causeway {
  float width = 6.0f;
  float height = 1.2f;
};

/// A fjord or a river, in meters.
struct Channel {
  /// Half the bed's width, at the head and 160 m along.
  float narrowest = 3.0f;
  float widest = 15.0f;
  /// Above 0.
  float banks = 14.0f;
  /// Below the sea.
  float bed = -2.5f;
  /// From its head, or none for a fjord that the seed winds in from the coast.
  std::vector<Place> route;
  /// The bed's depth where the town's ways cross it, or 0 for no fords.
  float ford = 0.0f;
};

/// In meters.
struct Fall {
  /// How far the notch is cut back into the cliff.
  static constexpr float kNotch = 2.5f;

  /// The cliff's edge, with the way it falls in radians clockwise from north.
  float x = 0.0f;
  float z = 0.0f;
  float facing = 0.0f;
  /// The lip's height over the sea.
  float height = 0.0f;
  float width = 0.0f;
  /// From the foot of the cliff out.
  float pool = 0.0f;

  /// How far the hill's flat top goes back, and to each side.
  float back() const;
  float side() const;
  /// How far a place is out in front of the lip and to the right of its middle.
  std::pair<float, float> Out(float px, float pz) const;
  /// The place at that distance out and across.
  std::pair<float, float> At(float out, float across) const;
};

/// What a building blocks. A round one's radius is `half_x`.
struct Footprint {
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float yaw = 0.0f;
  bool round = false;
  /// The way in that x and z are from, or -1 for the land's middle.
  int way = -1;
};

/// A flat-topped rock in a lake, for a castle, in meters.
struct Crag {
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float corner = 0.0f;
  /// Over the sea, or 0 for no crag.
  float top = 0.0f;
  /// How far noise pushes its edge out, and how far out its foot is.
  float ragged = 0.0f;
  float cliff = 0.0f;
  /// How wide the water round it is, and its bed under the sea.
  float lake = 0.0f;
  float bed = 0.0f;
  float shore = 0.0f;
};

/// Ground leveled at a height, which fades back into the land, in meters.
struct Pad {
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  float height = 0.0f;
  float fade = 0.0f;
  /// How far from it the trees start.
  float open = 0.0f;
};

/// What makes a land's island its own, in meters. ShapeOf() fills it in.
struct IslandShape {
  float wading = 0.0f;
  float clearing = 0.0f;
  /// The fade starts 4 m inside, and `flat` is the share of the hills it keeps.
  float clearing_fade = 24.0f;
  float clearing_flat = 0.15f;
  /// 0 for none.
  float islet = 0.0f;
  Causeway causeway;
  /// How far noise pushes the coast in and out.
  float warp = 0.0f;
  /// Its length from north-west to south-east over its width.
  float stretch = 1.0f;
  float skerries = 0.0f;
  /// Over the hills.
  float ridges = 0.0f;
  /// A cone of 0 for none.
  float cone_x = 0.0f;
  float cone_z = 0.0f;
  float cone = 0.0f;
  float crater = 0.0f;
  /// The height of a step, or 0 for slopes.
  float terraces = 0.0f;
  /// The radius of a ring of ridges with gaps, or 0 for none.
  float ring = 0.0f;
  Lake lake;
  OldWood old_wood;
  Town town;
  TreeSizes trees;
  RockScatter rocks;
  Relief relief;
  std::vector<Channel> channels;
  std::vector<Fall> falls;
  Crag crag;
  std::vector<Pad> pads;
  /// A castle's floors and walls, or none.
  std::shared_ptr<const Storeys> storeys;
  std::vector<Footprint> buildings;
  /// The weights of the wild species, or none for broad-leaved trees.
  std::vector<uint32_t> wild;
};

/// The ground, which the server and the clients make alike from a seed.
class Terrain {
 public:
  /// In meters. A cell is two triangles.
  static constexpr float kCell = 2.0f;

  static constexpr float kSeaLevel = 0.0f;

  /// In meters, for a grid with one tree at most in a square.
  static constexpr float kTreeSpacing = 4.0f;

  /// In meters, for a trunk of the usual size. TrunkReach() has the others.
  static constexpr float kTrunk = 0.5f;

  /// In meters across. Players step over smaller rocks.
  static constexpr float kBoulder = 1.2f;

  /// In meters.
  static constexpr float kBuildingRoom = 0.3f;

  /// In meters up or down, how far a blow reaches from storey to storey.
  static constexpr float kLevel = 2.0f;

  /// A flat board twelve meters across, for tests.
  Terrain();

  /// An island 512 m across.
  Terrain(uint32_t seed, const IslandShape& shape);

  /// On the triangles, as the client draws them.
  float Height(float x, float z) const;

  bool Walkable(float x, float z) const;

  /// None in a land with the ground alone.
  const Storeys* storeys() const { return shape_.storeys.get(); }

  /// Of the storey's floor, or of the ground where it has none.
  float Height(Position at) const;

  bool Walkable(Position at) const;

  /// The place, or the same x and z on the ground or on the lowest floor that
  /// can be walked on, or none.
  std::optional<Position> Standing(Position at) const;

  /// The storey a step from one place to another ends on, or none if it can't.
  std::optional<int> Step(Position from, Coordinate x, Coordinate z) const;

  /// For places within reach by x and z, whether no floor or wall is between.
  bool Meets(Position a, Position b) const;

  /// Of the floor or the ground that something at a height is over.
  float HeightUnder(float x, float y, float z) const;
  Position Under(float x, float y, float z) const;

  /// Of the ground or the highest roof over it, for the rain.
  float Top(float x, float z) const;

  /// As Walkable, but for the town's wall.
  bool GroundFree(float x, float z) const;

  /// False in its four ways in.
  bool InTheWall(float x, float z) const;
  float wall_height() const { return shape_.town.wall_height; }

  bool InTown(float x, float z) const {
    return town() > 0.0f && std::hypot(x, z) < TownEdge(x, z);
  }
  /// Before the wall's bulges, or 0 for no town.
  float town() const { return shape_.town.radius; }
  /// The wall's distance on the way out to x, z, or 0 for no town.
  float TownEdge(float x, float z) const;

  /// Where the wall crosses a way in, clockwise from 0 for the north one.
  Place WayIn(int way) const;

  /// From the land's middle, those at a way in too.
  const std::vector<Footprint>& footprints() const { return footprints_; }

  /// In meters out of the crag's edge, below 0 on its top, or infinity on a
  /// land without one.
  float FromCrag(float x, float z) const;

  bool OnTheCliff(float x, float z) const;
  bool InABuilding(float x, float z) const;

  const std::vector<Tree>& trees() const { return trees_; }

  static float TrunkReach(const Tree& tree);

  /// From the biggest down, and then the stones beside the boulders.
  const std::vector<Rock>& rocks() const { return rocks_; }

  /// A little inside its widest, since its sides slope in towards the ground.
  static float RockReach(const Rock& rock);

  /// From 0 to cells() along each side.
  float Corner(int i, int j) const {
    return Grid<const float>(corners_.data(), cells_ + 1, cells_ + 1)[j, i];
  }

  uint32_t seed() const { return seed_; }

  const IslandShape& shape() const { return shape_; }

  /// Along each side.
  int cells() const { return cells_; }

  float half_size() const { return cells_ * kCell / 2.0f; }

  /// Half a meter short, to keep players on the grid.
  float edge() const { return half_size() - 0.5f; }

 private:
  void Plant();
  bool InATree(float x, float z) const;
  /// After the trees, which the rocks keep clear of.
  void Scatter();
  bool OnABoulder(float x, float z) const;
  bool NearATrunk(float x, float z, float room) const;

  uint32_t seed_ = 0;
  IslandShape shape_;
  /// A reach of 0 for no wood.
  float wood_x_ = 0.0f;
  float wood_z_ = 0.0f;
  float wood_reach_ = 0.0f;
  int cells_ = 0;
  std::vector<float> corners_;
  std::vector<Tree> trees_;
  // For each square, its tree or -1.
  std::vector<int> tree_in_;
  int tree_squares_ = 0;
  std::vector<Footprint> footprints_;
  // The furthest a footprint reaches from the middle along x or z.
  float footprints_reach_ = 0.0f;
  std::vector<Rock> rocks_;
  // For each square, its boulder or -1.
  std::vector<int> boulder_in_;
  int rock_squares_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TERRAIN_H_
