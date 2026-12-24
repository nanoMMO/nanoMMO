#include "client/ui/looks/crystal.h"

#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"

namespace {

using nanommo::Figure;
using nanommo::looks::Crystal;

constexpr float kFrame = 1.0f / 60.0f;

Figure Monster(uint32_t id, float x = 0.0f) {
  Figure figure;
  figure.id = id;
  figure.monster = true;
  figure.position = {x, 0.0f, 0.0f};
  return figure;
}

}  // namespace

TEST(Crystals, HangsOverTheTargetAlone) {
  Crystal crystal;
  const std::vector<Figure> figures = {Monster(1), Monster(2, 5.0f)};
  crystal.Follow(figures, 0, 0, kFrame);
  EXPECT_FALSE(crystal.over());
  crystal.Follow(figures, 2, 0, kFrame);
  ASSERT_TRUE(crystal.over());
  EXPECT_EQ(crystal.over()->x, 5.0f);
  EXPECT_GT(crystal.over()->y, 1.0f);
}

TEST(Crystals, BreaksOnTheKill) {
  Crystal crystal;
  std::vector<Figure> figures = {Monster(1)};
  crystal.Follow(figures, 1, 0, kFrame);
  figures[0].to = nanommo::protocol::MOTION_DEAD;
  crystal.Follow(figures, 0, 0, kFrame);
  EXPECT_FALSE(crystal.over());
  EXPECT_EQ(crystal.broken(), 1);
  crystal.Follow(figures, 0, 0, kFrame);
  EXPECT_EQ(crystal.broken(), 1);
  crystal.Follow({}, 0, 0, Crystal::kFalls);
  EXPECT_EQ(crystal.broken(), 0);
}

TEST(Crystals, GoesWholeWhenTheTargetIsLetGoOrOutOfSight) {
  Crystal crystal;
  const std::vector<Figure> figures = {Monster(1)};
  crystal.Follow(figures, 1, 0, kFrame);
  crystal.Follow(figures, 0, 0, kFrame);
  EXPECT_FALSE(crystal.over());
  EXPECT_EQ(crystal.broken(), 0);
  crystal.Follow(figures, 1, 0, kFrame);
  crystal.Follow({}, 1, 0, kFrame);
  EXPECT_FALSE(crystal.over());
  EXPECT_EQ(crystal.broken(), 0);
}

TEST(Crystals, TellsAPlayerFromAMonsterOfTheSameId) {
  Crystal crystal;
  Figure player = Monster(1, 3.0f);
  player.monster = false;
  crystal.Follow({Monster(1), player}, 0, 1, kFrame);
  ASSERT_TRUE(crystal.over());
  EXPECT_EQ(crystal.over()->x, 3.0f);
}
