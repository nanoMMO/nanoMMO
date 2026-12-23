#include "client/sound/impacts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

#include "client/sound/swings.h"
#include "client/sound/synth.h"
#include "common/content/content.h"

namespace {

using nanommo::Arm;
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
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto arm = [&](uint32_t item) {
    return nanommo::ArmOf(content.items.by_id.at(item).look());
  };
  EXPECT_EQ(arm(1), Arm::kSword);
  EXPECT_EQ(arm(23), Arm::kGreatsword);
  EXPECT_EQ(arm(24), Arm::kSpear);
  EXPECT_EQ(arm(25), Arm::kAxe);
  EXPECT_EQ(arm(26), Arm::kHammer);
  EXPECT_EQ(arm(27), Arm::kStaff);
  EXPECT_EQ(arm(38), Arm::kSword);
}
