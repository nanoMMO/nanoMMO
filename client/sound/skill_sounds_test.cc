#include "client/sound/skill_sounds.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

#include "gtest/gtest.h"

#include "client/sound/soundscape.h"
#include "client/sound/synth.h"
#include "common/content/content.h"
#include "common/content/skills.h"

namespace {

using nanommo::Cue;
using nanommo::Heard;
using nanommo::Samples;
using nanommo::SkillSounds;
using nanommo::SkillUse;
using nanommo::Stereo;
using nanommo::Substance;

constexpr uint32_t kThrust = 1;
constexpr uint32_t kTempestFlurry = 11;

const nanommo::Content& Data() {
  static const nanommo::Content content =
      nanommo::ReadContent(NANOMMO_CONTENT).value();
  return content;
}

SkillSounds& Sounds() {
  static SkillSounds sounds(Data().skills);
  return sounds;
}

double Energy(const Samples& samples) {
  double sum = 0.0;
  for (const float sample : samples) {
    sum += static_cast<double>(sample) * sample;
  }
  return sum;
}

double ShareBetween(const Samples& samples, float low, float high) {
  Samples band = samples;
  nanommo::Filter over;
  nanommo::Filter under;
  for (float& sample : band) {
    sample = under.Run(over.Run(sample, low).high, high).low;
  }
  return Energy(band) / Energy(samples);
}

std::vector<uint32_t> Fighting() {
  std::vector<uint32_t> ids;
  for (const auto& [id, skill] : Data().skills.by_id) {
    const nanommo::skills::Effect& effect = skill.effect();
    if (!skill.look().fx().empty() &&
        (effect.weapon() || effect.damage() > 0)) {
      ids.push_back(id);
    }
  }
  return ids;
}

}  // namespace

TEST(SkillSounds, AreTheSameEachTimeTheGameStarts) {
  const SkillSounds again(Data().skills);
  const std::vector<Stereo>& clips = Sounds().clips();
  ASSERT_EQ(again.clips().size(), clips.size());
  for (std::size_t i = 0; i < clips.size(); ++i) {
    EXPECT_EQ(again.clips()[i].left, clips[i].left);
    EXPECT_EQ(again.clips()[i].right, clips[i].right);
  }
}

TEST(SkillSounds, KnockOnTheFoeAtEachBlow) {
  const std::vector<Cue> cues = Sounds().CuesOf({.skill = kTempestFlurry,
                                                 .target = true,
                                                 .substance = Substance::kBone,
                                                 .yours = true},
                                                {});
  ASSERT_EQ(cues.size(), 10u);
  EXPECT_FLOAT_EQ(cues[0].in, 0.0f);
  EXPECT_NEAR(cues[1].in, 0.3f, 0.01f);
  EXPECT_NEAR(cues[9].in, 1.52f, 0.035f);
}

TEST(SkillSounds, PlayOthersQuieterAndDuller) {
  const Cue yours =
      Sounds().CuesOf({.skill = kThrust, .target = true, .yours = true}, {})[0];
  const Cue theirs = Sounds().CuesOf({.skill = kThrust, .target = true}, {})[0];
  EXPECT_LT(theirs.heard.volume, 0.75f * yours.heard.volume);
  const auto bright = [](const Cue& cue) {
    return ShareBetween(Sounds().clips()[cue.clip].left, 4000.0f, 16000.0f);
  };
  EXPECT_LT(bright(theirs), 0.5 * bright(yours));
}

TEST(SkillSounds, SoundADesignedSkillLikeItsPlainOne) {
  const auto [id, skill] = *Data().skills.designs.rbegin();
  ASSERT_NE(id & 0xFFu, 0u);
  const std::vector<Cue> cues =
      Sounds().CuesOf({.skill = id, .target = true, .yours = true}, {});
  ASSERT_EQ(cues.size(), 1u);
  EXPECT_FALSE(Sounds().clips()[cues[0].clip].left.empty());
}

TEST(SkillSounds, StartAMonstersSwingInTimeForItsBlow) {
  const std::vector<Cue> cues =
      Sounds().CuesOf({.skill = Data().skills.attack, .in = 0.15f}, {});
  ASSERT_EQ(cues.size(), 1u);
  EXPECT_FLOAT_EQ(cues[0].in, 0.15f);
}

TEST(SkillSounds, StayInCheckWhenTwentyFightAtOnce) {
  constexpr int kFighters = 20;
  constexpr float kSeconds = 5.0f;
  constexpr float kTurn = 1.25f;
  SkillSounds sounds(Data().skills);
  const std::vector<uint32_t> skills = Fighting();
  nanommo::Noise noise(11);
  struct Turn {
    float at;
    int fighter;
  };
  std::vector<Turn> turns;
  for (int fighter = 0; fighter < kFighters; ++fighter) {
    for (float at = kTurn * noise.Uniform(); at < kSeconds; at += kTurn) {
      turns.push_back({at, fighter});
    }
  }
  std::ranges::sort(turns, {}, &Turn::at);
  Samples mix;
  float now = 0.0f;
  for (const Turn& turn : turns) {
    sounds.Update(turn.at - now);
    now = turn.at;
    const bool yours = turn.fighter == 0;
    const float away = yours ? 0.0f : 2.0f + static_cast<float>(turn.fighter);
    const Heard heard =
        nanommo::Hear({away, 0.0f, 0.0f}, {}, {1.0f, 0.0f, 0.0f});
    const auto pick = static_cast<std::size_t>(
        noise.Uniform() * (static_cast<float>(skills.size()) - 0.01f));
    for (const Cue& cue : sounds.CuesOf({.skill = skills[pick],
                                         .target = true,
                                         .substance = Substance::kBone,
                                         .yours = yours},
                                        heard)) {
      nanommo::Mix(mix, sounds.clips()[cue.clip].left, turn.at + cue.in,
                   0.6875f * cue.heard.volume);
    }
  }
  EXPECT_LT(nanommo::Peak(mix), 1.6f);
  EXPECT_LT(ShareBetween(mix, 2500.0f, 5000.0f), 0.15);
}

TEST(Crowd, TurnsEachDownAsMoreJoinAndForgetsThem) {
  nanommo::Crowd crowd;
  EXPECT_FLOAT_EQ(crowd.Join(), 1.0f);
  const float second = crowd.Join();
  EXPECT_LT(second, 0.8f);
  EXPECT_LT(crowd.Join(), second);
  crowd.Update(10.0f);
  EXPECT_NEAR(crowd.Join(), 1.0f, 0.001f);
}
