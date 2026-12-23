#include "client/scenery/roots.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/ground.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/paving.h"
#include "client/scenery/trees.h"
#include "common/content/trees.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

constexpr unsigned char kBark = 253;

constexpr int kSectors = 5;

std::vector<nanommo::Butt> Butts() {
  std::vector<nanommo::Butt> butts;
  for (uint32_t seed = 0; seed < 60; ++seed) {
    for (const float girth : {0.25f, 0.5f, 1.4f}) {
      const float solid = std::max(0.5f, 1.4f * girth);
      butts.push_back(nanommo::BroadleafButt(seed, girth, solid));
      butts.push_back(nanommo::FirButt(seed, girth, solid));
    }
  }
  return butts;
}

nanommo::Terrain LandAt(const nanommo::world::World& world, int land) {
  return nanommo::Terrain(
      1 + nanommo::Lands()[static_cast<std::size_t>(land)].seed,
      nanommo::ShapeOf(world, land));
}

nanommo::world::Wild WildOf(const nanommo::world::Land& own,
                            const nanommo::Tree& tree) {
  if (tree.wild < 0) {
    return nanommo::Filled(nanommo::world::Wild());
  }
  return tree.wild < own.wild_size()
             ? own.wild(tree.wild)
             : own.old_wood().wild(tree.wild - own.wild_size());
}

template <typename Visit>
void EachTree(const Visit& visit) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  for (int land = 0; land < world.lands_size(); ++land) {
    SCOPED_TRACE(world.lands(land).name());
    const nanommo::Terrain terrain = LandAt(world, land);
    const nanommo::world::Land own = nanommo::LandOf(world, land);
    for (const nanommo::Tree& tree : terrain.trees()) {
      std::vector<nanommo::Face> faces;
      const nanommo::Butt butt =
          nanommo::AddWildTree(faces, WildOf(own, tree), tree, terrain);
      visit(terrain, tree, butt, faces);
    }
  }
}

TEST(Roots, LieLowWherePlayersWalk) {
  for (const nanommo::Butt& butt : Butts()) {
    for (const nanommo::Root& root : nanommo::RootsOf(butt)) {
      for (const nanommo::Root::Knot& knot : root.knots) {
        if (Vector2Length(knot.at) > butt.solid + 0.25f) {
          EXPECT_LE(knot.back, 0.151f);
        }
      }
    }
  }
}

TEST(Roots, EndUnderTheGround) {
  for (const nanommo::Butt& butt : Butts()) {
    const std::vector<nanommo::Root> roots = nanommo::RootsOf(butt);
    EXPECT_GE(roots.size(), 4U);
    for (const nanommo::Root& root : roots) {
      EXPECT_LT(root.knots.back().back, 0.0f);
    }
  }
}

TEST(Roots, GrowAlikeFromOneSeed) {
  const nanommo::Butt butt = nanommo::BroadleafButt(7, 0.5f, 0.9f);
  std::vector<nanommo::Face> once;
  std::vector<nanommo::Face> again;
  std::vector<nanommo::Face> other;

  nanommo::AddRoots(once, butt, WHITE);
  nanommo::AddRoots(again, butt, WHITE);
  nanommo::AddRoots(other, nanommo::BroadleafButt(8, 0.5f, 0.9f), WHITE);

  ASSERT_EQ(once.size(), again.size());
  for (std::size_t k = 0; k < once.size(); ++k) {
    EXPECT_EQ(once[k].a.x, again[k].a.x);
    EXPECT_EQ(once[k].b.y, again[k].b.y);
    EXPECT_EQ(once[k].c.z, again[k].c.z);
  }
  EXPECT_NE(once.front().a.x, other.front().a.x);
}

