#include "client/figures/lying_drops.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/protocol/drops.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

constexpr uint32_t kYou = 7;
constexpr uint32_t kOther = 8;
constexpr uint32_t kSkeleton = 40;
constexpr float kFrame = 1.0f / 60.0f;

protocol::GroundItem Bone(uint32_t id, float x, float z) {
  protocol::GroundItem item;
  item.set_id(id);
  item.set_x_cm(static_cast<int32_t>(std::lround(x * 100.0f)));
  item.set_z_cm(static_cast<int32_t>(std::lround(z * 100.0f)));
  item.mutable_stack()->set_item(3);
  item.set_owner(kYou);
  return item;
}

std::vector<Figure> Figures() {
  Figure skeleton{.id = kSkeleton, .monster = true};
  skeleton.height = 1.8f;
  Figure you{.id = kYou, .you = true};
  you.position = {4.0f, 0.0f, 0.0f};
  Figure other{.id = kOther};
  other.position = {-4.0f, 0.0f, 0.0f};
  return {skeleton, you, other};
}

class LyingDropsTest : public ::testing::Test {
 protected:
  void Hear(const protocol::GroundItem& item) {
    protocol::Drops news;
    *news.add_items() = item;
    seen_.Take(news, now_);
  }

  void Taken(uint32_t id, uint32_t taker) {
    protocol::Drops news;
    news.add_taken(id);
    news.add_takers(taker);
    seen_.Take(news, now_);
  }

  void Frame() {
    drops_.Update(seen_, seen_.TakeTaken(), Figures(), terrain_, kYou, now_,
                  kFrame);
    now_ += std::chrono::microseconds(16667);
  }

  void Run(float seconds) {
    for (float t = 0.0f; t < seconds; t += kFrame) {
      Frame();
    }
  }

  const Terrain terrain_;
  SeenDrops seen_;
  LyingDrops drops_;
  SeenDrops::Clock::time_point now_ = SeenDrops::Clock::now();
};

TEST_F(LyingDropsTest, HopOutOfTheirMonsterAndComeToRest) {
  protocol::GroundItem item = Bone(1, 1.0f, 0.0f);
  item.set_monster(kSkeleton);
  Hear(item);
  std::optional<Vector3> before;
  float highest = 0.0f;
  float farthest_step = 0.0f;
  for (int frame = 0; frame < 60; ++frame) {
    Frame();
    if (drops_.shown().empty()) {
      continue;
    }
    const Vector3 at = drops_.shown()[0].at;
    if (before) {
      farthest_step = std::max(farthest_step, Vector3Distance(*before, at));
    } else {
      EXPECT_LT(std::hypot(at.x, at.z), 0.2f);
    }
    before = at;
    highest = std::max(highest, at.y);
  }
  ASSERT_EQ(drops_.shown().size(), 1u);
  const LyingDrop& drop = drops_.shown()[0];
  EXPECT_TRUE(drop.lies);
  EXPECT_FLOAT_EQ(drop.at.x, 1.0f);
  EXPECT_FLOAT_EQ(drop.at.y, terrain_.Height(1.0f, 0.0f));
  EXPECT_GT(highest - drop.at.y, 0.7f);
  EXPECT_LT(farthest_step, 0.2f);
}

TEST_F(LyingDropsTest, LieStillWhenTheyFellBefore) {
  protocol::GroundItem item = Bone(1, 1.0f, 0.0f);
  item.set_age(30);
  Hear(item);
  Frame();
  ASSERT_EQ(drops_.shown().size(), 1u);
  EXPECT_TRUE(drops_.shown()[0].lies);
}

TEST_F(LyingDropsTest, FloatOnTheSea) {
  const Terrain island(1, PlainShape(*ReadWorld(NANOMMO_CONTENT)));
  float x = 0.0f;
  while (island.Depth({.x = x}) < 1.0f && x < island.half_size()) {
    x += 1.0f;
  }
  ASSERT_GE(island.Depth({.x = x}), 1.0f);
  Hear(Bone(1, x, 0.0f));
  drops_.Update(seen_, {}, Figures(), island, kYou, now_, kFrame);
  ASSERT_EQ(drops_.shown().size(), 1u);
  EXPECT_FLOAT_EQ(drops_.shown()[0].rest.y, Terrain::kSeaLevel);
}

