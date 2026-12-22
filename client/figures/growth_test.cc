#include "client/figures/growth.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

namespace {

bool Has(const std::vector<nanommo::Twig>& twigs, Vector2 to) {
  return std::ranges::any_of(twigs, [&](const nanommo::Twig& twig) {
    return Vector2Distance(twig.to, to) < 0.01f;
  });
}

TEST(Growth, ThrowsTheSameForTheSameSeed) {
  nanommo::Dice one(7);
  nanommo::Dice same(7);
  nanommo::Dice other(8);
  int alike = 0;
  for (int i = 0; i < 50; ++i) {
    const float thrown = one.Throw();
    EXPECT_GE(thrown, 0.0f);
    EXPECT_LT(thrown, 1.0f);
    EXPECT_EQ(thrown, same.Throw());
    alike += thrown == other.Throw() ? 1 : 0;
  }
  EXPECT_LT(alike, 5);
}

TEST(Growth, SnowflakesAreAlikeAfterASixthOfATurn) {
  const std::vector<nanommo::Twig> flake = nanommo::GrowSnowflake(3, 4.0f);
  ASSERT_GT(flake.size(), 30u);
  for (const nanommo::Twig& twig : flake) {
    EXPECT_TRUE(Has(flake, Vector2Rotate(twig.to, PI / 3.0f)));
    EXPECT_LE(Vector2Length(twig.to), 4.001f);
    EXPECT_LE(twig.starts, twig.ends);
  }
  EXPECT_FALSE(Has(flake, Vector2Rotate(flake.front().to, PI / 7.0f)));
}

TEST(Growth, NoTwoSnowflakesAreAlike) {
  const std::vector<nanommo::Twig> one = nanommo::GrowSnowflake(1, 4.0f);
  const std::vector<nanommo::Twig> same = nanommo::GrowSnowflake(1, 4.0f);
  const std::vector<nanommo::Twig> other = nanommo::GrowSnowflake(2, 4.0f);
  ASSERT_EQ(one.size(), same.size());
  EXPECT_EQ(one.back().to.x, same.back().to.x);
  EXPECT_NE(one.back().to.x, other.back().to.x);
}

TEST(Growth, RootsStayWithinReachAndHangTogether) {
  const std::vector<nanommo::Twig> roots = nanommo::GrowRoots(5, 2.6f);
  ASSERT_GT(roots.size(), 20u);
  for (const nanommo::Twig& twig : roots) {
    EXPECT_LE(Vector2Length(twig.to), 2.601f);
    EXPECT_TRUE(Vector2Length(twig.from) < 0.01f || Has(roots, twig.from));
  }
}

TEST(Growth, LightningGoesAllTheWayAndForks) {
  const Vector3 sky{1.0f, 15.0f, -2.0f};
  const Vector3 ground{0.0f, 0.0f, 0.0f};
  const std::vector<nanommo::Bough> boughs =
      nanommo::GrowLightning(9, sky, ground);
  Vector3 at = sky;
  int forks = 0;
  for (const nanommo::Bough& bough : boughs) {
    if (bough.depth > 0) {
      ++forks;
      continue;
    }
    EXPECT_LT(Vector3Distance(bough.from, at), 0.01f);
    at = bough.to;
  }
  EXPECT_LT(Vector3Distance(at, ground), 0.01f);
  EXPECT_GT(forks, 5);
  EXPECT_LT(boughs.size(), 400u);
}

TEST(Growth, GroundCracksOutwardsAllRound) {
  const nanommo::Fracture fracture = nanommo::Crack(4, 9, 3.5f);
  ASSERT_EQ(fracture.points.size(), 9u * nanommo::Fracture::kRings);
  for (int i = 0; i < fracture.spokes; ++i) {
    for (int k = 1; k < nanommo::Fracture::kRings; ++k) {
      EXPECT_GT(Vector2Length(fracture.At(i, k)),
                Vector2Length(fracture.At(i, k - 1)));
    }
    EXPECT_LE(Vector2Length(fracture.At(i, 3)), 3.501f);
  }
  EXPECT_EQ(fracture.At(9, 0).x, fracture.At(0, 0).x);
}

TEST(Growth, StarsAreDrawnInOneLine) {
  const std::vector<Vector2> star = nanommo::StarPolygon(8, 3);
  ASSERT_EQ(star.size(), 9u);
  EXPECT_LT(Vector2Distance(star.front(), star.back()), 0.001f);
  for (std::size_t i = 1; i < star.size(); ++i) {
    EXPECT_NEAR(Vector2Distance(star[i - 1], star[i]),
                2.0f * std::sin(3.0f * PI / 8.0f), 0.001f);
  }
  EXPECT_TRUE(nanommo::StarPolygon(2, 1).empty());
}

}  // namespace
