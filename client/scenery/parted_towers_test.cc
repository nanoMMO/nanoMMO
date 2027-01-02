#include "client/scenery/parted_towers.h"

#include <array>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/scenery/towers.h"
#include "common/protocol/nanommo.pb.h"

namespace {

using nanommo::Figure;
using nanommo::PartedTowers;

// Looks along z at a player 12 m ahead.
constexpr Camera3D kCamera{.position = {0.0f, 5.0f, 0.0f},
                           .target = {0.0f, 1.2f, 12.0f},
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 45.0f,
                           .projection = CAMERA_PERSPECTIVE};

Figure TowerAt(float x, float z) {
  Figure tower{.monster = true};
  tower.position = {x, 0.0f, z};
  tower.height = 6.0f;
  tower.tower = true;
  return tower;
}

TEST(PartedTowers, AreThoseBetweenTheCameraAndThePlayer) {
  Figure other = TowerAt(0.0f, 7.0f);
  other.tower = false;
  const std::array<Figure, 4> figures = {
      TowerAt(0.0f, 7.0f), TowerAt(9.0f, 7.0f), TowerAt(0.0f, 19.0f), other};
  PartedTowers parted;
  parted.Pick(kCamera, figures);
  EXPECT_TRUE(parted.Has(figures[0]));
  EXPECT_FALSE(parted.Has(figures[1]));
  EXPECT_FALSE(parted.Has(figures[2]));
  EXPECT_FALSE(parted.Has(figures[3]));

  parted.Clear();
  EXPECT_TRUE(parted.empty());
}

TEST(PartedTowers, LeaveOutThoseThatFall) {
  std::array<Figure, 2> figures = {TowerAt(0.0f, 7.0f), TowerAt(0.0f, 7.0f)};
  figures[0].to = nanommo::protocol::MOTION_DEAD;
  figures[1].dissolve = 0.2f;
  PartedTowers parted;
  parted.Pick(kCamera, figures);
  EXPECT_TRUE(parted.empty());
}

}  // namespace
