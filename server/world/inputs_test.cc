#include "server/world/inputs.h"

#include <chrono>
#include <cstdint>

#include "gtest/gtest.h"

#include "common/protocol/clock.h"
#include "common/protocol/nanommo.pb.h"
#include "server/world/world.h"

namespace {
nanommo::protocol::Input Keys(uint32_t sequence, float x) {
  nanommo::protocol::Input input;
  input.set_sequence(sequence);
  input.set_x(x);
  return input;
}

}  // namespace

TEST(Inputs, NumberedKeysWaitForTheirTick) {
  nanommo::World world;
  world.Join(7, {.name = "alice"});
  nanommo::Inputs inputs;

  inputs.Take(world, 7, Keys(1, 1.0f));
  EXPECT_FLOAT_EQ(world.players().at(7).input_x, 0.0f);
  EXPECT_FALSE(inputs.acked(7).has_value());

  inputs.Apply([&world](uint32_t) { return &world; });
  EXPECT_FLOAT_EQ(world.players().at(7).input_x, 1.0f);
  EXPECT_EQ(inputs.acked(7), 1u);

  inputs.Leave(7);
  EXPECT_FALSE(inputs.acked(7).has_value());
}

TEST(Inputs, KeysNotNumberedGoAtOnceUntilNumberedOnesCome) {
  nanommo::World world;
  world.Join(7, {.name = "alice"});
  nanommo::Inputs inputs;

  inputs.Take(world, 7, Keys(0, 1.0f));
  EXPECT_FLOAT_EQ(world.players().at(7).input_x, 1.0f);

  inputs.Take(world, 7, Keys(1, 0.5f));
  inputs.Take(world, 7, Keys(0, -1.0f));
  EXPECT_FLOAT_EQ(world.players().at(7).input_x, 1.0f);
  inputs.Apply([&world](uint32_t) { return &world; });
  EXPECT_FLOAT_EQ(world.players().at(7).input_x, 0.5f);
}

TEST(Inputs, DrainsAQueueABurstLeftFull) {
  nanommo::World world;
  world.Join(7, {.name = "alice"});
  nanommo::Inputs inputs;

  uint32_t sequence = 0;
  for (; sequence < 3; ++sequence) {
    inputs.Take(world, 7, Keys(sequence + 1, 0.0f));
  }
  for (int tick = 0; tick < 3 * nanommo::Inputs::kSteadyTicks; ++tick) {
    inputs.Apply([&world](uint32_t) { return &world; });
    inputs.Take(world, 7, Keys(++sequence, 0.0f));
  }
  inputs.Apply([&world](uint32_t) { return &world; });
  EXPECT_EQ(inputs.acked(7), sequence);
}

TEST(Inputs, AClaimFurtherBackThanTheMostIsTheMost) {
  nanommo::World world;
  world.Join(7, {.name = "alice"});
  nanommo::Inputs inputs;
  uint32_t sequence = 0;
  const auto behind = [&](int64_t drawn) {
    nanommo::protocol::Input input = Keys(++sequence, 0.0f);
    input.set_drawn(drawn);
    inputs.Take(world, 7, input);
    inputs.Apply([&world](uint32_t) { return &world; });
    return world.players().at(7).behind;
  };

  const std::chrono::duration<double> believed =
      behind(nanommo::NowMicros() - 150'000);
  EXPECT_NEAR(believed.count(), 0.15, 0.01);
  EXPECT_EQ(behind(nanommo::NowMicros() - 1'000'000),
            nanommo::Inputs::kMostRewind);
  EXPECT_EQ(behind(nanommo::NowMicros() + 1'000'000),
            std::chrono::nanoseconds::zero());
  EXPECT_EQ(behind(0), std::chrono::nanoseconds::zero());
}
