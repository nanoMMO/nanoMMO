#include "client/net/strolls.h"

#include <cmath>
#include <cstdint>

#include <gtest/gtest.h>

#include "common/protocol/nanommo.pb.h"

namespace {

nanommo::protocol::World With(int32_t x_cm, int32_t to_x_cm,
                              uint32_t arrives_in) {
  nanommo::protocol::World world;
  nanommo::protocol::Npc& npc = *world.add_npcs();
  npc.set_id(1);
  npc.set_x_cm(x_cm);
  npc.set_to_x_cm(to_x_cm);
  npc.set_arrives_in(arrives_in);
  return world;
}

float Drawn(nanommo::Strolls& strolls, nanommo::protocol::World world,
            double now) {
  strolls.Show(world, now);
  return world.npcs(0).drawn_x();
}

}  // namespace

TEST(Strolls, WalksALegAndStopsAtItsEnd) {
  nanommo::Strolls strolls;
  const nanommo::protocol::World world = With(100, 300, 2000);
  EXPECT_FLOAT_EQ(Drawn(strolls, world, 10.0), 1.0f);
  EXPECT_FLOAT_EQ(Drawn(strolls, world, 11.0), 2.5f);
  EXPECT_FLOAT_EQ(Drawn(strolls, world, 12.1), 4.0f);
  nanommo::protocol::World shown = world;
  strolls.Show(shown, 12.1);
  EXPECT_GT(shown.npcs(0).arrives_in(), 0u);
  shown = world;
  strolls.Show(shown, 12.3);
  EXPECT_EQ(shown.npcs(0).arrives_in(), 0u);
  EXPECT_FLOAT_EQ(shown.npcs(0).drawn_x(), 4.0f);
}

TEST(Strolls, EasesASmallGapAndJumpsOverALongOne) {
  nanommo::Strolls strolls;
  Drawn(strolls, With(0, 200, 2000), 10.0);
  EXPECT_FLOAT_EQ(Drawn(strolls, With(0, 200, 2000), 11.0), 1.0f);
  const nanommo::protocol::World next = With(120, 80, 800);
  EXPECT_FLOAT_EQ(Drawn(strolls, next, 11.0), 1.0f);
  const float later = Drawn(strolls, next, 11.4);
  EXPECT_GT(later, 1.4f);
  EXPECT_LT(later, 1.6f);
  EXPECT_NEAR(Drawn(strolls, next, 13.0), 2.0f, 0.001f);
  EXPECT_FLOAT_EQ(Drawn(strolls, With(900, 0, 0), 13.0), 9.0f);
}
