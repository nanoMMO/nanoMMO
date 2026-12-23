#include "client/sound/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include "gtest/gtest.h"

#include "client/sound/synth.h"
#include "client/sound/takes.h"

namespace {

using nanommo::kRate;
using nanommo::Mixer;
using nanommo::Role;
using nanommo::Samples;
using nanommo::Shot;
using nanommo::Stereo;
using nanommo::Take;

Take Tone(float level, float seconds = 1.0f) {
  Samples samples(static_cast<std::size_t>(nanommo::SamplesIn(seconds)));
  for (std::size_t i = 0; i < samples.size(); ++i) {
    samples[i] = level * std::sin(2.0f * std::numbers::pi_v<float> * 200.0f *
                                  static_cast<float>(i) / kRate);
  }
  return nanommo::Pack({.left = samples});
}

Stereo Filled(Mixer& mixer, float seconds) {
  const auto length = static_cast<std::size_t>(nanommo::SamplesIn(seconds));
  Stereo mix = {.left = Samples(length), .right = Samples(length)};
  mixer.Fill(mix.left, mix.right);
  return mix;
}

float PeakBetween(const Samples& samples, float from, float to) {
  const Samples part(samples.begin() + nanommo::SamplesIn(from),
                     samples.begin() + nanommo::SamplesIn(to));
  return nanommo::Peak(part);
}

constexpr float kLatency = 0.003f;

}  // namespace

TEST(Mixer, KeepsEachPartUnderItsCap) {
  Mixer mixer;
  const Take take = Tone(0.2f);
  for (int i = 0; i < 30; ++i) {
    mixer.Play({.take = take, .role = Role::kSkill});
    mixer.Play({.take = take, .role = Role::kStep});
    mixer.Play({.take = take, .role = Role::kHit});
  }

  Filled(mixer, 0.05f);

  EXPECT_EQ(mixer.Count(Role::kSkill), Mixer::MostOf(Role::kSkill));
  EXPECT_EQ(mixer.Count(Role::kStep), Mixer::MostOf(Role::kStep));
  EXPECT_EQ(mixer.Count(Role::kHit), Mixer::MostOf(Role::kHit));
}

TEST(Mixer, PlaysYourBlowThoughTheVoicesAreTaken) {
  Mixer mixer;
  const Take take = Tone(0.2f, 3.0f);
  for (std::size_t role = 0; role < nanommo::kRoles; ++role) {
    if (static_cast<Role>(role) == Role::kYourHit) {
      continue;
    }
    for (int i = 0; i < 10; ++i) {
      mixer.Play({.take = take, .role = static_cast<Role>(role)});
    }
  }
  Filled(mixer, 0.05f);
  EXPECT_EQ(mixer.Count(), Mixer::kVoices);

  mixer.Play({.take = take, .role = Role::kYourHit, .volume = 0.1f});
  Filled(mixer, 0.05f);

  EXPECT_EQ(mixer.Count(Role::kYourHit), 1u);
  EXPECT_LE(mixer.Count(), Mixer::kVoices);
}

TEST(Mixer, LeavesAStepOutWhenTheVoicesAreTaken) {
  Mixer mixer;
  const Take take = Tone(0.2f, 3.0f);
  for (std::size_t role = 0; role + 1 < nanommo::kRoles; ++role) {
    for (int i = 0; i < 10; ++i) {
      mixer.Play({.take = take, .role = static_cast<Role>(role)});
    }
  }
  Filled(mixer, 0.05f);

  mixer.Play({.take = take, .role = Role::kStep});
  Filled(mixer, 0.05f);

  EXPECT_EQ(mixer.Count(Role::kStep), 0u);
}

