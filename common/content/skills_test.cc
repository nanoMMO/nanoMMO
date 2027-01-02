#include "common/content/skills.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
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

TEST(Skills, DesignedSkillHasTheIconOfItsShapeWithTheElementsInTheCorner) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    parts {
      id: 1
      kind: SHAPE
      effect { damage: 30 }
      look { icon: 0xF185 }
    }
    parts {
      id: 4
      kind: ELEMENT
      color: 0x336699FF
      look { icon: 0xF7E4 }
    }
  )pb");
  ASSERT_TRUE(skills.ok()) << skills.status();
  const nanommo::skills::Look& look =
      skills->designs.at(nanommo::DesignedId(1, 4, 0)).look();
  EXPECT_EQ(look.icon(), 0xF185u);
  EXPECT_EQ(look.mark(), 0xF7E4u);
  EXPECT_EQ(look.mark_color(), 0x336699FFu);
}

TEST(Skills, LaysAnElementsArtOnEachThatAnAreaShapeHits) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    parts {
      id: 1
      kind: SHAPE
      effect { reach: 10 damage: 30 hit_ms: 500 }
      look { art { kind: SHOCK from_ms: 500 for_ms: 300 size: 2 } }
    }
    parts {
      id: 2
      kind: SHAPE
      effect { reach: 4 damage: 30 hit_ms: 700 all: true }
    }
    parts {
      id: 4
      kind: ELEMENT
      color: 0x336699FF
      look {
        art { kind: FLAMES at: TARGET from_ms: 20 for_ms: 100 size: 1 count: 7 }
      }
    }
    parts {
      id: 5
      kind: MODIFIER
      times { reach: 1.5 }
    }
  )pb");
  ASSERT_TRUE(skills.ok()) << skills.status();

  const nanommo::skills::Look& bolt =
      skills->designs.at(nanommo::DesignedId(1, 4, 5)).look();
  ASSERT_EQ(bolt.art_size(), 2);
  EXPECT_EQ(bolt.art(0).color(), 0x336699FFu);
  EXPECT_FLOAT_EQ(bolt.art(0).size(), 3.0f);
  EXPECT_EQ(bolt.art(1).from_ms(), 520u);
  EXPECT_EQ(bolt.art(1).at(), nanommo::skills::Fx::TARGET);
  EXPECT_FLOAT_EQ(bolt.art(1).size(), 1.0f);

  const nanommo::skills::Look& nova =
      skills->designs.at(nanommo::DesignedId(2, 4, 0)).look();
  ASSERT_EQ(nova.art_size(), 1);
  EXPECT_EQ(nova.art(0).from_ms(), 720u);
  EXPECT_EQ(nova.art(0).at(), nanommo::skills::Fx::EACH);
  EXPECT_FLOAT_EQ(nova.art(0).size(), 1.0f);
  EXPECT_EQ(nova.art(0).count(), 7u);
}

TEST(Skills, LeavesDustAndStonesWithoutAColorToTheLand) {
  const absl::StatusOr<nanommo::SkillTable> skills = nanommo::ParseSkills(R"pb(
    parts {
      id: 1
      kind: SHAPE
      effect { reach: 4 damage: 30 hit_ms: 500 }
      look {
        art { kind: PUFFS for_ms: 100 size: 1 }
        art { kind: SCATTER for_ms: 100 size: 1 piece: STONE }
        art { kind: HURL for_ms: 100 size: 1 piece: SHARD }
        art { kind: PUFFS for_ms: 100 size: 1 color: 0xC9C6D2FF }
      }
    }
    parts { id: 4 kind: ELEMENT color: 0x336699FF }
  )pb");
  ASSERT_TRUE(skills.ok()) << skills.status();

  const auto& arts =
      skills->designs.at(nanommo::DesignedId(1, 4, 0)).look().art();
  ASSERT_EQ(arts.size(), 4);
  EXPECT_TRUE(nanommo::TakesLand(arts[0]));
  EXPECT_TRUE(nanommo::TakesLand(arts[1]));
  EXPECT_EQ(arts[2].color(), 0x336699FFu);
  EXPECT_EQ(arts[3].color(), 0x336699FFu);
}

TEST(Skills, RefusesABlastThatHitsAllAroundThePlayer) {
  auto with = [](std::string_view effect) {
    return nanommo::ParseSkills(absl::StrCat(
        "skills { id: 1 name: \"Bomb\" level: 1 effect { damage: 9 blast: 3 ",
        effect, " } }"));
  };
  EXPECT_TRUE(with("reach: 9").ok());
  EXPECT_EQ(with("all: true").status().message(),
            "the Bomb has a blast, which goes with a target alone");
}

TEST(Skills, ReadsTheChanceToPushAndRefusesOneOutOfBounds) {
  EXPECT_FLOAT_EQ(nanommo::ParseSkills("")->push_chance, 1.0f);
  EXPECT_FLOAT_EQ(nanommo::ParseSkills("push_chance: 0")->push_chance, 0.0f);
  EXPECT_FLOAT_EQ(nanommo::ParseSkills("push_chance: 0.2")->push_chance, 0.2f);
  for (const std::string_view chance : {"-0.1", "1.1", "nan"}) {
    for (const std::string& wrong :
         {absl::StrCat("push_chance: ", chance),
          absl::StrCat("skills { id: 1 level: 1 effect { push_chance: ", chance,
                       " } }"),
          absl::StrCat("parts { id: 1 effect { push_chance: ", chance,
                       " } }")}) {
      EXPECT_FALSE(nanommo::ParseSkills(wrong).ok()) << wrong;
    }
  }
}

