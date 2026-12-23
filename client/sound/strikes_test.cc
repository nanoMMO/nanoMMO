#include "client/sound/strikes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gtest/gtest.h"

#include "client/sound/synth.h"
#include "common/content/content.h"
#include "common/content/skills.h"

namespace {

using nanommo::Arm;
using nanommo::Manner;
using nanommo::Samples;
using nanommo::Stereo;

const nanommo::Content& Data() {
  static const nanommo::Content content =
      nanommo::ReadContent(NANOMMO_CONTENT).value();
  return content;
}

const nanommo::skills::Skill& Named(const std::string& name) {
  for (const auto& [id, skill] : Data().skills.by_id) {
    if (skill.name() == name) {
      return skill;
    }
  }
  ADD_FAILURE() << "no skill " << name;
  return Data().skills.by_id.begin()->second;
}

std::vector<const nanommo::skills::Skill*> Heard() {
  std::vector<const nanommo::skills::Skill*> heard;
  for (const auto* table : {&Data().skills.by_id, &Data().skills.designs}) {
    for (const auto& [id, skill] : *table) {
      if (!skill.look().fx().empty()) {
        heard.push_back(&skill);
      }
    }
  }
  return heard;
}

Samples Part(const Samples& samples, float from, float to) {
  const auto at = [&](float seconds) {
    return samples.begin() +
           std::min<std::ptrdiff_t>(nanommo::SamplesIn(seconds),
                                    std::ssize(samples));
  };
  return {at(from), at(to)};
}

float ShakeOf(const nanommo::skills::Skill& skill) {
  for (const nanommo::skills::Fx& fx : skill.look().fx()) {
    if (fx.kind() == nanommo::skills::Fx::SHAKE) {
      return static_cast<float>(fx.from_ms()) / 1000.0f;
    }
  }
  return 0.0f;
}

}  // namespace

TEST(Strikes, StayUnderTheTopAndStartAndEndAtRest) {
  for (const nanommo::skills::Skill* skill : Heard()) {
    for (const Arm arm : nanommo::kArms) {
      if (arm != Arm::kSword && !skill->effect().weapon()) {
        continue;
      }
      for (const bool target : {false, true}) {
        const Stereo sound = nanommo::SkillSound(
            *skill, {.arm = arm, .target = target, .run = 1.0f}, 3);
        ASSERT_EQ(sound.left.size(), sound.right.size());
        for (const Samples* side : {&sound.left, &sound.right}) {
          ASSERT_FALSE(side->empty()) << skill->name();
          EXPECT_LT(nanommo::Peak(*side), 1.0f) << skill->name();
          EXPECT_NEAR(side->front(), 0.0f, 0.001f) << skill->name();
          EXPECT_NEAR(side->back(), 0.0f, 0.001f) << skill->name();
        }
      }
    }
  }
}

TEST(Strikes, SoundTheSameFromTheSameSeed) {
  const nanommo::skills::Skill& skill = Named("Skyrend");
  EXPECT_EQ(nanommo::SkillSound(skill, {}, 5).left,
            nanommo::SkillSound(skill, {}, 5).left);
  EXPECT_NE(nanommo::SkillSound(skill, {}, 5).left,
            nanommo::SkillSound(skill, {}, 6).left);
}

TEST(Strikes, EndARunOfSwingsOnTheLoudestAndTheLongest) {
  for (const Arm arm : nanommo::kArms) {
    const Samples first =
        nanommo::SkillSound(Named("Strike"), {.arm = arm, .run = 0.0f}, 1).left;
    const Samples second =
        nanommo::SkillSound(Named("Return Cut"), {.arm = arm, .run = 0.5f}, 1)
            .left;
    const Samples last =
        nanommo::SkillSound(Named("Overhead Cut"), {.arm = arm, .run = 1.0f}, 1)
            .left;
    EXPECT_GT(nanommo::Loudness(second), nanommo::Loudness(first));
    EXPECT_GT(nanommo::Loudness(last), nanommo::Loudness(second) + 0.5f);
    EXPECT_GT(last.size() - nanommo::SamplesIn(0.81f),
              second.size() - nanommo::SamplesIn(0.495f));
  }
}

