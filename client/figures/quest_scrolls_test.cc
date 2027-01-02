#include "client/figures/quest_scrolls.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/scroll_models.h"
#include "common/content/content.h"

namespace nanommo {
namespace {

BoundingBox BoxOf(const std::vector<Face>& faces) {
  constexpr float kFar = std::numeric_limits<float>::max();
  BoundingBox box{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
  for (const Face& face : faces) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      box.min = Vector3Min(box.min, corner);
      box.max = Vector3Max(box.max, corner);
    }
  }
  return box;
}

TEST(QuestScrolls, AreRolledUpUntilTheirQuestCanBeTurnedIn) {
  std::vector<Figure> figures(5);
  for (Figure& figure : figures) {
    figure.npc = true;
    figure.height = 1.8f;
  }
  figures[0].mark = '!';
  figures[1].mark = '?';
  figures[2].mark = kToMeet;
  figures[4].mark = '!';
  figures[4].npc = false;
  const std::vector<QuestScroll> scrolls = ScrollsOver(figures, 0.0f);
  ASSERT_EQ(scrolls.size(), 2u);
  EXPECT_FALSE(scrolls[0].open);
  EXPECT_TRUE(scrolls[1].open);
  EXPECT_GT(scrolls[0].at.y, 2.2f);
}

TEST(QuestScrolls, ShrinkInFrontOfTheLens) {
  Figure healer;
  healer.npc = true;
  healer.height = 1.8f;
  healer.mark = '!';
  const Vector3 at = ScrollsOver({healer}, 0.0f).front().at;
  const auto size = [&](float away) {
    const std::vector<QuestScroll> scrolls =
        ScrollsInView({healer}, 0.0f, Vector3Add(at, {away, 0.0f, 0.0f}));
    return scrolls.empty() ? 0.0f : scrolls.front().size;
  };
  EXPECT_FLOAT_EQ(size(0.5f), 0.0f);
  EXPECT_GT(size(1.5f), 0.1f);
  EXPECT_GT(size(2.2f), size(1.5f));
  EXPECT_FLOAT_EQ(size(3.0f), 1.0f);
  EXPECT_FLOAT_EQ(size(79.0f), 1.0f);
  EXPECT_FLOAT_EQ(size(81.0f), 0.0f);
}

TEST(QuestScrolls, FitTheirHeightAndTheirReach) {
  for (const std::vector<Face>& faces : {ClosedScroll(), OpenScroll()}) {
    const BoundingBox box = BoxOf(faces);
    EXPECT_GE(box.min.y, 0.0f);
    EXPECT_LE(box.max.y, kScrollTall + 0.001f);
    EXPECT_NEAR(box.min.x + box.max.x, 0.0f, 0.02f);
    const Vector3 middle{0.0f, 0.5f * kScrollTall, 0.0f};
    for (const Face& face : faces) {
      EXPECT_LT(Vector3Distance(face.a, middle), QuestScrolls::kReach);
    }
  }
}

TEST(QuestScrolls, GlowAlongTheirLength) {
  const Halo closed = GlowOf({.yaw = 0.5f * PI});
  EXPECT_NEAR(closed.along.x, 0.0f, 1e-3f);
  EXPECT_NEAR(std::abs(closed.along.z), kRolledHalf, 1e-3f);
  EXPECT_NEAR(closed.at.y, kRolledMiddle, 1e-3f);
  const Halo open = GlowOf({.open = true});
  EXPECT_GT(open.along.y, 0.2f);
  EXPECT_NEAR(open.at.y, 0.5f * kScrollTall, 1e-3f);
}

TEST(QuestScrolls, KeepTheirDirectionWhileTheNpcTurnsToAPlayer) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  Animator animator(content);
  protocol::World world;
  protocol::Npc* npc = world.add_npcs();
  npc->set_id(1);
  npc->set_kind(content.npcs.kinds.begin()->first);
  npc->set_yaw(0.5f);
  constexpr float kStep = 0.05f;
  const auto after = [&](int steps) {
    std::vector<Figure> figures;
    for (int step = 0; step < steps; ++step) {
      figures = animator.Update(world, kStep);
    }
    return *std::ranges::find_if(figures, &Figure::npc);
  };
  after(4);
  npc->set_heeds(7);
  npc->set_yaw(2.5f);
  const Figure turned = after(60);
  EXPECT_NEAR(turned.yaw, 2.5f, 0.01f);
  EXPECT_NEAR(turned.bearing, 0.5f, 0.01f);
  npc->set_heeds(0);
  EXPECT_NEAR(after(60).bearing, 2.5f, 0.01f);
}

}  // namespace
}  // namespace nanommo
