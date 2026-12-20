#include "common/content/skills.h"

#include <cmath>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "common/content/glyphs.h"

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

TEST(Skills, RefusesAGlyphOfALetterTheTableHasnt) {
  auto with = [](std::string_view letter) {
    return nanommo::ParseSkills(absl::StrCat(
        "skills { id: 1 name: \"Sigma Cut\" level: 1 effect { cast_ms: 1400 } "
        "look { fx { kind: GLYPH size: 1.6 letter: \"",
        letter, "\" } } }"));
  };
  const absl::StatusOr<nanommo::SkillTable> sigma = with("Σ");
  ASSERT_TRUE(sigma.ok()) << sigma.status();
  EXPECT_EQ(sigma->by_id.at(1).look().fx(0).letter(), "Σ");
  EXPECT_EQ(with("").status().message(),
            "the Sigma Cut cuts a letter \"\" that isn't one of the glyphs");
  EXPECT_EQ(with("Q").status().message(),
            "the Sigma Cut cuts a letter \"Q\" that isn't one of the glyphs");
}

TEST(Skills, GlyphsAreDrawnInsideTheirBox) {
  for (const std::string_view letter :
       {"Γ", "Δ", "Θ", "Λ", "Ξ", "Π", "Σ", "Φ", "Ψ", "Ω"}) {
    const std::vector<nanommo::GlyphStroke>* glyph = nanommo::FindGlyph(letter);
    ASSERT_NE(glyph, nullptr) << letter;
    for (const nanommo::GlyphStroke& stroke : *glyph) {
      EXPECT_GE(stroke.size(), 2u) << letter;
      for (const nanommo::GlyphPoint& point : stroke) {
        EXPECT_LE(std::abs(point.x), 0.5f + 1e-4f) << letter;
        EXPECT_GE(point.y, -1e-4f) << letter;
        EXPECT_LE(point.y, 1.0f + 1e-4f) << letter;
      }
    }
  }
}
