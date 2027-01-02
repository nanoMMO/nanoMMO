#include "client/scenery/trees.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

#include "client/scenery/bark.h"
#include "client/scenery/firs.h"
#include "client/scenery/leafage.h"
#include "client/scenery/shapes.h"

namespace {

using nanommo::world::Broadleaf;

constexpr unsigned char kBark = 253;

struct Outline {
  float lowest = 1e9f;
  float highest = 0.0f;
  float reach = 0.0f;

  float tall() const { return highest - lowest; }
};

Outline LeavesOf(uint32_t seed, Broadleaf::Crown crown) {
  constexpr float kMetres = 14.0f;
  Broadleaf kind;
  kind.set_crown(crown);
  const Matrix placed = nanommo::TreeTransformAt({}, 0.0f, kMetres);
  Outline outline;
  for (const nanommo::Face& face :
       nanommo::GrowTree(seed, kMetres, kind).faces) {
    if (face.color.a == kBark) {
      continue;
    }
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      const Vector3 at = Vector3Transform(corner, placed);
      outline.lowest = std::min(outline.lowest, at.y);
      outline.highest = std::max(outline.highest, at.y);
      outline.reach = std::max(outline.reach, std::hypot(at.x, at.z));
    }
  }
  return outline;
}

TEST(Trees, GrowTheSameTreeFromTheSameSeed) {
  const std::vector<nanommo::Face> one = nanommo::GrowTree(7).faces;
  const std::vector<nanommo::Face> again = nanommo::GrowTree(7).faces;
  const std::vector<nanommo::Face> other = nanommo::GrowTree(8).faces;
  ASSERT_EQ(one.size(), again.size());
  ASSERT_FALSE(one.empty());
  EXPECT_FLOAT_EQ(one.back().c.x, again.back().c.x);
  EXPECT_FLOAT_EQ(one.back().c.y, again.back().c.y);
  EXPECT_NE(one.back().c.x, other.back().c.x);
}

TEST(Trees, StandInTheGroundAMetreTallOrMoreWhateverTheirSize) {
  for (uint32_t seed = 0; seed < 50; ++seed) {
    const float metres = seed % 2 == 0 ? nanommo::kTreeHeight : 30.0f;
    float lowest = 1.0f;
    float tallest = 0.0f;
    for (const nanommo::Face& face : nanommo::GrowTree(seed, metres).faces) {
      lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
      tallest = std::max({tallest, face.a.y, face.b.y, face.c.y});
    }
    EXPECT_LT(lowest * metres, -0.2f) << seed;
    EXPECT_GE(tallest, 1.0f) << seed;
  }
}

TEST(Trees, WearBarkThatRunsAlongTheirLimbs) {
  for (uint32_t seed = 0; seed < 20; ++seed) {
    const float metres = 12.0f;
    for (const nanommo::Face& face : nanommo::GrowTree(seed, metres).faces) {
      if (face.color.a != kBark) {
        EXPECT_LE(face.grain[0].x, 1.0f);
        continue;
      }
      const std::array<Vector3, 3> at = {face.a, face.b, face.c};
      for (std::size_t k = 0; k < 3; ++k) {
        const std::size_t next = (k + 1) % 3;
        EXPECT_GE(face.grain[k].x, 65.0f);
        EXPECT_LE(face.grain[k].x, 65.0f + 60.0f);
        EXPECT_LE(std::abs(face.grain[k].y - face.grain[next].y),
                  3.0f * metres * Vector3Distance(at[k], at[next]) + 0.02f);
      }
    }
  }
}

TEST(Trees, TakeTheBarkOfTheirSpecies) {
  nanommo::world::Broadleaf birch;
  birch.set_trunk(0xE8E4DAFF);
  birch.set_bark(nanommo::world::Bark::BANDED);
  int bark = 0;
  for (const nanommo::Face& face : nanommo::GrowTree(3, 9.0f, birch).faces) {
    if (face.color.a == kBark) {
      ++bark;
      EXPECT_GT(face.color.r, 200);
      EXPECT_EQ(static_cast<int>(face.grain[0].x / 64.0f), 3);
    }
  }
  EXPECT_GT(bark, 0);
}

TEST(Trees, HaveBarkAloneWhenLeafless) {
  nanommo::world::Broadleaf charred;
  charred.set_leafless(true);
  const auto bare = nanommo::GrowTree(3, 9.0f, charred).faces;
  const auto leafy = nanommo::GrowTree(3, 9.0f, {}).faces;
  const auto of_bark = [](const nanommo::Face& face) {
    return face.color.a == kBark;
  };
  EXPECT_FALSE(bare.empty());
  EXPECT_TRUE(std::ranges::all_of(bare, of_bark));
  EXPECT_FALSE(std::ranges::all_of(leafy, of_bark));
}

TEST(Trees, KeepTheLeavesOfEachCrownOverAPlayersView) {
  for (const Broadleaf::Crown crown : {Broadleaf::CLOUDS, Broadleaf::DOME,
                                       Broadleaf::COLUMN, Broadleaf::SPRAYS}) {
    for (uint32_t seed = 0; seed < 25; ++seed) {
      const Outline leaves = LeavesOf(seed, crown);
      EXPECT_GE(leaves.lowest, nanommo::kWildClear - 0.01f)
          << crown << " " << seed;
      EXPECT_GT(leaves.tall(), 1.0f) << crown << " " << seed;
    }
  }
}