TEST(Skills, RefusesArtThatIsOverAtOnce) {
  auto with = [](std::string_view art) {
    return nanommo::ParseSkills(absl::StrCat(
        "skills { id: 1 name: \"Nova\" level: 1 effect { cast_ms: 900 } "
        "look { art { kind: SHOCK ",
        art, " } } }"));
  };
  EXPECT_TRUE(with("for_ms: 300").ok());
  EXPECT_EQ(with("stay_ms: 300").status().message(),
            "the Nova has an art that's over at once");
}

TEST(Skills, RefusesACelebrationWithArtOnABlade) {
  EXPECT_TRUE(
      nanommo::ParseSkills(
          "quest_done { art { kind: SURGE at: TARGET for_ms: 9 size: 4 } }")
          .ok());
  EXPECT_EQ(
      nanommo::ParseSkills(
          "quest_done { art { kind: SURGE at: BLADE for_ms: 9 size: 4 } }")
          .status()
          .message(),
      "the finished quest has an art at a place that it doesn't have");
}

TEST(Skills, RefusesALetterOfArtTheTableHasnt) {
  auto with = [](std::string_view letter) {
    return nanommo::ParseSkills(absl::StrCat(
        "skills { id: 1 name: \"Psi Cut\" level: 1 effect { cast_ms: 900 } "
        "look { art { kind: LETTER for_ms: 300 letter: \"",
        letter, "\" } } }"));
  };
  EXPECT_TRUE(with("Ψ").ok());
  EXPECT_EQ(with("Q").status().message(),
            "the Psi Cut writes a letter \"Q\" that isn't one of the glyphs");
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

TEST(Skills, RefusesSpotsThatDontLeadHomeInTime) {
  auto with = [](std::string_view spots) {
    return std::string(nanommo::ParseSkills(
                           absl::StrCat("skills { id: 1 name: \"Flash\" level: "
                                        "1 effect { cast_ms: 900 } look { ",
                                        spots, " } }"))
                           .status()
                           .message());
  };
  EXPECT_EQ(with("spots { at_ms: 100 } spots { at_ms: 800 home: true }"), "");
  EXPECT_EQ(with("spots { at_ms: 300 } spots { at_ms: 200 home: true }"),
            "the Flash's spots go back in time or past its end");
  EXPECT_EQ(with("spots { at_ms: 300 } spots { at_ms: 901 home: true }"),
            "the Flash's spots go back in time or past its end");
  EXPECT_EQ(with("spots { at_ms: 300 }"),
            "the Flash's last spot, and no other, is home");
  EXPECT_EQ(with("spots { at_ms: 300 home: true } spots { at_ms: 400 home: "
                 "true }"),
            "the Flash's last spot, and no other, is home");
}

TEST(Skills, RefusesHopsWithoutASpotForEachBlow) {
  auto with = [](std::string_view effect) {
    return std::string(
        nanommo::ParseSkills(
            absl::StrCat(
                "skills { id: 1 name: \"Skip\" level: 1 effect { cast_ms: 900 "
                "hops: true blows { at_ms: 200 } blows { at_ms: 400 } ",
                effect,
                " } look { spots { at_ms: 100 } spots { at_ms: 300 } spots { "
                "at_ms: 800 home: true } } }"))
            .status()
            .message());
  };
  EXPECT_EQ(with(""), "");
  EXPECT_EQ(with("blows { at_ms: 500 }"),
            "the Skip hops for 3 blows with 3 spots");
  EXPECT_EQ(with("all: true"),
            "the Skip hops, which goes with a target and damage alone");
}

TEST(Skills, HopsFromTheTargetOnThroughThoseInReach) {
  std::vector<std::optional<uint32_t>> hops;
  hops.reserve(5);
  for (int blow = 0; blow < 5; ++blow) {
    hops.push_back(nanommo::HopAt({2, 5, 9}, 5, blow));
  }
  EXPECT_EQ(hops, (std::vector<std::optional<uint32_t>>{5, 9, 2, 5, 9}));
  EXPECT_EQ(nanommo::HopAt({2, 9}, 5, 0), 2u);
  EXPECT_EQ(nanommo::HopAt({}, 5, 0), std::nullopt);
}

TEST(Skills, ReplacesARemovedSkillOnce) {
  auto with = [](std::string_view more) {
    return nanommo::ParseSkills(absl::StrCat(
        "skills { id: 1 name: \"Cyclone\" level: 1 replaces: 4 }", more));
  };
  const absl::StatusOr<nanommo::SkillTable> skills = with("");
  ASSERT_TRUE(skills.ok()) << skills.status();
  EXPECT_EQ(skills->replaced, (std::map<uint32_t, uint32_t>{{4, 1}}));
  EXPECT_EQ(
      with("skills { id: 4 name: \"Whirlwind\" level: 1 }").status().message(),
      "the Cyclone replaces skill 4, which is still there or replaced "
      "already");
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

TEST(Skills, RefusesAnEmoteForAPetThatDoesntNameIt) {
  auto with = [](std::string_view fields) {
    return nanommo::ParseEmotes(
               absl::StrCat(
                   "emotes { id: 6 name: \"pet\" move { keys { at_ms: 100 } } ",
                   fields, " }"))
        .status();
  };
  EXPECT_TRUE(with("says: \"$0 pets their $1.\" needs_pet: true").ok());
  EXPECT_EQ(with("says: \"$0 kneels.\" needs_pet: true").message(),
            "the pet emote doesn't name the pet, as $1");
  EXPECT_EQ(with("says: \"$0 pets their $1.\"").message(),
            "the pet emote names a pet, which it doesn't need");
}
