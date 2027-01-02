#include "client/scenery/rocks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/campfires.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {
using Corner = std::tuple<float, float, float>;

Corner Key(Vector3 at) { return {at.x, at.y, at.z}; }

nanommo::Stones StonesIn(int land) {
  return nanommo::StonesOf(
      nanommo::LandOf(*nanommo::ReadWorld(NANOMMO_CONTENT), land).stones());
}

float Brightness(Color color) {
  return static_cast<float>(color.r + color.g + color.b) / 3.0f;
}

TEST(Rocks, GrowTheSameRockFromTheSameSeed) {
  const nanommo::Stones meadows = StonesIn(0);
  const std::vector<nanommo::Face> one = nanommo::GrowRock(7, 1.0f, meadows);
  const std::vector<nanommo::Face> again = nanommo::GrowRock(7, 1.0f, meadows);
  const std::vector<nanommo::Face> other = nanommo::GrowRock(8, 1.0f, meadows);
  ASSERT_EQ(one.size(), again.size());
  ASSERT_FALSE(one.empty());
  EXPECT_FLOAT_EQ(one.back().c.x, again.back().c.x);
  EXPECT_FLOAT_EQ(one.back().c.y, again.back().c.y);
  EXPECT_EQ(one.back().color.g, again.back().color.g);
  EXPECT_NE(one.back().c.x, other.back().c.x);
}

TEST(Rocks, AreClosedWithEachFaceTurnedOut) {
  const nanommo::Stones meadows = StonesIn(0);
  for (uint32_t seed = 0; seed < 40; ++seed) {
    for (const float metres : {0.3f, 0.9f, 2.5f, 4.0f}) {
      const std::vector<nanommo::Face> faces =
          nanommo::GrowRock(seed, metres, meadows);
      std::map<std::pair<Corner, Corner>, int> edges;
      float volume = 0.0f;
      for (const nanommo::Face& face : faces) {
        ++edges[{Key(face.a), Key(face.b)}];
        ++edges[{Key(face.b), Key(face.c)}];
        ++edges[{Key(face.c), Key(face.a)}];
        volume +=
            Vector3DotProduct(face.a, Vector3CrossProduct(face.b, face.c)) /
            6.0f;
      }
      int unpaired = 0;
      for (const auto& [edge, count] : edges) {
        const auto back = edges.find({edge.second, edge.first});
        unpaired += count != 1 || back == edges.end() || back->second != 1;
      }
      EXPECT_EQ(unpaired, 0) << seed << " at " << metres << " m";
      EXPECT_GT(volume, 0.0f) << seed << " at " << metres << " m";
    }
  }
}

TEST(Rocks, AreAsWideAsAskedAndSunkALittle) {
  const nanommo::Stones ashlands = StonesIn(1);
  for (uint32_t seed = 0; seed < 40; ++seed) {
    const float metres = seed % 2 == 0 ? 0.5f : 3.0f;
    const std::vector<nanommo::Face> faces =
        nanommo::GrowRock(seed, metres, ashlands);
    float reach = 0.0f;
    float lowest = 1e9f;
    float highest = -1e9f;
    for (const nanommo::Face& face : faces) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        reach = std::max(reach, std::hypot(at.x, at.z));
        lowest = std::min(lowest, at.y);
        highest = std::max(highest, at.y);
      }
    }
    const float height = highest - lowest;
    EXPECT_NEAR(reach, metres / 2.0f, 1e-4f * metres) << seed;
    EXPECT_NEAR(lowest, -nanommo::kRockSunk * height, 1e-4f * metres) << seed;
    EXPECT_GT(height, 0.2f * metres) << seed;
    EXPECT_LT(height, metres) << seed;
    EXPECT_EQ(faces.size(), metres >= nanommo::Terrain::kBoulder ? 320u : 80u);
  }
}