TEST(Trees, HaveATallNarrowCrownAsAColumnAndAWideOneAsADome) {
  for (uint32_t seed = 0; seed < 25; ++seed) {
    const Outline column = LeavesOf(seed, Broadleaf::COLUMN);
    const Outline dome = LeavesOf(seed, Broadleaf::DOME);
    EXPECT_GT(column.tall(), 2.0f * column.reach) << seed;
    EXPECT_GT(dome.reach, 1.3f * column.reach) << seed;
  }
}

TEST(Trees, HaveClumpsThatHoldTheFacesOfTheirCrown) {
  for (const Broadleaf::Crown crown : {Broadleaf::CLOUDS, Broadleaf::DOME,
                                       Broadleaf::COLUMN, Broadleaf::SPRAYS}) {
    Broadleaf kind;
    kind.set_crown(crown);
    const nanommo::GrownTree tree = nanommo::GrowTree(5, 12.0f, kind);
    EXPECT_GT(tree.leaf, 0.0f);
    const auto holds = [](const nanommo::LeafClump& clump, Vector3 at) {
      const Vector3 off = Vector3RotateByAxisAngle(
          Vector3Subtract(at, clump.middle), {0.0f, 1.0f, 0.0f}, -clump.turn);
      return std::hypot(off.x / clump.reach.x,
                        off.y / (off.y < 0.0f ? clump.belly : clump.reach.y),
                        off.z / clump.reach.z) < 1.03f;
    };
    for (const nanommo::Face& face : tree.faces) {
      if (face.color.a != kBark) {
        EXPECT_TRUE(std::ranges::any_of(tree.clumps, [&](const auto& clump) {
          return holds(clump, face.a);
        })) << crown;
      }
    }
  }
}

TEST(Trees, HaveATierForEachRoundOfAFirsBoughs) {
  nanommo::world::Fir fir;
  fir.set_height(9.0f);
  fir.set_radius(2.5f);
  fir.set_tiers(5);
  fir.set_boughs(9);
  std::vector<nanommo::Face> faces;
  const nanommo::Dressing dressing = nanommo::AddFir(
      faces, fir, nanommo::FrameAt({3.0f, 1.0f, -2.0f}, 0.7f), 0.0f, 0.5f, 11);
  ASSERT_EQ(dressing.tiers.size(), 5u);
  ASSERT_EQ(dressing.boughs.size(), 45u);
  for (const nanommo::Dressing::Bough& bough : dressing.boughs) {
    const nanommo::LeafClump& tier = dressing.tiers[bough.tier];
    const Vector3 off =
        Vector3RotateByAxisAngle(Vector3Subtract(bough.tip, tier.middle),
                                 {0.0f, 1.0f, 0.0f}, -tier.turn);
    const float bearing = std::atan2(off.z, off.x);
    EXPECT_NEAR(std::cos(static_cast<float>(tier.boughs) * bearing), 1.0f,
                0.001f);
    EXPECT_NEAR(off.y, -tier.belly, 0.001f);
    EXPECT_LE(std::hypot(off.x, off.z), tier.reach.x + 0.001f);
  }
}

TEST(Trees, MarkTheHemOfAFirAndKeepItsNeedlesOutOfTheBark) {
  nanommo::world::Fir fir;
  fir.set_height(9.0f);
  fir.set_radius(2.5f);
  fir.set_tiers(1);
  fir.set_boughs(9);
  std::vector<nanommo::Face> faces;
  nanommo::AddFir(faces, fir, nanommo::FrameAt({0.0f, 0.0f, 0.0f}, 0.0f), 0.0f,
                  0.5f, 11);

  for (const nanommo::Face& face : nanommo::TakeBark(faces)) {
    EXPECT_EQ(face.color.a, kBark);
  }

  ASSERT_FALSE(faces.empty());
  for (const nanommo::Face& face : faces) {
    EXPECT_NE(face.color.a, kBark);
    const std::array<Vector3, 3> at = {face.a, face.b, face.c};
    for (std::size_t k = 0; k < 3; ++k) {
      EXPECT_EQ(face.grain[k].x, std::hypot(at[k].x, at[k].z) > 1.0f ? 1 : 0);
    }
  }
}

TEST(Trees, GrowTheSameCrownFromTheSameSeed) {
  for (const Broadleaf::Crown crown :
       {Broadleaf::DOME, Broadleaf::COLUMN, Broadleaf::SPRAYS}) {
    Broadleaf kind;
    kind.set_crown(crown);
    const auto one = nanommo::GrowTree(7, 9.0f, kind).faces;
    const auto again = nanommo::GrowTree(7, 9.0f, kind).faces;
    ASSERT_EQ(one.size(), again.size());
    EXPECT_FLOAT_EQ(one.back().c.x, again.back().c.x);
    EXPECT_NE(one.size(), nanommo::GrowTree(7, 9.0f).faces.size());
  }
}

}  // namespace
