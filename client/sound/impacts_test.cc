#include "client/sound/impacts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

#include "client/sound/swings.h"
#include "client/sound/synth.h"

namespace {

using nanommo::Samples;

bool Finite(const Samples& samples) {
  return std::ranges::all_of(
      samples, [](float sample) { return std::isfinite(sample); });
}

float PeakFrom(const Samples& samples, float seconds) {
  const auto from =
      std::min(static_cast<std::ptrdiff_t>(nanommo::SamplesIn(seconds)),
               std::ssize(samples));
  return nanommo::Peak(Samples(samples.begin() + from, samples.end()));
}

}  // namespace

TEST(Impacts, OfEachWeaponOnEachMaterialStartAtOnceAndMakeWayForTheNext) {
  for (const nanommo::Arm arm : nanommo::kArms) {
    for (const nanommo::monsters::Material material :
         {nanommo::monsters::BONE, nanommo::monsters::PLATE,
          nanommo::monsters::STONE}) {
      for (const nanommo::Weight weight : nanommo::kWeights) {
        const Samples impact = nanommo::Impact(arm, material, weight, 5);
        ASSERT_TRUE(Finite(impact));
        EXPECT_NEAR(nanommo::Peak(impact), 0.9f, 0.01f);
        const Samples start(impact.begin(),
                            impact.begin() + nanommo::SamplesIn(0.02f));
        EXPECT_GT(nanommo::Peak(start), 0.6f);
        EXPECT_LT(PeakFrom(impact, 0.4f), 0.1f)
            << static_cast<int>(arm) << " on " << static_cast<int>(material);
      }
    }
  }
}

TEST(Impacts, DifferFromTakeToTake) {
  const auto take = [](uint32_t seed) {
    return nanommo::Impact(nanommo::Arm::kSword, nanommo::monsters::BONE,
                           nanommo::Weight::kLight, seed);
  };

  EXPECT_EQ(take(1), take(1));
  EXPECT_NE(take(1), take(2));
}

TEST(Swings, PeakWhereTheySay) {
  for (const nanommo::Arm arm : nanommo::kArms) {
    const Samples swing = nanommo::Swing(arm, 3);
    ASSERT_TRUE(Finite(swing));
    const auto top = std::ranges::max_element(
        swing, {}, [](float sample) { return std::abs(sample); });
    EXPECT_NEAR(static_cast<float>(top - swing.begin()) / nanommo::kRate,
                nanommo::kSwingPeak, 0.045f);
  }
}

TEST(Impacts, KnowTheClassOfAWeapon) {
  nanommo::items::Look sword;
  sword.mutable_sword();
  sword.set_length(1.0f);
  EXPECT_EQ(nanommo::ArmOf(sword), nanommo::Arm::kSword);
  sword.set_length(1.8f);
  EXPECT_EQ(nanommo::ArmOf(sword), nanommo::Arm::kGreatsword);
  nanommo::items::Look maul;
  maul.mutable_mace();
  EXPECT_EQ(nanommo::ArmOf(maul), nanommo::Arm::kHammer);
}