TEST(Roots, ReachTheGroundAllTheWayRoundOnEachSlope) {
  EachTree([](const nanommo::Terrain& terrain, const nanommo::Tree& tree,
              const nanommo::Butt& butt,
              const std::vector<nanommo::Face>& faces) {
    std::array<float, kSectors> lowest;
    lowest.fill(1.0f);
    for (const nanommo::Face& face : faces) {
      if (face.color.a != kBark) {
        continue;
      }
      for (const Vector3& at : {face.a, face.b, face.c}) {
        const float x = at.x - tree.x;
        const float z = at.z - tree.z;
        if (std::hypot(x, z) > 1.2f * butt.flare) {
          continue;
        }
        const float turn =
            std::atan2(z, x) / (2.0f * std::numbers::pi_v<float>);
        const int sector =
            static_cast<int>((turn - std::floor(turn)) * kSectors) % kSectors;
        lowest.at(sector) =
            std::min(lowest.at(sector), at.y - terrain.Height(at.x, at.z));
      }
    }
    for (const float low : lowest) {
      EXPECT_LT(low, -0.05f) << tree.x << " " << tree.z;
    }
  });
}

TEST(Roots, FollowTheGroundWithinAFewCentimeters) {
  EachTree([](const nanommo::Terrain& terrain, const nanommo::Tree& tree,
              const nanommo::Butt& butt, const std::vector<nanommo::Face>&) {
    const Vector3 at{tree.x, terrain.Height(tree.x, tree.z), tree.z};
    std::vector<nanommo::Face> flat;
    nanommo::AddRoots(flat, butt, {90, 60, 40, kBark});
    std::vector<nanommo::Face> laid = flat;
    for (nanommo::Face& face : laid) {
      for (Vector3* corner : {&face.a, &face.b, &face.c}) {
        *corner = Vector3Add(*corner, at);
      }
    }

    nanommo::LayDown(laid, at, butt, terrain);

    const auto lower = [](const Vector3& corner) { return corner.y < -0.04f; };
    for (std::size_t k = 0; k < flat.size(); ++k) {
      const std::array<Vector3, 3> was = {flat[k].a, flat[k].b, flat[k].c};
      const std::array<Vector3, 3> is = {laid[k].a, laid[k].b, laid[k].c};
      for (std::size_t c = 0; c < 3; ++c) {
        if (was[c].y > 0.0f &&
            Vector2Length({was[c].x, was[c].z}) > butt.solid) {
          EXPECT_NEAR(is[c].y - terrain.Height(is[c].x, is[c].z), was[c].y,
                      0.05f)
              << tree.x << " " << tree.z;
        }
        const std::size_t next = (c + 1) % 3;
        if (lower(was[c]) && lower(was[next])) {
          const Vector3 half = Vector3Lerp(is[c], is[next], 0.5f);
          EXPECT_LT(half.y - terrain.Height(half.x, half.z), 0.02f)
              << tree.x << " " << tree.z;
        }
      }
    }
  });
}

TEST(Soil, HasTheColorsOfTheGroundsCornersAndMixesThemAlongItsDiagonal) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain = LandAt(world, 0);
  const nanommo::GroundPaint paint(terrain, nanommo::LookOf(0));
  const nanommo::Paved paved(nanommo::LandOf(world, 0).town().paving());
  const nanommo::Soil soil(terrain, paint, paved, {60, 50, 40, 255});
  const auto at = [&](float corner) {
    return corner * nanommo::Terrain::kCell - terrain.half_size();
  };
  for (int j = 0; j < terrain.cells(); j += 3) {
    for (int i = 0; i < terrain.cells(); i += 3) {
      const Color here = soil.CornerColor(i, j);
      const Color across = soil.CornerColor(i + 1, j + 1);
      EXPECT_NEAR(soil.At(at(i), at(j)).color.g, here.g, 1);
      EXPECT_NEAR(soil.At(at(i + 0.5f), at(j + 0.5f)).color.g,
                  (here.g + across.g) / 2.0f, 1.01f);
    }
  }
}

}  // namespace
