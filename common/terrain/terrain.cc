#include "common/terrain/terrain.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <ranges>
#include <utility>
#include <vector>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr int kBoardCells = 6;
constexpr int kIslandCells = 256;

// Above the beach, and below the rock.
constexpr float kLowestTree = 1.0f;
constexpr float kHighestTree = 11.0f;

// The shares of the trees that grow tall, and of those that grow into giants,
// how big each grows, and how much room a giant keeps around its trunk, in
// metres, where no other tree grows.
constexpr float kTall = 0.08f;
constexpr float kGiants = 0.01f;
constexpr float kTallest = 1.4f;
constexpr float kGiant = 3.5f;
constexpr float kRoom = 1.5f;

// From the top 24 bits of a hash, from 0 to 1.
float Unit(uint32_t hash) {
  return static_cast<float>(hash >> 8) / 16777215.0f;
}

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

float IsletHeight(uint32_t seed, float x, float z, float half_size,
                  float islet) {
  const float middle = 0.72f * half_size;
  const float shore = 0.42f * half_size;
  const float radius = islet / 2.0f;
  const float from_islet = std::hypot(x - middle, z - middle);
  const float mound =
      1.0f - Smooth((from_islet - 0.6f * radius) / (0.4f * radius));
  const float hills = Fractal(seed + 303, x / 40.0f, z / 40.0f, 3);
  const float along = std::clamp((x + z) / 2.0f, shore, middle);
  const float from_causeway = std::hypot(x - along, z - along);
  const float causeway = 1.2f - 13.2f * Smooth((from_causeway - 3.0f) / 8.0f);
  return std::max(-12.0f + mound * (16.5f + 3.0f * hills), causeway);
}

float IslandHeight(uint32_t seed, float x, float z, float half_size,
                   float clearing, float islet) {
  const float from_middle = std::sqrt(x * x + z * z);
  const float hills = Fractal(seed, x / 90.0f, z / 90.0f, 5);
  const float peaks =
      std::max(Fractal(seed + 101, x / 140.0f, z / 140.0f, 4), 0.0f);
  float height = 3.0f + 7.0f * hills + 60.0f * peaks * peaks;
  // The land sinks into the sea towards the edge.
  const float coast = Smooth((from_middle / half_size - 0.55f) / 0.4f);
  height = height * (1.0f - coast) - 12.0f * coast;
  // Gentle slopes in the middle, where the players start, from a little
  // inside the clearing's edge, and never under the sea.
  const float meadow = Smooth((from_middle - (clearing - 4.0f)) / 24.0f);
  const float land = 2.0f + (height - 2.0f) * (0.15f + 0.85f * meadow);
  return islet > 0.0f
             ? std::max(land, IsletHeight(seed, x, z, half_size, islet))
             : land;
}

}  // namespace

Terrain::Terrain()
    : cells_(kBoardCells), corners_((kBoardCells + 1) * (kBoardCells + 1)) {}

Terrain::Terrain(uint32_t seed, float wading, float clearing, float islet)
    : seed_(seed),
      wading_(wading),
      clearing_(clearing),
      cells_(kIslandCells),
      corners_((kIslandCells + 1) * (kIslandCells + 1)) {
  const Grid<float> corners(corners_.data(), cells_ + 1, cells_ + 1);
  for (int j = 0; j <= cells_; ++j) {
    for (int i = 0; i <= cells_; ++i) {
      const float x = i * kCell - half_size();
      const float z = j * kCell - half_size();
      corners[j, i] = IslandHeight(seed, x, z, half_size(), clearing, islet);
    }
  }
  Plant();
}

