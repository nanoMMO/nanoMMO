#include "client/figures/blows.h"

#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "common/content/items.h"
#include "common/content/skills.h"

namespace {

using nanommo::Figure;

constexpr uint32_t kWolf = 7;

nanommo::skills::Skill Swing(float pace) {
  nanommo::skills::Skill skill;
  skill.mutable_effect()->set_weapon(true);
  skill.mutable_effect()->set_pace(pace);
  return skill;
}

nanommo::items::Weapon Hammer() {
  nanommo::items::Weapon hammer;
  hammer.set_reach(2.0f);
  hammer.set_hit_ms(1000);
  return hammer;
}

Figure Wolf(float z) {
  return {.id = kWolf, .monster = true, .position = {0.0f, 0.0f, z}};
}

}  // namespace

TEST(Blows, LandWhenTheWeaponSays) {
  const nanommo::items::Weapon hammer = Hammer();

  const std::vector<nanommo::Beat> beats =
      nanommo::BeatsOf(Swing(0.5f), &hammer);

  ASSERT_EQ(beats.size(), 1u);
  EXPECT_FLOAT_EQ(beats[0].at, 0.5f);
}

TEST(Blows, HoldLongerTheHarderTheyPushAndLift) {
  const auto weight = [](float push, float lift) {
    nanommo::skills::Skill skill;
    nanommo::skills::Blow& blow = *skill.mutable_effect()->add_blows();
    blow.set_push(push);
    blow.set_lift(lift);
    return nanommo::BeatsOf(skill, nullptr).at(0).weight;
  };

  EXPECT_FLOAT_EQ(weight(0.0f, 0.0f), 1.0f);
  EXPECT_FLOAT_EQ(weight(0.4f, 0.0f), 1.5f);
  EXPECT_FLOAT_EQ(weight(0.0f, -1.0f), 1.5f);
  EXPECT_FLOAT_EQ(weight(1.5f, 2.0f), 2.5f);
}

TEST(Blows, EachReachesAsFarAsItsMove) {
  nanommo::skills::Skill skill;
  skill.mutable_effect()->set_damage(10);
  nanommo::skills::Blow& narrow = *skill.mutable_effect()->add_blows();
  narrow.set_reach(2.0f);
  narrow.set_damage(5);
  nanommo::skills::Blow& wide = *skill.mutable_effect()->add_blows();
  wide.set_reach(5.0f);
  wide.set_damage(5);
  wide.set_all(true);
  const Figure you = {.id = 1, .target = kWolf};
  const std::vector<Figure> figures = {you, Wolf(4.0f)};

  EXPECT_TRUE(nanommo::StruckBy(skill, nullptr, you, figures, 0).empty());
  EXPECT_EQ(nanommo::StruckBy(skill, nullptr, you, figures, 1),
            std::vector<uint32_t>{kWolf});
}

TEST(Blows, StrikeTheTargetInReach) {
  const nanommo::items::Weapon hammer = Hammer();
  const Figure you = {.id = 1, .target = kWolf};

  EXPECT_EQ(nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, Wolf(1.5f)}),
            std::vector<uint32_t>{kWolf});
  EXPECT_TRUE(
      nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, Wolf(6.0f)}).empty());
  EXPECT_TRUE(nanommo::StruckBy(Swing(1.0f), &hammer, {.id = 1},
                                {{.id = 1}, Wolf(1.5f)})
                  .empty());
}

TEST(Blows, StrikeALargeTargetAtItsEdge) {
  const nanommo::items::Weapon hammer = Hammer();
  const Figure you = {.id = 1, .target = kWolf};
  Figure large = Wolf(4.5f);

  EXPECT_TRUE(
      nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, large}).empty());
  large.girth = 2.6f;
  EXPECT_EQ(nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, large}),
            std::vector<uint32_t>{kWolf});
}

