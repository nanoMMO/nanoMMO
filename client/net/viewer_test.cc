#include "client/net/viewer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {
namespace protocol = nanommo::protocol;
using nanommo::Viewer;

constexpr float kFrame = 1.0f / 60.0f;

const nanommo::Content& GamesContent() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

uint32_t KindNamed(const std::string& name) {
  const auto& kinds = GamesContent().monsters.kinds;
  const auto found = std::ranges::find_if(
      kinds, [&](const auto& kind) { return kind.second.name() == name; });
  return found != kinds.end() ? found->first : 0;
}

const protocol::Monster& Subject(const Viewer& viewer) {
  return viewer.world().monsters(0);
}

/// Seconds that the scene moved on.
float Pass(Viewer& viewer, float seconds) {
  float played = 0.0f;
  for (float at = 0.0f; at < seconds; at += kFrame) {
    viewer.Poll();
    played += viewer.Advance(kFrame);
  }
  viewer.Poll();
  return played;
}

/// Seconds until the subject has the motion, up to 20.
float Until(Viewer& viewer, protocol::Motion motion) {
  float seconds = 0.0f;
  do {
    seconds += Pass(viewer, kFrame);
  } while (seconds < 20.0f && Subject(viewer).motion() != motion);
  return seconds;
}

TEST(Viewer, ShowsTheCreatureNamedAloneOnOpenGround) {
  Viewer viewer(GamesContent(), "woolly mammoth");
  viewer.Poll();
  EXPECT_EQ(viewer.problem(), "");
  const protocol::World& world = viewer.world();
  EXPECT_NE(world.you(), 0u);
  EXPECT_EQ(world.players_size(), 0);
  ASSERT_EQ(world.monsters_size(), 1);
  EXPECT_EQ(Subject(viewer).kind(), KindNamed("Woolly Mammoth"));
  EXPECT_EQ(Subject(viewer).health(), Subject(viewer).max_health());

  const nanommo::Terrain terrain(
      world.seed(),
      nanommo::ShapeOf(GamesContent().world, static_cast<int>(world.land())));
  const nanommo::Position at = nanommo::PositionOf(Subject(viewer));
  EXPECT_TRUE(terrain.Walkable(at));
  EXPECT_FALSE(terrain.InTown(at.x.metres(), at.z.metres()));
}

TEST(Viewer, SaysThatItDoesNotKnowANameAndShowsAnotherCreature) {
  Viewer viewer(GamesContent(), "Wooly Mamoth");
  viewer.Poll();
  EXPECT_NE(viewer.problem().find("Wooly Mamoth"), std::string::npos);
  EXPECT_EQ(viewer.world().monsters_size(), 1);
}

TEST(Viewer, WalksARoundAtTheSpeedOfTheCreature) {
  Viewer viewer(GamesContent(), "Skeleton");
  viewer.Play(protocol::MOTION_WALK);
  Pass(viewer, 0.2f);
  const nanommo::Position from = nanommo::PositionOf(Subject(viewer));
  Pass(viewer, 1.0f);
  const nanommo::Position to = nanommo::PositionOf(Subject(viewer));
  EXPECT_EQ(Subject(viewer).motion(), protocol::MOTION_WALK);
  EXPECT_NEAR(std::hypot(to.x - from.x, to.z - from.z), 1.8f, 0.2f);
}

TEST(Viewer, CastsASkillUntilItLandsAndAgainAfterARest) {
  Viewer viewer(GamesContent(), "Ash Skeleton");
  const auto& slam =
      GamesContent().monsters.kinds.at(KindNamed("Ash Skeleton")).skills(0);
  const float lands = static_cast<float>(slam.telegraph_ms()) / 1000.0f;
  viewer.Play(protocol::MOTION_SKILL, slam.id());
  EXPECT_LT(Until(viewer, protocol::MOTION_SKILL), 0.2f);
  EXPECT_EQ(Subject(viewer).skill(), slam.id());
  EXPECT_NEAR(static_cast<float>(Subject(viewer).lands_in()) / 1000.0f, lands,
              0.1f);
  EXPECT_NEAR(Until(viewer, protocol::MOTION_IDLE), lands, 0.1f);
  EXPECT_LT(Until(viewer, protocol::MOTION_SKILL), 2.0f);

  viewer.playing().repeats = false;
  viewer.Play(protocol::MOTION_SKILL, slam.id());
  Pass(viewer, 0.2f);
  Until(viewer, protocol::MOTION_IDLE);
  EXPECT_GE(Until(viewer, protocol::MOTION_SKILL), 20.0f);
}

TEST(Viewer, AttacksOnceWithoutRepeat) {
  Viewer viewer(GamesContent(), "Skeleton");
  viewer.playing().repeats = false;
  viewer.Play(protocol::MOTION_ATTACK, 2);
  EXPECT_EQ(viewer.variant(), 1u);
  Until(viewer, protocol::MOTION_ATTACK);
  EXPECT_NEAR(Until(viewer, protocol::MOTION_IDLE), 0.9f, 0.1f);
  viewer.Play(protocol::MOTION_ATTACK);
  EXPECT_EQ(viewer.variant(), std::nullopt);
}

TEST(Viewer, SlowsDownStopsAndGoesOnByOnePose) {
  Viewer viewer(GamesContent(), "Skeleton");
  viewer.playing().speed = 0.25f;
  EXPECT_NEAR(Pass(viewer, 2.0f), 0.5f, 0.02f);

  viewer.playing().paused = true;
  viewer.Play(protocol::MOTION_ATTACK);
  EXPECT_EQ(Pass(viewer, 1.0f), 0.0f);
  EXPECT_EQ(Subject(viewer).motion(), protocol::MOTION_ATTACK);
  viewer.playing().steps = true;
  EXPECT_NEAR(Pass(viewer, 1.0f), 1.0f / 12.0f, 0.001f);
}

TEST(Viewer, KeepsThePickWhenAFileIsSaved) {
  Viewer viewer(GamesContent(), "Ash Skeleton");
  viewer.Play(protocol::MOTION_ATTACK);
  viewer.Poll();
  const uint32_t id = Subject(viewer).id();

  nanommo::Content saved = GamesContent();
  saved.monsters.kinds.at(viewer.kind()).set_max_health(1234);
  viewer.Reload(saved, {"monsters.txtpb"});
  Pass(viewer, 0.2f);
  EXPECT_EQ(Subject(viewer).id(), id);
  EXPECT_EQ(Subject(viewer).max_health(), 1234u);
  EXPECT_EQ(Subject(viewer).motion(), protocol::MOTION_ATTACK);

  viewer.Reload(absl::InvalidArgumentError("line 7"), {"monsters.txtpb"});
  Pass(viewer, 0.2f);
  EXPECT_EQ(viewer.problem(), "line 7");
  EXPECT_EQ(Subject(viewer).max_health(), 1234u);

  saved.monsters.kinds.erase(viewer.kind());
  viewer.Reload(saved, {"monsters.txtpb"});
  Pass(viewer, 0.2f);
  EXPECT_EQ(viewer.problem(), "");
  EXPECT_TRUE(saved.monsters.kinds.contains(Subject(viewer).kind()));
}

}  // namespace
