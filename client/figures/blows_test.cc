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
