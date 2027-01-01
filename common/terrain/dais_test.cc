#include "common/terrain/dais.h"

#include <cmath>
#include <numbers>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/ground.h"
#include "common/terrain/paths.h"
#include "common/terrain/storey_paths.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Dais;
using nanommo::Place;
using nanommo::Position;
using nanommo::Terrain;

constexpr Dais kDais{.middle = {.x = 40.0f, .z = -30.0f},
                     .half = 9.0f,
                     .rise = 2.0f,
                     .stairs = 6.0f,
                     .run = 4.0f,
                     .pillar = 2.6f,
                     .pillar_height = 10.0f,
                     .post = 1.0f,
                     .post_height = 1.0f};
constexpr float kFloor = 3.0f;

const Terrain& Land() {
  static const Terrain* const kLand = [] {
    const auto world = nanommo::ReadWorld(NANOMMO_CONTENT);
    nanommo::IslandShape shape = nanommo::PlainShape(*world);
    shape.pads.push_back({.x = kDais.middle.x,
                          .z = kDais.middle.z,
                          .radius = 20.0f,
                          .height = kFloor,
                          .fade = 4.0f});
    shape.storeys.push_back(nanommo::PlanOf(kDais, kFloor));
    return new Terrain(1, shape);
  }();
  return *kLand;
}

Position On(float x, float z, int storey = Dais::kStorey) {
  return {.x = kDais.middle.x + x, .z = kDais.middle.z + z, .storey = storey};
}

TEST(Dais, LeadsUpByItsFourStairs) {
  const float out = kDais.reach() + 1.0f;
  for (const auto& [x, z] :
       {Place{out, 0.0f}, {-out, 0.0f}, {0.0f, out}, {0.0f, -out}}) {
    for (const float aside : {-2.4f, 0.0f, 2.4f}) {
      const float across_x = x == 0.0f ? aside : 0.0f;
      const float across_z = z == 0.0f ? aside : 0.0f;
      const Position foot = On(x + across_x, z + across_z, 0);
      const Position top = On(across_x, across_z);
      EXPECT_TRUE(nanommo::StraightWalk(Land(), foot, top)) << x << ", " << z;
      EXPECT_TRUE(nanommo::StraightWalk(Land(), top, foot)) << x << ", " << z;
    }
  }
}

TEST(Dais, IsLevelOnTop) {
  for (float x = -kDais.half; x <= kDais.half; x += 1.5f) {
    for (float z = -kDais.half; z <= kDais.half; z += 1.5f) {
      EXPECT_FLOAT_EQ(Land().Height(On(x, z)), kFloor + kDais.rise);
    }
  }
}

TEST(Dais, StopsAWalkerBesideItsStairsAndAtItsPillars) {
  for (int way = 0; way < 4; ++way) {
    const float turn = std::numbers::pi_v<float> * way / 2.0f;
    const auto turned = [turn](float ahead, float across, int storey) {
      return On(ahead * std::cos(turn) - across * std::sin(turn),
                ahead * std::sin(turn) + across * std::cos(turn), storey);
    };
    EXPECT_FALSE(nanommo::StraightWalk(Land(), turned(14.0f, 5.0f, 0),
                                       turned(5.0f, 5.0f, Dais::kStorey)));
    EXPECT_FALSE(nanommo::StraightWalk(Land(),
                                       turned(5.0f, 5.0f, Dais::kStorey),
                                       turned(8.0f, 8.0f, Dais::kStorey)));
  }
}

TEST(Dais, StopsAWalkerAtThePostsBesideItsStairs) {
  for (const Place& post : kDais.Posts()) {
    const float x = post.x - kDais.middle.x;
    const float z = post.z - kDais.middle.z;
    const bool along_x = std::abs(x) > std::abs(z);
    const Position before =
        On(along_x ? 1.4f * x : x, along_x ? z : 1.4f * z, 0);
    EXPECT_FALSE(nanommo::StraightWalk(Land(), before, On(x, z, 0)));
    const Position aside =
        On(along_x ? 1.4f * x : 1.5f * x, along_x ? 1.5f * z : 1.4f * z, 0);
    const Position nook = On(along_x ? x : 1.5f * x, along_x ? 1.5f * z : z, 0);
    EXPECT_TRUE(nanommo::StraightWalk(Land(), aside, nook));
  }
}