TEST(Blows, StrikeAroundTheTargetWithABlast) {
  nanommo::skills::Skill blast;
  blast.mutable_effect()->set_damage(20);
  blast.mutable_effect()->set_reach(12.0f);
  blast.mutable_effect()->set_blast(3.0f);
  const Figure you = {.id = 1, .target = kWolf};
  Figure beside = Wolf(8.0f);
  beside.id = 8;
  beside.position.x = 2.0f;
  Figure nearer = Wolf(2.0f);
  nearer.id = 9;

  EXPECT_EQ(
      nanommo::StruckBy(blast, nullptr, you, {you, Wolf(8.0f), beside, nearer}),
      (std::vector<uint32_t>{kWolf, 8}));
  EXPECT_TRUE(
      nanommo::StruckBy(blast, nullptr, you, {you, beside, nearer}).empty());
}

TEST(Blows, PassPeacefulMonsters) {
  nanommo::skills::Skill around;
  around.mutable_effect()->set_damage(20);
  around.mutable_effect()->set_reach(3.0f);
  around.mutable_effect()->set_all(true);
  Figure grazing = Wolf(2.0f);
  grazing.id = 8;
  grazing.peaceful = true;

  EXPECT_EQ(nanommo::StruckBy(around, nullptr, {.id = 1},
                              {{.id = 1}, grazing, Wolf(1.5f)}),
            std::vector<uint32_t>{kWolf});
}

TEST(Blows, StrikeTheRivalsThatAnAreaCovers) {
  nanommo::skills::Skill skill;
  skill.mutable_effect()->set_damage(20);
  skill.mutable_effect()->set_reach(4.0f);
  const Figure you = {.id = 1, .faction = 1, .target_player = 2};
  const std::vector<Figure> figures = {
      you,
      {.id = 2, .faction = 2, .position = {0.0f, 0.0f, 2.0f}},
      {.id = 3, .faction = 2, .position = {1.0f, 0.0f, 2.0f}},
      {.id = 4, .faction = 1, .position = {-1.0f, 0.0f, 2.0f}},
      {.id = 5, .faction = 2, .position = {0.0f, 0.0f, 9.0f}},
      {.id = 6, .faction = 2, .npc = true, .position = {0.0f, 0.0f, 1.0f}},
      Wolf(1.0f)};
  const auto struck = [&](bool battle) {
    return nanommo::RivalsStruckBy(skill, nullptr, you, figures, 0, battle);
  };

  EXPECT_EQ(struck(true), std::vector<uint32_t>{2});
  skill.mutable_effect()->set_all(true);
  EXPECT_EQ(struck(true), (std::vector<uint32_t>{2, 3}));
  EXPECT_EQ(struck(false), std::vector<uint32_t>{2});
  skill.mutable_effect()->set_damage(0);
  EXPECT_TRUE(struck(true).empty());
}

TEST(Blows, HopFromTheTargetToTheOthersInReach) {
  nanommo::skills::Skill skip;
  skip.mutable_effect()->set_damage(20);
  skip.mutable_effect()->set_reach(5.0f);
  skip.mutable_effect()->set_hops(true);
  const Figure you = {.id = 1, .target = kWolf};
  Figure beside = Wolf(3.0f);
  beside.id = 3;
  Figure far = Wolf(5.4f);
  far.id = 8;

  std::vector<uint32_t> hops;
  for (int beat = 0; beat < 3; ++beat) {
    for (const uint32_t id : nanommo::StruckBy(
             skip, nullptr, you, {you, Wolf(2.0f), beside, far}, beat)) {
      hops.push_back(id);
    }
  }
  EXPECT_EQ(hops, (std::vector<uint32_t>{kWolf, 3, kWolf}));
}

TEST(Blows, StrikeOneThatHasJustDied) {
  const nanommo::items::Weapon hammer = Hammer();
  const Figure you = {.id = 1, .target = kWolf};
  Figure wolf = Wolf(1.5f);
  wolf.to = nanommo::protocol::MOTION_DEAD;
  wolf.to_time = 0.1f;
  EXPECT_EQ(nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, wolf}).size(),
            1u);

  wolf.to_time = 2.0f;

  EXPECT_TRUE(
      nanommo::StruckBy(Swing(1.0f), &hammer, you, {you, wolf}).empty());
}
