#ifndef NANOMMO_COMMON_TERRAIN_TERRAIN_H_
#define NANOMMO_COMMON_TERRAIN_TERRAIN_H_

#include <cstdint>
#include <vector>

#include "absl/log/check.h"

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

struct Tree {
  float x = 0.0f;
  float z = 0.0f;
  /// In radians, around the vertical.
  float yaw = 0.0f;
  /// How much taller or shorter it is than a tree of the usual size, which
  /// most are within half of, a few tall ones two times, and giants four to
  /// six times.
  float scale = 1.0f;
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

/// What sets one land's island apart from another's, past the middle, where
/// players start, which each keeps as it is. The defaults make the round
/// island all lands once had.
struct IslandShape {
  /// How far, in metres, noise pushes the coast in and out, into bays and
  /// headlands.
  float warp = 0.0f;
  /// How much longer the island is from north-west to south-east than across,
  /// where 1 is round.
  float stretch = 1.0f;
  /// Fjords, each a winding channel of sea from the coast to about 70 m from
  /// the middle.
  int fjords = 0;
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
  /// A lake about this many metres across, deep in its middle, out from where
  /// the players start, in place of the puddles that low ground near the
  /// middle would hold, or 0 for neither.
  float lake = 0.0f;
  /// An old wood about this many metres across, across the middle from the
  /// lake, where trees grow tall and into giants, while elsewhere they grow
  /// to a common size, or 0 for tall trees and giants anywhere.
  float old_wood = 0.0f;
  /// A town round the middle, this many metres from it to its wall, which
  /// monsters keep out of, or 0 for none.
  float town = 0.0f;
};

/// The ground everyone walks on. The server and the clients each make it
/// from the same seed, so only the seed goes over the network.
class Terrain {
 public:
  /// In metres. Each cell of the grid is two triangles.
  static constexpr float kCell = 2.0f;

  static constexpr float kSeaLevel = 0.0f;

  /// Players wade into the sea up to their knees.
  static constexpr float kWading = 0.4f;

  /// The trees grow on a grid of squares this size, at most one in each.
  static constexpr float kTreeSpacing = 4.0f;

  /// How close to the middle of a trunk a player can stand, which for a tall
  /// tree's thicker trunk is further (TrunkReach).
  static constexpr float kTrunk = 0.5f;

  /// In metres from the middle, where players start: no tree grows there, and
  /// the slopes are gentle a little way past it.
  static constexpr float kClearing = 16.0f;

  /// The rocks lie on a grid of squares this size, at most one in each, with a
  /// few smaller stones round a boulder's foot.
  static constexpr float kRockSpacing = 4.0f;

  /// Rocks at least this many metres across stand in a player's way, while
  /// smaller ones can be stepped over.
  static constexpr float kBoulder = 1.2f;

  /// The board we had: flat, twelve metres across, for the tests.
  Terrain();

  /// An island 512 m across in a sea players can wade into as deep as `wading`,
  /// with a middle clearing out to `clearing` metres, an islet that many
  /// metres across off the south-east shore at the end of a causeway, and a
  /// shape of its own.
  explicit Terrain(uint32_t seed, float wading = kWading,
                   float clearing = kClearing, float islet = 0.0f,
                   const IslandShape& shape = {});

  /// On the triangles between the grid's corners, as the client draws them.
  float Height(float x, float z) const;

  /// Whether a player can stand there, which is on the grid, out of the sea,
  /// and outside the trees' trunks and the boulders.
  bool Walkable(float x, float z) const;

  /// Whether the place is inside the land's town, which monsters keep out of.
  bool InTown(float x, float z) const {
    return town_ > 0.0f && std::hypot(x, z) < TownEdge(x, z);
  }
  float town() const { return town_; }
  /// How far the town's wall is from the middle, out the way to x, z, which
  /// bulges and dips about the town's size, or 0 for a land without a town.
  float TownEdge(float x, float z) const;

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
  float wading_ = kWading;
  float clearing_ = kClearing;
  /// The old wood's middle and how far it reaches, with no reach for none.
  float wood_x_ = 0.0f;
  float wood_z_ = 0.0f;
  float wood_reach_ = 0.0f;
  uint32_t seed_for_town_ = 0;
  float town_ = 0.0f;
  int cells_ = 0;
  std::vector<float> corners_;
  std::vector<Tree> trees_;
  // For each square of the trees' grid, the tree in it, or -1.
  std::vector<int> tree_in_;
  int tree_squares_ = 0;
  std::vector<Rock> rocks_;
  // For each square of the rocks' grid, the boulder whose middle is in it,
  // or -1, for the boulders alone, as the smaller rocks block nobody.
  std::vector<int> boulder_in_;
  int rock_squares_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_TERRAIN_H_
