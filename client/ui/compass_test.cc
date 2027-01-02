#include "client/ui/compass.h"

#include <algorithm>
#include <array>
#include <numbers>
#include <optional>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/scenery/standards.h"
#include "common/terrain/lands.h"

namespace {
constexpr float kPi = std::numbers::pi_v<float>;

}  // namespace

TEST(Compass, BearingsGoClockwiseFromNorthUpTheMap) {
  const Vector3 here{0.0f, 0.0f, 0.0f};
  EXPECT_NEAR(nanommo::Bearing(here, {0.0f, 0.0f, -5.0f}), 0.0f, 1e-5f);
  EXPECT_NEAR(nanommo::Bearing(here, {5.0f, 0.0f, 0.0f}), kPi / 2, 1e-5f);
  EXPECT_NEAR(std::abs(nanommo::Bearing(here, {0.0f, 0.0f, 5.0f})), kPi, 1e-5f);
  EXPECT_NEAR(nanommo::Bearing(here, {-5.0f, 0.0f, 0.0f}), -kPi / 2, 1e-5f);
}

TEST(Compass, HeadsTheWayTheCameraLooks) {
  const Camera3D camera{.position = {0.0f, 5.0f, 10.0f},
                        .target = {0.0f, 1.0f, 0.0f},
                        .up = {0.0f, 1.0f, 0.0f},
                        .fovy = 50.0f,
                        .projection = CAMERA_PERSPECTIVE};
  EXPECT_NEAR(nanommo::Heading(camera), 0.0f, 1e-5f);
}

TEST(Compass, PutsABearingAcrossItsSpan) {
  EXPECT_NEAR(*nanommo::CompassAt(kPi / 2, kPi / 2, kPi), 0.0f, 1e-5f);
  EXPECT_NEAR(*nanommo::CompassAt(kPi / 2, 0.0f, kPi), -1.0f, 1e-5f);
  EXPECT_NEAR(*nanommo::CompassAt(kPi / 2, kPi, kPi), 1.0f, 1e-5f);
  EXPECT_FALSE(nanommo::CompassAt(kPi / 2, -kPi / 2, kPi).has_value());
}

TEST(Compass, GoesRoundTheShorterWay) {
  const std::optional<float> at = nanommo::CompassAt(2 * kPi - 0.1f, 0.1f, kPi);
  ASSERT_TRUE(at.has_value());
  EXPECT_NEAR(*at, 0.2f / (kPi / 2), 1e-4f);
}

TEST(Compass, MarksThePickedMonsterAndTheQuestGivers) {
  nanommo::Figure you{.id = 1, .you = true, .position = {0.0f, 0.0f, 0.0f}};
  nanommo::Figure monster{
      .id = 7, .monster = true, .position = {3.0f, 0, 4.0f}};
  nanommo::Figure other{.id = 8, .monster = true, .position = {9.0f, 0, 9.0f}};
  nanommo::Figure giver{
      .id = 2, .npc = true, .mark = '!', .position = {0.0f, 0.0f, -8.0f}};
  const std::vector<nanommo::CompassMark> marks = nanommo::CompassMarks(
      {you, monster, other, giver}, {.land = 1, .target = 7});
  int targets = 0;
  int quests = 0;
  for (const nanommo::CompassMark& mark : marks) {
    if (mark.kind == nanommo::CompassMark::Kind::kTarget) {
      ++targets;
      EXPECT_NEAR(mark.distance, 5.0f, 1e-4f);
    }
    if (mark.kind == nanommo::CompassMark::Kind::kQuest) {
      ++quests;
      EXPECT_NEAR(mark.bearing, 0.0f, 1e-5f);
    }
  }
  EXPECT_EQ(targets, 1);
  EXPECT_EQ(quests, 1);
}

TEST(Compass, MarksEachStandardInItsHoldersColour) {
  nanommo::Figure you{.id = 1, .you = true, .position = {0.0f, 0.0f, 0.0f}};
  const std::vector<nanommo::Banner> standards = {
      {.point = 1, .x = 0.0f, .z = -10.0f, .color = {74, 144, 226, 255}},
      {.point = 2, .x = 6.0f, .z = 8.0f, .color = {181, 162, 151, 255}}};
  const std::vector<nanommo::CompassMark> marks = nanommo::CompassMarks(
      {you}, {.land = nanommo::BattleLand(), .standards = standards});
  ASSERT_EQ(marks.size(), 2u);
  EXPECT_EQ(marks[0].kind, nanommo::CompassMark::Kind::kStandard);
  EXPECT_NEAR(marks[0].bearing, 0.0f, 1e-5f);
  EXPECT_NEAR(marks[0].distance, 10.0f, 1e-4f);
  EXPECT_EQ(marks[0].color, IM_COL32(74, 144, 226, 255));
  EXPECT_NEAR(marks[1].distance, 10.0f, 1e-4f);
}

TEST(Compass, MarksWhoIsLeftToMeet) {
  const nanommo::Figure you{.id = 1, .you = true};
  const nanommo::Figure healer{.id = 3,
                               .npc = true,
                               .mark = nanommo::kToMeet,
                               .position = {6.0f, 0.0f, 0.0f}};
  const std::vector<nanommo::CompassMark> marks =
      nanommo::CompassMarks({you, healer}, {});
  const auto meet = std::ranges::find(marks, nanommo::CompassMark::Kind::kMeet,
                                      &nanommo::CompassMark::kind);
  ASSERT_NE(meet, marks.end());
  EXPECT_NEAR(meet->distance, 6.0f, 1e-4f);
}

TEST(Compass, MarksThePlacesToVisit) {
  const nanommo::Figure you{.id = 1, .you = true};
  const std::array<nanommo::Place, 1> places = {{{.x = 0.0f, .z = -30.0f}}};
  const std::vector<nanommo::CompassMark> marks =
      nanommo::CompassMarks({you}, {.to_visit = places});
  const auto place = std::ranges::find(
      marks, nanommo::CompassMark::Kind::kPlace, &nanommo::CompassMark::kind);
  ASSERT_NE(place, marks.end());
  EXPECT_NEAR(place->distance, 30.0f, 1e-4f);
  EXPECT_NEAR(place->bearing, 0.0f, 1e-4f);
}

TEST(Compass, MarksTheClosestHauntUntilThePlayerIsInIt) {
  const std::array<nanommo::looks::Haunt, 2> haunts = {
      {{.middle = {.x = 0.0f, .z = -60.0f}, .radius = 8.0f},
       {.middle = {.x = 40.0f, .z = 0.0f}, .radius = 8.0f}}};
  const auto marks = [&haunts](float x) {
    const nanommo::Figure you{
        .id = 1, .you = true, .position = {x, 0.0f, 0.0f}};
    std::vector<nanommo::CompassMark> found =
        nanommo::CompassMarks({you}, {.haunts = haunts});
    std::erase_if(found, [](const nanommo::CompassMark& mark) {
      return mark.kind != nanommo::CompassMark::Kind::kHaunt;
    });
    return found;
  };
  ASSERT_EQ(marks(0.0f).size(), 1u);
  EXPECT_NEAR(marks(0.0f).front().distance, 40.0f, 1e-4f);
  EXPECT_TRUE(marks(35.0f).empty());
}