TEST(Strikes, EndAFlurryOnTheLoudestCut) {
  const nanommo::skills::Skill& flurry = Named("Tempest Flurry");
  const Samples sound = nanommo::SkillSound(flurry, {}, 1).left;
  const std::vector<float> blows = nanommo::BlowsOf(flurry);
  ASSERT_EQ(blows.size(), 9u);
  const float last =
      nanommo::Loudness(Part(sound, blows.back(), blows.back() + 0.13f));
  for (std::size_t i = 0; i + 1 < blows.size(); ++i) {
    EXPECT_GT(last, nanommo::Loudness(Part(sound, blows[i], blows[i] + 0.13f)) +
                        2.0f);
  }
}

TEST(Strikes, GoQuietRightBeforeTheBlowThatShakesTheCamera) {
  for (const char* name : {"Overhead Cut", "Earthsplitter", "Frost Nova",
                           "Phantom Rush", "Skyrend", "Severing Moon"}) {
    const nanommo::skills::Skill& skill = Named(name);
    const float shake = ShakeOf(skill);
    const Samples sound = nanommo::SkillSound(skill, {}, 1).left;
    const float before =
        nanommo::Peak(Part(sound, shake - 0.022f, shake - 0.002f));
    const float swell = nanommo::Peak(Part(sound, shake - 0.1f, shake - 0.03f));
    const float blow = nanommo::Peak(Part(sound, shake, shake + 0.05f));
    EXPECT_LT(before, 0.02f) << name;
    EXPECT_GT(swell, 0.05f) << name;
    EXPECT_GT(blow, 0.5f) << name;
  }
}

TEST(Strikes, AreAboutAsLoudAsEachOther) {
  float softest = 0.0f;
  float loudest = -100.0f;
  for (const nanommo::skills::Skill* skill : Heard()) {
    if (skill->effect().weapon() || skill->effect().damage() == 0) {
      continue;
    }
    const float loudness =
        nanommo::Loudness(nanommo::SkillSound(*skill, {}, 2).left);
    softest = std::min(softest, loudness);
    loudest = std::max(loudest, loudness);
  }
  EXPECT_LT(loudest - softest, 2.5f);
}

TEST(Strikes, KnowWhatAPlayerHoldsAndWhatAMonsterIsMadeOf) {
  const auto arm = [](uint32_t item) {
    return nanommo::ArmOf(Data().items.by_id.at(item).look());
  };
  EXPECT_EQ(arm(1), Arm::kSword);
  EXPECT_EQ(arm(23), Arm::kGreatsword);
  EXPECT_EQ(arm(24), Arm::kSpear);
  EXPECT_EQ(arm(25), Arm::kAxe);
  EXPECT_EQ(arm(26), Arm::kHammer);
  EXPECT_EQ(arm(27), Arm::kStaff);
  EXPECT_EQ(arm(38), Arm::kSword);
  int bone = 0;
  int shell = 0;
  int stone = 0;
  for (const auto& [id, kind] : Data().monsters.kinds) {
    const nanommo::Substance substance = nanommo::SubstanceOf(kind.look());
    bone += substance == nanommo::Substance::kBone ? 1 : 0;
    shell += substance == nanommo::Substance::kShell ? 1 : 0;
    stone += substance == nanommo::Substance::kStone ? 1 : 0;
  }
  EXPECT_GE(bone, 7);
  EXPECT_GE(shell, 5);
  EXPECT_EQ(stone, 1);
}

TEST(Loudness, FollowsTheStandardWithinHalfADecibel) {
  Samples tone(nanommo::kRate);
  nanommo::Oscillator oscillator;
  for (float& sample : tone) {
    sample = oscillator.Next(997.0f);
  }
  EXPECT_NEAR(nanommo::Loudness(tone), 0.0f, 0.5f);
  for (float& sample : tone) {
    sample *= 0.1f;
  }
  EXPECT_NEAR(nanommo::Loudness(tone), -20.0f, 0.5f);
}