TEST_F(LyingDropsTest, FlyToTheirTaker) {
  Hear(Bone(1, 1.0f, 0.0f));
  Hear(Bone(2, -1.0f, 0.0f));
  Run(1.0f);
  Taken(1, kYou);
  Taken(2, kOther);
  Run(LyingDrops::kFlight * 0.8f);
  ASSERT_EQ(drops_.shown().size(), 2u);
  const LyingDrop& yours = drops_.shown()[0];
  EXPECT_FALSE(yours.lies);
  EXPECT_GT(yours.at.x, 2.0f);
  EXPECT_LT(yours.size, 0.7f);
  EXPECT_LT(drops_.shown()[1].at.x, -2.0f);
  EXPECT_EQ(drops_.TakeGathered().size(), 1u);
  EXPECT_TRUE(drops_.TakeGathered().empty());
  Run(0.2f);
  EXPECT_TRUE(drops_.shown().empty());
}

TEST_F(LyingDropsTest, VanishWithoutAFlightWhenTheirTimeIsUp) {
  Hear(Bone(1, 1.0f, 0.0f));
  Run(1.0f);
  protocol::Drops news;
  news.add_gone(1);
  seen_.Take(news, now_);
  Frame();
  EXPECT_TRUE(drops_.shown().empty());
}

TEST_F(LyingDropsTest, AreInReachWhenThePlayerMayTakeThem) {
  protocol::GroundItem upstairs = Bone(2, 1.0f, 0.0f);
  upstairs.set_storey(1);
  protocol::GroundItem theirs = Bone(3, 1.0f, 0.0f);
  theirs.set_owner(kOther);
  Hear(Bone(1, 1.0f, 0.0f));
  Hear(upstairs);
  Hear(theirs);
  Run(1.0f);
  const auto ids = [&](Vector3 here) {
    std::vector<uint32_t> ids;
    for (const LyingDrop& drop : drops_.Near(here, 0)) {
      ids.push_back(drop.id);
    }
    return ids;
  };
  EXPECT_EQ(ids({0.0f, 0.0f, 0.0f}), std::vector<uint32_t>{1});
  EXPECT_TRUE(ids({1.0f + kPromptReach + 0.1f, 0.0f, 0.0f}).empty());
  now_ += kOwnersTime;
  Frame();
  EXPECT_EQ(ids({0.0f, 0.0f, 0.0f}), (std::vector<uint32_t>{1, 3}));
}

TEST_F(LyingDropsTest, PicksTheOneNearestToTheRay) {
  Hear(Bone(1, 1.0f, 0.0f));
  Hear(Bone(2, 1.5f, 0.0f));
  Run(1.0f);
  const float ground = terrain_.Height(1.4f, 0.0f);
  const Ray down{{1.4f, ground + 10.0f, 0.0f}, {0.0f, -1.0f, 0.0f}};
  const std::optional<LyingDrop> picked = drops_.Pick(down, {}, 30.0f);
  ASSERT_TRUE(picked.has_value());
  EXPECT_EQ(picked->id, 2u);
  EXPECT_FALSE(drops_.Pick(down, {}, 0.9f).has_value());
  const Ray beside{{3.0f, ground + 10.0f, 0.0f}, {0.0f, -1.0f, 0.0f}};
  EXPECT_FALSE(drops_.Pick(beside, {}, 30.0f).has_value());
}

TEST_F(LyingDropsTest, GlintNowAndThen) {
  Hear(Bone(1, 1.0f, 0.0f));
  Run(1.0f);
  int shining = 0;
  int glints = 0;
  bool before = false;
  constexpr int kFrames = 60 * 60;
  for (int frame = 0; frame < kFrames; ++frame) {
    Frame();
    const bool now = drops_.shown()[0].glint >= 0.0f;
    shining += now ? 1 : 0;
    glints += now && !before ? 1 : 0;
    before = now;
  }
  EXPECT_GE(glints, 9);
  EXPECT_LE(glints, 18);
  EXPECT_LT(shining, kFrames / 4);
}

}  // namespace
}  // namespace nanommo
