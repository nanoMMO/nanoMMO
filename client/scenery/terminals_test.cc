#include "client/scenery/terminals.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/triangles.h"
#include "common/content/world.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Face;
using nanommo::Pane;
using nanommo::Terrain;

Terrain Meadows() {
  return Terrain(1,
                 nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
}

nanommo::world::Terminal Standing(uint32_t seed) {
  nanommo::world::Terminal terminal;
  terminal.set_x(70.0f);
  terminal.set_z(20.0f);
  terminal.set_facing(30.0f);
  terminal.set_seed(seed);
  terminal.set_lean(9.0f);
  terminal.set_sunk(0.2f);
  return terminal;
}

TEST(Terminals, StandAboutAsHighAsAPerson) {
  const Terrain terrain = Meadows();
  const float ground = terrain.Height(70.0f, 20.0f);
  for (uint32_t seed = 0; seed < 6; ++seed) {
    float highest = 0.0f;
    float widest = 0.0f;
    for (const Face& face : nanommo::BuildTerminal(terrain, Standing(seed))) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        ASSERT_TRUE(std::isfinite(corner.x + corner.y + corner.z));
        highest = std::max(highest, corner.y - ground);
        widest =
            std::max(widest, std::hypot(corner.x - 70.0f, corner.z - 20.0f));
      }
    }
    EXPECT_GT(highest, 1.2f) << seed;
    EXPECT_LT(highest, 2.1f) << seed;
    EXPECT_LT(widest, 2.6f) << seed;
  }
}

TEST(Terminals, HaveThePaneAtTheHeightOfAFace) {
  const Terrain terrain = Meadows();
  for (uint32_t seed = 0; seed < 3; ++seed) {
    const nanommo::world::Terminal terminal = Standing(seed);
    const Pane pane = nanommo::PaneOf(terrain, terminal);
    const float over = pane.middle.y - terrain.Height(70.0f, 20.0f);
    const float half = 0.5f * pane.high * pane.up.y;
    EXPECT_GT(over + half, 1.35f) << seed;
    EXPECT_LT(over - half, 1.35f) << seed;
    const float yaw = terminal.facing() * DEG2RAD;
    EXPECT_GT(pane.out.x * std::sin(yaw) - pane.out.z * std::cos(yaw), 0.7f)
        << seed;
  }
}

TEST(Terminals, ArePickedCloseByAlone) {
  const Terrain terrain = Meadows();
  nanommo::world::Land land;
  *land.add_terminals() = Standing(1);
  const float ground = terrain.Height(70.0f, 20.0f);
  const Ray ray{{70.0f, ground + 1.0f, 30.0f}, {0.0f, 0.0f, -1.0f}};
  EXPECT_EQ(nanommo::PickTerminal(terrain, land, ray, {70.0f, ground, 23.0f}),
            0);
  EXPECT_FALSE(
      nanommo::PickTerminal(terrain, land, ray, {70.0f, ground, 30.0f}));
  const Ray past{{75.0f, ground + 1.0f, 30.0f}, {0.0f, 0.0f, -1.0f}};
  EXPECT_FALSE(
      nanommo::PickTerminal(terrain, land, past, {70.0f, ground, 23.0f}));
}

TEST(Terminals, LightACellForAMomentInAFewMinutes) {
  const nanommo::world::Terminal terminal = Standing(4);
  int lit = 0;
  constexpr int kSteps = 17000;
  for (int k = 0; k < kSteps; ++k) {
    lit += nanommo::LitCell(terminal, 0.1 * k) ? 1 : 0;
  }
  EXPECT_GT(lit, 40);
  EXPECT_LT(lit, 100);
}

}  // namespace