TEST(Dais, IsReachedByPathsFromAllSides) {
  nanommo::Paths paths(Land());
  for (int way = 0; way < 12; ++way) {
    const float turn = std::numbers::pi_v<float> * way / 6.0f;
    const Position from = On(17.0f * std::cos(turn), 17.0f * std::sin(turn), 0);
    const Position to = On(1.0f, -2.0f);
    const std::vector<Position> route = paths.Route(Land(), from, to);
    ASSERT_FALSE(route.empty()) << turn;
    EXPECT_EQ(route.back(), to) << turn;
  }
}

TEST(Dais, HidesWhoStandsBehindAPillar) {
  const nanommo::WorldGround ground(Land());
  EXPECT_TRUE(ground.Sees(On(0.0f, 0.0f), On(5.0f, 0.0f)));
  EXPECT_FALSE(ground.Sees(On(5.5f, 5.5f), On(13.0f, 13.0f, 0)));
}

struct Campus {
  Campus() {
    const auto world = nanommo::ReadWorld(NANOMMO_CONTENT);
    const int land = nanommo::BattleLandOf(*world);
    field.emplace_back(3001, nanommo::ShapeOf(*world, land));
    for (const auto& court : nanommo::LandOf(*world, land).canyons().courts()) {
      if (const Dais dais = nanommo::DaisOf(court); !dais.empty()) {
        platforms.push_back(dais);
      }
    }
  }

  std::vector<Terrain> field;
  std::vector<Dais> platforms;
};

const Campus& Martius() {
  static const Campus* const kCampus = new Campus();
  return *kCampus;
}

TEST(Dais, StandsUnderTheStandardsOfCampusMartius) {
  EXPECT_EQ(Martius().platforms.size(), 4u);
  for (const Dais& dais : Martius().platforms) {
    const Position top{
        .x = dais.middle.x, .z = dais.middle.z, .storey = Dais::kStorey};
    for (int way = 0; way < 4; ++way) {
      const float turn = std::numbers::pi_v<float> * way / 2.0f;
      const float out = dais.reach() + 1.0f;
      const Position foot{.x = dais.middle.x + out * std::cos(turn),
                          .z = dais.middle.z + out * std::sin(turn)};
      EXPECT_TRUE(nanommo::StraightWalk(Martius().field.front(), foot, top))
          << dais.middle.x << ", " << dais.middle.z << " from way " << way;
    }
  }
}

TEST(Dais, LetsFightersMeetOverItsEdge) {
  const nanommo::WorldGround ground(Martius().field);
  for (const Dais& dais : Martius().platforms) {
    const int past_stairs = static_cast<int>(dais.stairs / 2.0f) + 2;
    const int before_pillar = static_cast<int>(dais.half - dais.pillar) - 1;
    for (int along = past_stairs; along <= before_pillar; ++along) {
      const auto beside = [&](float out, int storey) {
        return Position{.x = dais.middle.x + out,
                        .z = dais.middle.z + along,
                        .storey = storey};
      };
      const Position edge = beside(dais.half - 1.0f, Dais::kStorey);
      const Position inside = beside(dais.half - 5.0f, Dais::kStorey);
      for (const float away : {1.0f, 3.0f, 6.0f}) {
        EXPECT_TRUE(ground.Meets(edge, beside(dais.half + away, 0)))
            << dais.middle.x << ", " << along << " from " << away;
        EXPECT_TRUE(ground.Meets(beside(dais.half + away, 0), edge));
      }
      EXPECT_FALSE(ground.Meets(inside, beside(dais.half + 1.0f, 0)));
      EXPECT_TRUE(ground.Meets(inside, beside(dais.half + 6.0f, 0)));
    }
  }
}

}  // namespace
