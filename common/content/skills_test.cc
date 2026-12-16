#include "common/content/skills.h"

#include <string_view>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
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

TEST(Skills, RefusesFishingWithASkillTheFileHasnt) {
  constexpr std::string_view kCast =
      "skills { id: 1 name: \"Cast a Line\" level: 1 effect { cast_ms: 900 } } "
      "skills { id: 2 name: \"Reel In\" level: 1 effect { cast_ms: 1000 } } ";
  const absl::StatusOr<nanommo::SkillTable> skills =
      nanommo::ParseSkills(absl::StrCat(kCast, "fishing { cast: 1 reel: 2 }"));
  ASSERT_TRUE(skills.ok()) << skills.status();
  EXPECT_EQ(skills->fishing.cast(), 1u);
  EXPECT_EQ(skills->fishing.reel(), 2u);
  EXPECT_EQ(nanommo::ParseSkills(absl::StrCat(kCast, "fishing { bite: 3 }"))
                .status()
                .message(),
            "there's no skill 3 to fish with");
}
