#include "client/scenery/trees.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

namespace {

constexpr unsigned char kBark = 253;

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
        EXPECT_EQ(face.grain[0].x, 0.0f);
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

}  // namespace
