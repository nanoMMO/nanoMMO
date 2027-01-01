#include "client/scenery/castle/court_trees.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/parting.h"
#include "client/scenery/trees.h"
#include "common/content/castle.h"
#include "common/content/trees.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

world::Broadleaf BroadleafOf(const world::Land& own) {
  const auto wild = std::find_if(
      own.wild().begin(), own.wild().end(),
      [](const world::Wild& each) { return each.has_broadleaf(); });
  return wild != own.wild().end() ? wild->broadleaf()
                                  : Filled(world::Broadleaf());
}

int LeavesOf(const GrownTree& tree) {
  return static_cast<int>(
      std::ranges::count_if(tree.faces, [](const Face& face) {
        constexpr unsigned char kLeafy = 252;
        return face.color.a == kLeafy;
      }));
}

// The fullest crown of a few seeds, since a wild tree can be a bare pole with
// two clumps of leaves.
GrownTree GrowFull(uint32_t seed, float metres, const world::Broadleaf& kind) {
  constexpr uint32_t kSeeds = 12;
  GrownTree full;
  for (uint32_t k = 0; k < kSeeds; ++k) {
    GrownTree tree = GrowTree(seed + k, metres, kind, kCourtClear);
    if (full.faces.empty() || LeavesOf(tree) > LeavesOf(full)) {
      full = std::move(tree);
    }
  }
  return full;
}

}  // namespace

std::vector<Raised> CourtTrees(const world::Land& own, Place middle,
                               Color tint) {
  std::vector<Raised> trees;
  if (!own.has_castle()) {
    return trees;
  }
  const world::Broadleaf kind = BroadleafOf(own);
  for (const CastleFitting& fitting : PlanOf(own.castle()).fittings) {
    if (fitting.kind != castle::Fitting::TREE) {
      continue;
    }
    const Vector3 foot{middle.x + fitting.x, fitting.y + TreeRing::kSoil,
                       middle.z + fitting.z};
    GrownTree grown = GrowFull(TreeSeed({.x = fitting.x, .z = fitting.z}),
                               fitting.height, kind);
    Plant(grown, foot, 0.0f, fitting.height);
    Leafage leafage = LeafageOf(grown, tint);
    for (Face& face : grown.faces) {
      face.color = ColorTint(face.color, tint);
    }
    trees.push_back({.at = foot,
                     .parts = {.solid = std::move(grown.faces),
                               .girth = grown.butt.girth,
                               .leafage = std::move(leafage)},
                     .gives = Parting::Of::kLeaves});
  }
  return trees;
}

}  // namespace nanommo