TEST(Rocks, AreBlackInTheAshlandsAndMossyInTheMeadows) {
  float ashlands = 0.0f;
  float meadows = 0.0f;
  int mossy = 0;
  for (uint32_t seed = 0; seed < 20; ++seed) {
    for (const nanommo::Face& face :
         nanommo::GrowRock(seed, 2.5f, StonesIn(1))) {
      ashlands = std::max(ashlands, Brightness(face.color));
    }
    for (const nanommo::Face& face :
         nanommo::GrowRock(seed, 2.5f, StonesIn(0))) {
      meadows += Brightness(face.color);
      const Color far = nanommo::FromAfar(face, StonesIn(0));
      EXPECT_EQ(far.a, 255);
      mossy += far.g > far.r + 10 ? 1 : 0;
    }
  }
  EXPECT_LT(ashlands, meadows / (20.0f * 320.0f));
  EXPECT_GT(mossy, 100);
}

TEST(Rocks, KeepTheirShareOfMossInTheAlpha) {
  const auto alpha = [](float share) {
    nanommo::Stones stones = StonesIn(0);
    stones.top_share = share;
    return nanommo::GrowRock(3, 2.5f, stones).front().color.a;
  };
  EXPECT_EQ(alpha(0.0f), 121);
  EXPECT_EQ(alpha(1.0f), 184);
  EXPECT_EQ(alpha(2.0f), 184);
}

TEST(Rocks, SitOnTheGround) {
  const nanommo::Terrain board;
  const nanommo::Rock rock{.x = 1.0f, .z = -2.0f, .size = 1.0f, .yaw = 0.0f};
  const Vector3 at =
      Vector3Transform({0.0f, 0.0f, 0.0f}, nanommo::RockTransform(rock, board));
  EXPECT_FLOAT_EQ(at.x, 1.0f);
  EXPECT_FLOAT_EQ(at.y, board.Height(1.0f, -2.0f));
  EXPECT_FLOAT_EQ(at.z, -2.0f);
}

TEST(Rocks, LodgeInACliffWithTheirFeetInTheFace) {
  const auto world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed("Candlemere");
  const nanommo::Terrain terrain(7 + nanommo::Lands()[land].seed,
                                 nanommo::ShapeOf(world, land));
  int lodged = 0;
  for (const nanommo::Rock& rock : terrain.rocks()) {
    const float reach = 0.25f * rock.size;
    const float rise = std::hypot(terrain.Height(rock.x + reach, rock.z) -
                                      terrain.Height(rock.x - reach, rock.z),
                                  terrain.Height(rock.x, rock.z + reach) -
                                      terrain.Height(rock.x, rock.z - reach)) /
                       (2.0f * reach);
    if (rise < 1.6f || rock.size < 1.8f) {
      continue;
    }
    ++lodged;
    const Matrix set = nanommo::RockTransform(rock, terrain);
    const Vector3 foot = Vector3Transform({0.0f, 0.0f, 0.0f}, set);
    const Vector3 up =
        Vector3Subtract(Vector3Transform({0.0f, 1.0f, 0.0f}, set), foot);
    EXPECT_LT(foot.y, terrain.Height(foot.x, foot.z))
        << rock.x << " " << rock.z;
    EXPECT_NEAR(Vector3Length(up), 1.0f, 1e-3f);
    EXPECT_LT(up.y, 0.6f) << rock.x << " " << rock.z;
    EXPECT_LT(terrain.Height(foot.x + up.x, foot.z + up.z),
              terrain.Height(foot.x, foot.z))
        << rock.x << " " << rock.z;
  }
  EXPECT_GT(lodged, 10);
}

TEST(Rocks, RingEachCampfireWithAFewSmallStones) {
  const std::vector<Vector3> spots = {{0.0f, 0.0f, 7.0f},
                                      {-11.5f, 0.0f, 1.75f}};
  const std::vector<nanommo::Rock> stones = nanommo::CampfireStones(spots);
  for (const Vector3& spot : spots) {
    const auto round = std::ranges::count_if(stones, [&](const auto& stone) {
      const float out = std::hypot(stone.x - spot.x, stone.z - spot.z);
      return out > 0.5f && out < 0.8f;
    });
    EXPECT_GE(round, 3);
    EXPECT_LE(round, 8);
  }
  for (const nanommo::Rock& stone : stones) {
    EXPECT_LT(stone.size, nanommo::Terrain::kBoulder);
  }
}

}  // namespace
