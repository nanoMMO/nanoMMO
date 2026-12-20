#include "client/ui/hotbar.h"

#include <cstdint>
#include <map>
#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "common/content/skills.h"

TEST(Hotbar, TakesEmotesAsSkillsEachPlayerKnows) {
  const nanommo::SkillTable skills;
  std::map<uint32_t, nanommo::skills::Emote> emotes;
  emotes[3].set_id(3);
  emotes[3].set_name("wave");
  emotes[3].set_icon(0xf256);
  nanommo::Hotbar hotbar(skills, emotes);
  const uint32_t wave = nanommo::EmoteSkill(3);
  EXPECT_EQ(nanommo::EmoteOf(wave), 3u);
  EXPECT_EQ(nanommo::EmoteOf(7), 0u);
  EXPECT_GE(wave, nanommo::kDesigned);
  const nanommo::skills::Skill* found = hotbar.Find(wave);
  ASSERT_NE(found, nullptr);
  EXPECT_EQ(found->name(), "/wave");
  EXPECT_EQ(found->look().icon(), 0xf256u);
  ASSERT_EQ(hotbar.emotes().size(), 1u);

  // On the bar, without the world saying the player knows it, and kept in
  // the order the settings keep.
  hotbar.Place(wave, 0);
  nanommo::Figure you;
  you.you = true;
  you.level = 1;
  const nanommo::protocol::World world;
  const std::vector<nanommo::HotbarSlot> slots = hotbar.Slots({you}, world, 0);
  ASSERT_FALSE(slots.empty());
  EXPECT_EQ(slots.front().skill, found);
  EXPECT_FALSE(slots.front().no_target);
  EXPECT_EQ(hotbar.Order(), std::vector<uint32_t>{wave});
  nanommo::Hotbar again(skills, emotes);
  again.Arrange(hotbar.Order());
  EXPECT_EQ(again.Order(), std::vector<uint32_t>{wave});
}

TEST(Hotbar, ShowsTheSwingWithoutATargetUntilAMonsterIsPicked) {
  nanommo::SkillTable skills;
  skills.attack = 5;
  skills.by_id[5].set_id(5);
  skills.by_id[5].mutable_effect()->set_weapon(true);
  const std::map<uint32_t, nanommo::skills::Emote> emotes;
  const nanommo::Hotbar hotbar(skills, emotes);
  nanommo::Figure you;
  you.you = true;
  you.level = 1;
  nanommo::Figure skeleton;
  skeleton.monster = true;
  skeleton.id = 9;
  const nanommo::protocol::World world;

  // The swing hurts one foe, which leaves it red with no target picked, and
  // Space or a click on it unused, as for the other skills at one foe.
  const std::vector<nanommo::HotbarSlot> alone =
      hotbar.Slots({you, skeleton}, world, 0);
  ASSERT_FALSE(alone.empty());
  EXPECT_TRUE(alone.front().swing);
  EXPECT_TRUE(alone.front().no_target);
  const std::vector<nanommo::HotbarSlot> picked =
      hotbar.Slots({you, skeleton}, world, 9);
  ASSERT_FALSE(picked.empty());
  EXPECT_FALSE(picked.front().no_target);
}
