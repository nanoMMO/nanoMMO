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

std::vector<float> HitTimes(const nanommo::skills::Skill& skill) {
  std::vector<float> times;
  for (const nanommo::skills::Blow& blow : skill.effect().blows()) {
    times.push_back(static_cast<float>(blow.at_ms()) / 1000.0f);
  }
  return times.empty() ? std::vector<float>{nanommo::FirstCut(skill)} : times;
}

Samples Whole(const nanommo::skills::Skill& skill, const Manner& manner,
              uint32_t seed) {
  Samples whole = nanommo::CastSound(skill, manner, seed).left;
  const std::vector<float> times = HitTimes(skill);
  for (std::size_t beat = 0; beat < times.size(); ++beat) {
    nanommo::Mix(
        whole,
        nanommo::HitSound(skill, manner, static_cast<int>(beat), seed).left,
        times[beat]);
  }
  return whole;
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
        const Manner manner = {.arm = arm, .target = target, .run = 1.0f};
        std::vector<Stereo> sounds = {nanommo::CastSound(*skill, manner, 3)};
        for (std::size_t beat = 0; beat < HitTimes(*skill).size(); ++beat) {
          sounds.push_back(
              nanommo::HitSound(*skill, manner, static_cast<int>(beat), 3));
        }
        if (target) {
          EXPECT_EQ(sounds.back().left.empty(), !nanommo::Bladed(*skill))
              << skill->name();
        }
        for (const Stereo& sound : sounds) {
          ASSERT_EQ(sound.left.size(), sound.right.size());
          for (const Samples* side : {&sound.left, &sound.right}) {
            if (side->empty()) {
              continue;
            }
            EXPECT_LT(nanommo::Peak(*side), 1.0f) << skill->name();
            EXPECT_NEAR(side->front(), 0.0f, 0.001f) << skill->name();
            EXPECT_NEAR(side->back(), 0.0f, 0.001f) << skill->name();
          }
        }
      }
    }
  }
}

TEST(Strikes, SoundTheSameFromTheSameSeed) {
  const nanommo::skills::Skill& skill = Named("Skyrend");
  EXPECT_EQ(nanommo::CastSound(skill, {}, 5).left,
            nanommo::CastSound(skill, {}, 5).left);
  EXPECT_NE(nanommo::CastSound(skill, {}, 5).left,
            nanommo::CastSound(skill, {}, 6).left);
}

TEST(Strikes, KeepTheClangOutOfASwing) {
  const nanommo::skills::Skill& strike = Named("Strike");
  const float cut = nanommo::FirstCut(strike);
  const Samples swing = nanommo::CastSound(strike, {}, 1).left;
  const Samples hit = nanommo::HitSound(strike, {}, 0, 1).left;

  EXPECT_LT(nanommo::Peak(Part(swing, cut, cut + 0.1f)),
            0.25f * nanommo::Peak(Part(hit, 0.0f, 0.1f)));
}

TEST(Strikes, EndARunOfSwingsOnTheLoudestAndTheLongest) {
  for (const Arm arm : nanommo::kArms) {
    const Samples first = Whole(Named("Strike"), {.arm = arm, .run = 0.0f}, 1);
    const Samples second =
        Whole(Named("Return Cut"), {.arm = arm, .run = 0.5f}, 1);
    const Samples last =
        Whole(Named("Overhead Cut"), {.arm = arm, .run = 1.0f}, 1);
    EXPECT_GT(nanommo::Loudness(second), nanommo::Loudness(first));
    EXPECT_GT(nanommo::Loudness(last), nanommo::Loudness(second) + 0.5f);
    EXPECT_GT(last.size() - nanommo::SamplesIn(0.81f),
              second.size() - nanommo::SamplesIn(0.495f));
  }
}

TEST(Strikes, EndAFlurryOnTheLoudestCut) {
  const nanommo::skills::Skill& flurry = Named("Tempest Flurry");
  const int hits = static_cast<int>(HitTimes(flurry).size());
  ASSERT_EQ(hits, 9);
  const auto loudness = [&](int beat) {
    return nanommo::Loudness(
        Part(nanommo::HitSound(flurry, {}, beat, 1).left, 0.0f, 0.13f));
  };
  for (int beat = 0; beat + 1 < hits; ++beat) {
    EXPECT_GT(loudness(hits - 1), loudness(beat) + 2.0f);
  }
}

TEST(Strikes, GoQuietRightBeforeTheBlowThatShakesTheCamera) {
  for (const char* name : {"Overhead Cut", "Earthsplitter", "Frost Nova",
                           "Phantom Rush", "Skyrend", "Severing Moon"}) {
    const nanommo::skills::Skill& skill = Named(name);
    const float shake = ShakeOf(skill);
    const Samples sound = Whole(skill, {}, 1);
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
    const float loudness = nanommo::Loudness(Whole(*skill, {}, 2));
    softest = std::min(softest, loudness);
    loudest = std::max(loudest, loudness);
  }
  EXPECT_LT(loudest - softest, 2.5f);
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
