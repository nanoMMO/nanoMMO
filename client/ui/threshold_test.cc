#include "client/ui/threshold.h"

#include <cstdint>
#include <optional>

#include "gtest/gtest.h"

#include "common/terrain/lands.h"

namespace {
constexpr float kFrame = 1.0f / 60.0f;
constexpr int kMeadows = 0;

const nanommo::Gate& FirstGate() { return *nanommo::GateBetween(kMeadows, 1); }

nanommo::Place Beside(const nanommo::Gate& gate, float away) {
  return {.x = gate.place.x, .z = gate.place.z + away};
}

std::optional<uint32_t> Stay(nanommo::Threshold& threshold, nanommo::Place at,
                             float seconds) {
  std::optional<uint32_t> asked;
  for (float time = 0.0f; time < seconds; time += kFrame) {
    if (const std::optional<uint32_t> to =
            threshold.Update(kFrame, kMeadows, at, false)) {
      EXPECT_FALSE(asked.has_value());
      asked = to;
    }
  }
  return asked;
}

}  // namespace

TEST(Threshold, OffersTheGateInReachAndWaitsToBeAsked) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  EXPECT_FALSE(Stay(threshold, Beside(gate, 4.0f), 1.0f).has_value());
  EXPECT_FALSE(threshold.Offered(false).has_value());

  EXPECT_FALSE(Stay(threshold, gate.place, 5.0f).has_value());
  EXPECT_EQ(threshold.Offered(false), gate.to);
  EXPECT_FALSE(threshold.taken());
}

TEST(Threshold, LeavesTheKeyToLootInReach) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, gate.place, kFrame);
  EXPECT_FALSE(threshold.Offered(true).has_value());
  EXPECT_EQ(threshold.Offered(false), gate.to);

  threshold.Ask(gate);
  EXPECT_TRUE(threshold.taken());
}

TEST(Threshold, AsksTheServerOnceAfterTheMagicTookThePlayer) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, gate.place, kFrame);
  threshold.Ask(gate);
  threshold.Ask(gate);
  EXPECT_TRUE(threshold.taken());
  EXPECT_FALSE(threshold.Offered(false).has_value());

  EXPECT_FALSE(Stay(threshold, gate.place, nanommo::Threshold::kTaking - 0.1f)
                   .has_value());
  EXPECT_EQ(Stay(threshold, gate.place, 0.2f), gate.to);
  EXPECT_TRUE(threshold.taken());
}

TEST(Threshold, GivesThePlayerBackAfterARefusal) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, gate.place, kFrame);
  threshold.Ask(gate);
  EXPECT_EQ(
      Stay(threshold, gate.place,
           nanommo::Threshold::kTaking + nanommo::Threshold::kPatience + 0.1f),
      gate.to);
  EXPECT_FALSE(threshold.taken());
  EXPECT_EQ(threshold.Offered(false), gate.to);
}

TEST(Threshold, WalksUpToAGateThatWasAskedForFromAfar) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, Beside(gate, 9.0f), kFrame);
  threshold.Ask(gate);
  EXPECT_FALSE(Stay(threshold, Beside(gate, 5.0f), 2.0f).has_value());
  EXPECT_FALSE(threshold.taken());
  EXPECT_EQ(Stay(threshold, Beside(gate, 2.0f), 1.0f), gate.to);
}

TEST(Threshold, ForgetsAGateOnceTheWalkIsGivenUp) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, Beside(gate, 9.0f), kFrame);
  threshold.Ask(gate);
  threshold.Cancel();
  EXPECT_FALSE(Stay(threshold, gate.place, 2.0f).has_value());
  EXPECT_FALSE(threshold.taken());
}

TEST(Threshold, StartsOverForTheDeadAndInAnotherLand) {
  nanommo::Threshold threshold;
  const nanommo::Gate& gate = FirstGate();
  Stay(threshold, gate.place, kFrame);
  threshold.Ask(gate);
  threshold.Update(kFrame, kMeadows, gate.place, true);
  EXPECT_FALSE(threshold.taken());
  EXPECT_FALSE(threshold.Offered(false).has_value());

  Stay(threshold, gate.place, kFrame);
  threshold.Ask(gate);
  const nanommo::Place there = nanommo::Arrival(gate, 0.0f);
  threshold.Update(kFrame, gate.to, there, false);
  EXPECT_FALSE(threshold.taken());
  EXPECT_FALSE(threshold.Offered(false).has_value());
}
