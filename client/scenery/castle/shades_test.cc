#include "client/scenery/castle/shades.h"

#include <cmath>
#include <map>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

namespace {

using nanommo::Blocker;
using nanommo::Masonry;

const std::vector<Blocker> kPillar = {
    {.middle = {0.0f, 2.0f, 0.0f}, .half = {0.4f, 2.0f, 0.4f}, .round = true}};
constexpr Vector3 kLamp{3.0f, 2.5f, 0.0f};
constexpr float kWide = 0.5f;
constexpr float kReach = 9.0f;

TEST(Shades, APillarStopsTheLightOfALampBehindIt) {
  const nanommo::Shadow shadow(kLamp, kWide, kReach, kPillar);
  EXPECT_LT(shadow.Reaches({-1.0f, 0.05f, 0.0f}), 0.05f);
  EXPECT_GT(shadow.Reaches({1.5f, 0.05f, 0.0f}), 0.95f);
  EXPECT_GT(shadow.Reaches({-1.0f, 0.05f, 3.0f}), 0.95f);
}

TEST(Shades, AShadowSoftensAwayFromItsPillar) {
  const nanommo::Shadow shadow(kLamp, kWide, kReach, kPillar);
  const auto edge = [&](float x) {
    int between = 0;
    for (int k = 0; k < 400; ++k) {
      const float share =
          shadow.Reaches({x, 0.05f, 0.01f * static_cast<float>(k)});
      between += share > 0.1f && share < 0.9f ? 1 : 0;
    }
    return between;
  };
  EXPECT_GT(edge(-3.0f), 2 * edge(-0.6f));
}

TEST(Shades, AShadowFallsAlikeAllRoundItsLight) {
  const Vector3 light{0.0f, 2.5f, 0.0f};
  for (int k = 0; k < 360; ++k) {
    const float turn = static_cast<float>(k) * DEG2RAD;
    const auto out = [turn](float far, float aside) {
      const Vector2 at = Vector2Rotate({far, aside}, turn);
      return Vector3{at.x, 0.05f, at.y};
    };
    Blocker pillar = kPillar.front();
    pillar.middle = Vector3Add(out(3.0f, 0.0f), {0.0f, 2.0f, 0.0f});
    const nanommo::Shadow shadow(light, kWide, kReach, {pillar});
    EXPECT_LT(shadow.Reaches(out(4.0f, 0.0f)), 0.05f) << k;
    EXPECT_GT(shadow.Reaches(out(4.0f, 1.5f)), 0.95f) << k;
    EXPECT_GT(shadow.Reaches(out(-4.0f, 0.0f)), 0.95f) << k;
  }
}

TEST(Shades, TheFloorUnderATableIsDarkAndItsTopIsLit) {
  nanommo::CastlePlan plan;
  plan.fittings.push_back({.kind = nanommo::castle::Fitting::TABLE,
                           .width = 1.2f,
                           .depth = 2.4f,
                           .height = 0.8f});
  const nanommo::Shadow shadow({0.5f, 3.0f, 0.5f}, kWide, kReach,
                               nanommo::BlockersOf(plan));
  EXPECT_LT(shadow.Reaches({0.0f, 0.05f, 0.0f}), 0.05f);
  EXPECT_GT(shadow.Reaches({0.0f, 0.85f, 0.0f}), 0.95f);
}

TEST(Shades, FloorsDarkenBesideAPillarAndItsOwnSidesDoNot) {
  const Vector3 up{0.0f, 1.0f, 0.0f};
  const float near = nanommo::Beside(kPillar, {0.45f, 0.05f, 0.0f}, up);
  const float further = nanommo::Beside(kPillar, {0.9f, 0.05f, 0.0f}, up);
  EXPECT_LT(near, 0.6f);
  EXPECT_LT(near, further);
  EXPECT_FLOAT_EQ(nanommo::Beside(kPillar, {4.0f, 0.05f, 0.0f}, up), 1.0f);
  EXPECT_NEAR(nanommo::Beside(kPillar, {0.45f, 1.5f, 0.0f}, {1.0f, 0.0f, 0.0f}),
              1.0f, 0.01f);
}

Masonry Floor(nanommo::Stuff stuff, int tiles = 2) {
  Masonry floor;
  for (int k = 0; k < tiles; ++k) {
    const float x = 2.0f * static_cast<float>(k);
    floor.AddFlat({x, 0, 0}, {x + 2, 0, 0}, {x + 2, 0, 2}, {x, 0, 2}, {0, 1, 0},
                  {.stuff = stuff});
  }
  return floor;
}

float Area(const Masonry& mesh) {
  float area = 0.0f;
  for (int k = 0; k < mesh.corners(); k += 3) {
    area += 0.5f * Vector3Length(Vector3CrossProduct(
                       Vector3Subtract(mesh.At(k + 1), mesh.At(k)),
                       Vector3Subtract(mesh.At(k + 2), mesh.At(k))));
  }
  return area;
}

const nanommo::LightAt kSpot = [](Vector3 at, Vector3) {
  return Vector2{1.0f,
                 std::hypot(at.x - 2.3f, at.z - 1.1f) < 0.7f ? 0.2f : 1.0f};
};

TEST(Shades, SplitsTilesAlongAShadowAndLeavesTheRestWhole) {
  const Masonry floor = Floor(nanommo::Stuff::kFlags);
  const Masonry split = nanommo::Refined(floor, kSpot);
  EXPECT_GT(split.triangles(), 40);
  EXPECT_LT(split.triangles(), 400);
  EXPECT_NEAR(Area(split), 8.0f, 1e-3f);
  const Masonry whole = nanommo::Refined(
      floor, [](Vector3 at, Vector3) { return Vector2{0.1f * at.x, 0.5f}; });
  EXPECT_EQ(whole.triangles(), floor.triangles());
  const Masonry stones = Floor(nanommo::Stuff::kStone);
  EXPECT_EQ(nanommo::Refined(stones, kSpot).triangles(), stones.triangles());
}

TEST(Shades, CornersOfARefinedFloorHaveTheLightOfTheirPlace) {
  for (const nanommo::Stuff stuff :
       {nanommo::Stuff::kFlags, nanommo::Stuff::kStone}) {
    const Masonry floor = nanommo::Refined(Floor(stuff), kSpot);
    for (int k = 0; k < floor.corners(); ++k) {
      const Vector2 light = kSpot(floor.At(k), floor.NormalAt(k));
      EXPECT_EQ(floor.LightOf(k).x, light.x);
      EXPECT_EQ(floor.LightOf(k).y, light.y);
    }
  }
}

TEST(Shades, ALongFloorIsRefinedInTheOrderOfItsTiles) {
  constexpr int kTiles = 400;
  const nanommo::LightAt stripes = [](Vector3 at, Vector3) {
    return Vector2{1.0f, std::fmod(at.x, 8.0f) < 2.9f ? 0.2f : 1.0f};
  };
  const Masonry split =
      nanommo::Refined(Floor(nanommo::Stuff::kFlags, kTiles), stripes);
  EXPECT_GT(split.triangles(), 4 * kTiles);
  EXPECT_NEAR(Area(split), 4.0f * kTiles, 0.1f);
  int tile = 0;
  for (int k = 0; k < split.corners(); k += 3) {
    const float middle =
        (split.At(k).x + split.At(k + 1).x + split.At(k + 2).x) / 3.0f;
    const int of = static_cast<int>(middle / 2.0f);
    EXPECT_GE(of, tile);
    tile = of;
  }
  EXPECT_EQ(tile, kTiles - 1);
}

TEST(Shades, TilesThatJoinAreSplitAlikeOnTheirEdge) {
  const Masonry split = nanommo::Refined(Floor(nanommo::Stuff::kFlags), kSpot);
  std::map<float, int> sides;
  for (int k = 0; k < split.corners(); k += 3) {
    float middle = 0.0f;
    for (int c = 0; c < 3; ++c) {
      middle += split.At(k + c).x / 3.0f;
    }
    for (int c = 0; c < 3; ++c) {
      const Vector3 at = split.At(k + c);
      if (at.x == 2.0f) {
        sides[at.z] |= middle < 2.0f ? 1 : 2;
      }
    }
  }
  EXPECT_GT(sides.size(), 3u);
  for (const auto& [z, both] : sides) {
    EXPECT_EQ(both, 3) << z;
  }
}

}  // namespace