void Terrain::Plant() {
  tree_squares_ = static_cast<int>(2.0f * half_size() / kTreeSpacing);
  tree_in_.assign(tree_squares_ * tree_squares_, -1);
  // Each tree, and the square it's in.
  std::vector<std::pair<Tree, int>> grown;
  for (int j = 0; j < tree_squares_; ++j) {
    for (int i = 0; i < tree_squares_; ++i) {
      // Each square rolls its own dice: where in the square its tree
      // stands, whether it grows, which way it faces, and how big it is.
      const auto roll = [this, i, j](uint32_t die) {
        return Unit(Hash(seed_ + 1000 + die, i, j));
      };
      const float x = i * kTreeSpacing - half_size() +
                      kTreeSpacing * (0.2f + 0.6f * roll(0));
      const float z = j * kTreeSpacing - half_size() +
                      kTreeSpacing * (0.2f + 0.6f * roll(1));
      // Woods where the noise is high, and a few lone trees elsewhere.
      const float woods = Fractal(seed_ + 2000, x / 60.0f, z / 60.0f, 3);
      const float chance = std::clamp(0.5f + 3.0f * woods, 0.05f, 0.95f);
      const float height = Height(x, z);
      if (roll(2) >= chance || height < kLowestTree || height > kHighestTree ||
          std::sqrt(x * x + z * z) < clearing_) {
        continue;
      }
      // Now and then a tall tree, and more rarely a giant, from dice of
      // their own, which leave the others as they were.
      const float size = roll(5);
      float scale = 0.8f + 0.6f * roll(4);
      if (size < kGiants) {
        scale = kGiant + 2.5f * roll(6);
      } else if (size < kGiants + kTall) {
        scale = 1.6f + 0.8f * roll(6);
      }
      grown.push_back({{.x = x,
                        .z = z,
                        .yaw = 2.0f * std::numbers::pi_v<float> * roll(3),
                        .scale = scale},
                       j * tree_squares_ + i});
    }
  }
  // None in a giant's trunk, or close beside it.
  std::vector<Tree> giants;
  for (const auto& [tree, square] : grown) {
    if (tree.scale >= kGiant) {
      giants.push_back(tree);
    }
  }
  for (const auto& [tree, square] : grown) {
    const bool crowded = std::ranges::any_of(giants, [&](const Tree& giant) {
      return giant.scale > tree.scale &&
             std::hypot(giant.x - tree.x, giant.z - tree.z) <
                 TrunkReach(giant) + kRoom;
    });
    if (!crowded) {
      tree_in_[square] = static_cast<int>(trees_.size());
      trees_.push_back(tree);
    }
  }
}

float Terrain::TrunkReach(const Tree& tree) {
  return kTrunk * std::max(1.0f, tree.scale / kTallest);
}

float Terrain::Height(float x, float z) const {
  const float across = (x + half_size()) / kCell;
  const float down = (z + half_size()) / kCell;
  const int i = std::clamp(static_cast<int>(std::floor(across)), 0, cells_ - 1);
  const int j = std::clamp(static_cast<int>(std::floor(down)), 0, cells_ - 1);
  const float u = std::clamp(across - i, 0.0f, 1.0f);
  const float v = std::clamp(down - j, 0.0f, 1.0f);
  const float top_left = Corner(i, j);
  const float top_right = Corner(i + 1, j);
  const float bottom_left = Corner(i, j + 1);
  const float bottom_right = Corner(i + 1, j + 1);
  // Each cell's two triangles meet on the diagonal from top left to bottom
  // right.
  if (u >= v) {
    return top_left + (top_right - top_left) * u +
           (bottom_right - top_right) * v;
  }
  return top_left + (bottom_right - bottom_left) * u +
         (bottom_left - top_left) * v;
}

bool Terrain::Walkable(float x, float z) const {
  return std::abs(x) <= edge() && std::abs(z) <= edge() &&
         Height(x, z) >= kSeaLevel - wading_ && !InATree(x, z);
}

bool Terrain::InATree(float x, float z) const {
  const int i = static_cast<int>(std::floor((x + half_size()) / kTreeSpacing));
  const int j = static_cast<int>(std::floor((z + half_size()) / kTreeSpacing));
  const Grid<const int> squares(tree_in_.data(), tree_squares_, tree_squares_);
  // A trunk near the side of its square is closer to us than its square is.
  for (int down = std::max(j - 1, 0);
       down <= std::min(j + 1, tree_squares_ - 1); ++down) {
    for (int across = std::max(i - 1, 0);
         across <= std::min(i + 1, tree_squares_ - 1); ++across) {
      const int tree = squares[down, across];
      if (tree >= 0 && std::hypot(trees_[tree].x - x, trees_[tree].z - z) <
                           TrunkReach(trees_[tree])) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace nanommo
