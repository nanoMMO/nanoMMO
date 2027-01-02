#include "client/ui/haunts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

#include "client/ui/looks/chart.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"

namespace nanommo {
namespace {

constexpr uint32_t kSpider = 8;
constexpr uint32_t kWebs = 1;

TEST(Haunts, GatherTheHomesOfAKind) {
  const std::vector<Home> homes = {
      {.kind = 1, .at = {.x = 0.0f, .z = 0.0f}},
      {.kind = 1, .at = {.x = 4.0f, .z = 0.0f}},
      {.kind = 2, .at = {.x = 60.0f, .z = 0.0f}},
      {.kind = 1, .at = {.x = 0.0f, .z = 90.0f}},
  };
  const std::vector<looks::Haunt> haunts = HauntsOf(homes, 1, 3.0f);
  ASSERT_EQ(haunts.size(), 2u);
  EXPECT_FLOAT_EQ(haunts[0].middle.x, 2.0f);
  EXPECT_FLOAT_EQ(haunts[0].radius, 5.0f);
  EXPECT_FLOAT_EQ(haunts[1].middle.z, 90.0f);
  EXPECT_FLOAT_EQ(haunts[1].radius, 3.0f);
}

TEST(Haunts, CoverTheHomesOfWhatAQuestWantsKilled) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  const Terrain meadows(1, ShapeOf(content.world, 0));
  Haunts haunts(content);
  protocol::Quests yours;
  EXPECT_TRUE(haunts.In(meadows, 0, yours).empty());

  (*yours.mutable_on())[kWebs] = 1;
  const std::vector<looks::Haunt> spiders = haunts.In(meadows, 0, yours);
  int homes = 0;
  for (const Home& home : HomesIn(meadows, 0, content.monsters)) {
    if (home.kind != kSpider) {
      continue;
    }
    ++homes;
    EXPECT_TRUE(
        std::ranges::any_of(spiders, [&home](const looks::Haunt& haunt) {
          return std::hypot(home.at.x - haunt.middle.x,
                            home.at.z - haunt.middle.z) < haunt.radius;
        }));
  }
  EXPECT_GT(homes, 50);

  (*yours.mutable_on())[kWebs] = content.quests.at(kWebs).kill().count();
  EXPECT_TRUE(haunts.In(meadows, 0, yours).empty());
}

TEST(Haunts, FollowThePlayerIntoAnotherLand) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  const int ashlands = LandNamed("Ashlands");
  const Terrain meadows(1, ShapeOf(content.world, 0));
  const Terrain ashes(1, ShapeOf(content.world, ashlands));
  Haunts haunts(content);
  protocol::Quests yours;
  (*yours.mutable_on())[kWebs] = 0;
  EXPECT_FALSE(haunts.In(meadows, 0, yours).empty());
  EXPECT_TRUE(haunts.In(ashes, ashlands, yours).empty());
  EXPECT_FALSE(haunts.In(meadows, 0, yours).empty());
}

}  // namespace
}  // namespace nanommo
