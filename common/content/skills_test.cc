#include "common/content/skills.h"

#include "gtest/gtest.h"

TEST(Skills, DesignedSkillAddsItsPartsUpAndMultipliesThem) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    parts {
      id: 1
      kind: SHAPE
      cooldown_ms: 6000
      effect { reach: 10 damage: 30 }
    }
    parts {
      id: 2
      kind: ELEMENT
      effect { damage: 5 }
      times { damage: 0.8 }
    }
    parts {
      id: 3
      kind: MODIFIER
      times { reach: 1.5 cooldown: 1.2 }
    }
  )pb");
  ASSERT_TRUE(skills.ok()) << skills.status();
  const nanommo::skills::Skill& designed =
      skills->designs.at(nanommo::DesignedId(1, 2, 3));
  EXPECT_EQ(designed.effect().damage(), 28u);
  EXPECT_FLOAT_EQ(designed.effect().reach(), 15.0f);
  EXPECT_EQ(designed.cooldown_ms(), 7200u);
}