TEST(Mixer, PlaysTheBlowsOfACrowdOnOneAnimalAsOne) {
  Mixer mixer;
  const Take take = Tone(0.2f);
  for (int i = 0; i < 5; ++i) {
    mixer.Play({.take = take, .role = Role::kHit, .group = 7});
  }
  mixer.Play({.take = take, .role = Role::kHit, .group = 8});
  Filled(mixer, 0.1f);
  EXPECT_EQ(mixer.Count(Role::kHit), 2u);

  mixer.Play({.take = take, .role = Role::kHit, .group = 7});
  Filled(mixer, 0.01f);

  EXPECT_EQ(mixer.Count(Role::kHit), 3u);
}

TEST(Mixer, TurnsTheRestDownForAMomentUnderYourBlow) {
  Mixer mixer;
  const Take blow = Tone(0.0001f, 0.05f);
  mixer.Play({.take = Tone(0.2f, 3.0f), .role = Role::kSkill});
  const float before = PeakBetween(Filled(mixer, 0.5f).left, 0.3f, 0.5f);

  mixer.Play({.take = blow, .role = Role::kYourHit});
  const Samples after = Filled(mixer, 1.0f).left;

  EXPECT_LT(PeakBetween(after, 0.02f, 0.06f), 0.75f * before);
  EXPECT_NEAR(PeakBetween(after, 0.7f, 1.0f), before, 0.03f * before);
}

TEST(Mixer, StaysUnderItsCeilingWithoutTurningASingleBlowDown) {
  Mixer loud;
  for (int i = 0; i < 6; ++i) {
    loud.Play({.take = Tone(0.9f), .role = Role::kYourHit});
  }
  const Stereo mix = Filled(loud, 0.5f);
  EXPECT_LE(nanommo::Peak(mix.left), Mixer::kCeiling);
  EXPECT_LE(nanommo::Peak(mix.right), Mixer::kCeiling);
  EXPECT_GT(nanommo::Peak(mix.left), 0.8f * Mixer::kCeiling);

  Mixer single;
  single.Play({.take = Tone(0.5f), .role = Role::kYourHit});
  EXPECT_NEAR(PeakBetween(Filled(single, 0.5f).left, 0.0f, 0.02f), 0.5f, 0.02f);
}

TEST(Mixer, StartsAShotAtItsMomentAndPansIt) {
  Mixer mixer;
  mixer.Play({.take = Tone(0.5f), .in = 0.2f, .pan = 1.0f});

  const Stereo mix = Filled(mixer, 0.4f);

  EXPECT_FLOAT_EQ(PeakBetween(mix.right, 0.0f, 0.2f), 0.0f);
  EXPECT_GT(PeakBetween(mix.right, 0.2f, 0.2f + kLatency + 0.005f), 0.3f);
  EXPECT_LT(PeakBetween(mix.left, 0.2f, 0.215f), 0.01f);
}

TEST(Mixer, FallsSilentOnceTheShotsAreOver) {
  Mixer mixer;
  mixer.set_space(nanommo::Space::kHall);
  mixer.Play({.take = Tone(0.5f, 0.1f), .role = Role::kYourHit});
  Filled(mixer, 1.5f);

  EXPECT_EQ(mixer.Count(), 0u);
  EXPECT_LT(nanommo::Peak(Filled(mixer, 0.5f).left), 0.001f);
}

TEST(Mixer, PlaysADryStereoTakeAsItIs) {
  Mixer mixer;
  const Samples left(4410, 0.5f);
  const Samples right(4410, -0.25f);
  mixer.Play({.take = nanommo::Pack({.left = left, .right = right}),
              .away = 30.0f,
              .dry = true});

  const Stereo mix = Filled(mixer, 0.5f);

  const auto middle = static_cast<std::size_t>(nanommo::SamplesIn(0.05f));
  EXPECT_NEAR(mix.left[middle], 0.5f, 0.001f);
  EXPECT_NEAR(mix.right[middle], -0.25f, 0.001f);
  EXPECT_FLOAT_EQ(PeakBetween(mix.left, 0.11f, 0.5f), 0.0f);
}
