#include "client/figures/limbs.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"

namespace {
constexpr float kFrame = 1.0f / 60.0f;
constexpr uint32_t kSkeleton = 1;
constexpr uint32_t kWolf = 2;
constexpr int kForeArm = 7;
constexpr int kArm = 6;
constexpr float kShoulder = 1.2f;

std::vector<Vector3> Box(float half_x, float half_y, float half_z) {
  std::vector<Vector3> corners;
  for (const float x : {-half_x, half_x}) {
    for (const float y : {-half_y, half_y}) {
      for (const float z : {-half_z, half_z}) {
        corners.push_back({x, y, z});
      }
    }
  }
  return corners;
}

nanommo::Figure Monster(uint32_t id, int health) {
  nanommo::Figure figure;
  figure.id = id;
  figure.monster = true;
  figure.kind = kSkeleton;
  figure.health = health;
  figure.max_health = 200;
  figure.position = {2.0f * static_cast<float>(id), 0.0f, 0.0f};
  return figure;
}

nanommo::Placing AtTheShoulder(const nanommo::Figure& figure, int) {
  return {.at = {figure.position.x, figure.position.y + kShoulder,
                 figure.position.z}};
}

class Fallen : public testing::Test {
 protected:
  Fallen() {
    limbs_.set_land(nanommo::Terrain());
    Learn(false);
  }

  void Learn(bool falls_apart) {
    limbs_.Forget();
    limbs_.Learn(
        kSkeleton,
        {{.bone = kForeArm,
          .health = 70,
          .corners = Box(0.12f, 0.03f, 0.03f),
          .color = {200, 190, 160, 255}},
         {.bone = kArm, .health = 40, .corners = Box(0.14f, 0.03f, 0.03f)}},
        falls_apart);
  }

  std::vector<nanommo::Loose> After(const nanommo::Figure& figure,
                                    float seconds = kFrame) {
    std::vector<nanommo::Figure> figures;
    for (int frame = static_cast<int>(std::lround(seconds / kFrame)); frame > 0;
         --frame) {
      figures = {figure};
      limbs_.Update(figures, placed_, kFrame);
      crumbs_ += static_cast<int>(limbs_.crumbled().size());
    }
    return figures[0].loose;
  }

  nanommo::Limbs limbs_;
  nanommo::Limbs::Placer placed_ = AtTheShoulder;
  int crumbs_ = 0;
};

}  // namespace

TEST_F(Fallen, APieceComesOffAtItsShareOfTheHealth) {
  EXPECT_TRUE(After(Monster(1, 200)).empty());
  EXPECT_TRUE(After(Monster(1, 141)).empty());
  EXPECT_EQ(limbs_.physics().bodies(), 0);

  const std::vector<nanommo::Loose> loose = After(Monster(1, 140));

  ASSERT_EQ(loose.size(), 1u);
  EXPECT_EQ(loose[0].bone, kForeArm);
  EXPECT_EQ(loose[0].where.at.x, 2.0f);
  EXPECT_EQ(loose[0].where.at.y, kShoulder);
  EXPECT_EQ(loose[0].dissolve, 0.0f);
  EXPECT_FALSE(loose[0].regrown);
  EXPECT_EQ(limbs_.physics().bodies(), 1);
  EXPECT_EQ(limbs_.physics().awake(), 1);
}

TEST_F(Fallen, APieceComesOffOnce) {
  After(Monster(1, 200));
  After(Monster(1, 140));

  EXPECT_EQ(After(Monster(1, 130), 1.0f).size(), 1u);
  EXPECT_EQ(After(Monster(1, 150), 1.0f).size(), 1u);
  EXPECT_EQ(After(Monster(1, 90), 1.0f).size(), 1u);
  EXPECT_EQ(limbs_.physics().bodies(), 1);

  const std::vector<nanommo::Loose> loose = After(Monster(1, 80));
  ASSERT_EQ(loose.size(), 2u);
  EXPECT_EQ(loose[1].bone, kArm);
  EXPECT_EQ(limbs_.physics().bodies(), 2);
  EXPECT_EQ(After(Monster(1, 10), 1.0f).size(), 2u);
  EXPECT_EQ(limbs_.physics().bodies(), 2);
}

TEST_F(Fallen, APieceFallsAwayFromTheBlowAndLiesOnTheGround) {
  After(Monster(1, 200));
  nanommo::Figure struck = Monster(1, 140);
  struck.lean = 0.1f;
  struck.lean_yaw = 0.5f * PI;
  After(struck);
  struck.lean = 0.0f;

  const std::vector<nanommo::Loose> falling = After(struck, 0.2f);
  EXPECT_GT(falling[0].where.at.x, 2.2f);
  EXPECT_GT(falling[0].where.at.y, 0.5f);

  const std::vector<nanommo::Loose> lying = After(struck, 4.0f);
  EXPECT_EQ(limbs_.physics().awake(), 0);
  EXPECT_NEAR(lying[0].where.at.y, 0.03f, 0.01f);
  EXPECT_GT(lying[0].where.at.x, 2.5f);
  EXPECT_LT(lying[0].where.at.x, 5.0f);
  EXPECT_EQ(lying[0].dissolve, 0.0f);
}

TEST_F(Fallen, APieceOffABlowFromOutOfSightFallsBehindItsMonster) {
  After(Monster(1, 200));
  nanommo::Figure struck = Monster(1, 140);
  struck.yaw = 0.5f * PI;
  struck.flash = 1.0f;

  const std::vector<nanommo::Loose> lying = After(struck, 4.0f);

  EXPECT_LT(lying[0].where.at.x, 1.5f);
  EXPECT_NEAR(lying[0].where.at.z, 0.0f, 1.0f);
}

TEST_F(Fallen, APieceInFrontOfItsMonsterFallsToItsOwnSideOfIt) {
  placed_ = [](const nanommo::Figure& figure, int) {
    return nanommo::Placing{.at = {figure.position.x - 0.6f,
                                   figure.position.y + 0.3f,
                                   figure.position.z + 0.25f}};
  };
  After(Monster(1, 200));
  nanommo::Figure struck = Monster(1, 140);
  struck.height = 1.3f;
  struck.lean = 0.1f;
  struck.lean_yaw = 0.5f * PI;

  const std::vector<nanommo::Loose> lying = After(struck, 4.0f);

  EXPECT_EQ(limbs_.physics().awake(), 0);
  EXPECT_GT(lying[0].where.at.z, 0.6f);
  EXPECT_LT(lying[0].where.at.x, 1.9f);
}

TEST_F(Fallen, APieceTakesItsMonstersMotionAlong) {
  nanommo::Figure running = Monster(1, 200);
  std::vector<nanommo::Figure> figures;
  for (int frame = 0; frame < 30; ++frame) {
    running.position.z += 6.0f * kFrame;
    running.health = frame < 20 ? 200 : 140;
    figures = {running};
    limbs_.Update(figures, AtTheShoulder, kFrame);
  }
  const float dropped_at = running.position.z - 9.0f * 6.0f * kFrame;

  ASSERT_EQ(figures[0].loose.size(), 1u);
  EXPECT_GT(figures[0].loose[0].where.at.z, dropped_at + 0.5f);
}

TEST_F(Fallen, APieceCrumblesOnceItHasLainAWhile) {
  After(Monster(1, 200));
  const nanommo::Figure hurt = Monster(1, 140);

  EXPECT_EQ(After(hurt, nanommo::Limbs::kLies - 0.1f)[0].dissolve, 0.0f);
  EXPECT_EQ(crumbs_, 0);
  const std::vector<nanommo::Loose> crumbling = After(hurt, 0.6f);
  EXPECT_GT(crumbling[0].dissolve, 0.3f);
  EXPECT_LT(crumbling[0].dissolve, 0.7f);
  EXPECT_EQ(crumbs_, 1);
  EXPECT_EQ(limbs_.physics().bodies(), 1);

  const std::vector<nanommo::Loose> gone = After(hurt, 1.0f);
  ASSERT_EQ(gone.size(), 1u);
  EXPECT_EQ(gone[0].bone, kForeArm);
  EXPECT_EQ(gone[0].dissolve, 1.0f);
  EXPECT_EQ(crumbs_, 1);
  EXPECT_EQ(limbs_.physics().bodies(), 0);
}

TEST_F(Fallen, AFreshMonsterHasItsPiecesBack) {
  After(Monster(1, 200));
  After(Monster(1, 60), 10.0f);
  ASSERT_EQ(After(Monster(1, 60)).size(), 2u);
  ASSERT_EQ(limbs_.physics().bodies(), 0);

  EXPECT_TRUE(After(Monster(1, 200)).empty());
  EXPECT_TRUE(After(Monster(1, 150)).empty());

  const std::vector<nanommo::Loose> again = After(Monster(1, 140));
  ASSERT_EQ(again.size(), 1u);
  EXPECT_EQ(again[0].dissolve, 0.0f);
  EXPECT_EQ(limbs_.physics().bodies(), 1);
}

TEST_F(Fallen, WhatLiesOnTheGroundCrumblesAsItsMonsterIsWholeAgain) {
  After(Monster(1, 200));
  After(Monster(1, 140), 2.0f);

  const std::vector<nanommo::Loose> healed = After(Monster(1, 200), 0.5f);
  ASSERT_EQ(healed.size(), 1u);
  EXPECT_TRUE(healed[0].regrown);
  EXPECT_GT(healed[0].dissolve, 0.3f);
  EXPECT_EQ(crumbs_, 1);
  EXPECT_TRUE(After(Monster(1, 200), 1.0f).empty());
  EXPECT_EQ(limbs_.physics().bodies(), 0);
}

TEST_F(Fallen, AMonsterHurtOutOfSightComesWithoutItsPiecesAndDropsNone) {
  const std::vector<nanommo::Loose> loose = After(Monster(1, 60));

  ASSERT_EQ(loose.size(), 2u);
  EXPECT_EQ(loose[0].dissolve, 1.0f);
  EXPECT_EQ(loose[1].dissolve, 1.0f);
  EXPECT_EQ(limbs_.physics().bodies(), 0);
  EXPECT_EQ(crumbs_, 0);
}

TEST_F(Fallen, TheDeadKeepTheirPiecesUnlessTheirBodyFallsApart) {
  After(Monster(1, 200));
  nanommo::Figure dead = Monster(1, 0);
  dead.to = nanommo::protocol::MOTION_DEAD;
  EXPECT_TRUE(After(dead).empty());

  Learn(true);
  After(Monster(2, 200));
  dead.id = 2;
  EXPECT_EQ(After(dead).size(), 2u);
  EXPECT_EQ(limbs_.physics().bodies(), 2);
}

TEST_F(Fallen, PiecesCrumbleWithTheirMonster) {
  After(Monster(1, 200));
  nanommo::Figure dying = Monster(1, 60);
  After(dying, 1.0f);
  dying.dissolve = 0.5f;

  const std::vector<nanommo::Loose> crumbling = After(dying);
  EXPECT_EQ(crumbling[0].dissolve, 0.5f);
  EXPECT_EQ(crumbling[1].dissolve, 0.5f);
  EXPECT_EQ(crumbs_, 2);
  dying.dissolve = 1.0f;
  After(dying);
  EXPECT_EQ(limbs_.physics().bodies(), 0);
}

TEST_F(Fallen, PiecesGoWithAMonsterThatIsNoLongerThere) {
  After(Monster(1, 200));
  After(Monster(1, 60), 1.0f);
  ASSERT_EQ(limbs_.physics().bodies(), 2);

  std::vector<nanommo::Figure> nobody;
  limbs_.Update(nobody, AtTheShoulder, kFrame);

  EXPECT_EQ(limbs_.physics().bodies(), 0);
}

TEST_F(Fallen, AFigureWithoutPiecesIsLeftAsItWas) {
  nanommo::Figure wolf = Monster(1, 20);
  wolf.kind = kWolf;
  nanommo::Figure player = Monster(2, 20);
  player.monster = false;
  nanommo::Figure whole = Monster(3, 200);
  std::vector<nanommo::Figure> figures{wolf, player, whole};
  for (int frame = 0; frame < 3; ++frame) {
    figures[0].health -= 1;
    figures[1].health -= 1;
    limbs_.Update(figures, AtTheShoulder, kFrame);
  }

  EXPECT_TRUE(figures[0].loose.empty());
  EXPECT_TRUE(figures[1].loose.empty());
  EXPECT_TRUE(figures[2].loose.empty());
  EXPECT_EQ(limbs_.physics().bodies(), 0);
  EXPECT_EQ(limbs_.physics().steps(), 0);
}

TEST_F(Fallen, TheOldestCrumbleEarlyOnceManyLie) {
  std::vector<nanommo::Figure> figures;
  for (uint32_t id = 1; id <= nanommo::Limbs::kMany + 1; ++id) {
    figures.push_back(Monster(id, 200));
  }
  limbs_.Update(figures, AtTheShoulder, kFrame);
  for (int i = 0; i < nanommo::Limbs::kMany; ++i) {
    figures[i].health = 140;
  }
  limbs_.Update(figures, AtTheShoulder, kFrame);
  ASSERT_EQ(limbs_.physics().bodies(), nanommo::Limbs::kMany);
  EXPECT_TRUE(limbs_.crumbled().empty());

  figures.back().health = 140;
  limbs_.Update(figures, AtTheShoulder, kFrame);
  limbs_.Update(figures, AtTheShoulder, kFrame);

  EXPECT_GT(figures[0].loose[0].dissolve, 0.0f);
  EXPECT_EQ(figures[1].loose[0].dissolve, 0.0f);
  EXPECT_EQ(figures.back().loose[0].dissolve, 0.0f);
  for (int frame = 0; frame < 70; ++frame) {
    limbs_.Update(figures, AtTheShoulder, kFrame);
  }
  EXPECT_EQ(limbs_.physics().bodies(), nanommo::Limbs::kMany);
}

TEST(Limbs, ThePiecesOfTheGamesSkeletonStartWhereItsBonesAreDrawn) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::monsters::Body& body = content.monsters.bodies.at("skeleton");
  ASSERT_GE(body.pieces_size(), 3);
  nanommo::Characters skeleton(content.rig, body, 1.6f, shader);
  skeleton.Loosen(body, shader);

  const std::vector<nanommo::Limbs::Part> parts =
      nanommo::LimbsOf(body, skeleton);

  ASSERT_EQ(parts.size(), static_cast<std::size_t>(body.pieces_size()));
  const int head = skeleton.BoneOf("Head");
  ASSERT_GE(head, 0);
  EXPECT_EQ(skeleton.BoneOf("Tail1"), -1);
  EXPECT_TRUE(skeleton.CornersOf(skeleton.BoneOf("Hips")).empty());
  for (const nanommo::Limbs::Part& part : parts) {
    EXPECT_GT(part.corners.size(), 8u);
    EXPECT_LT(part.corners.size(), 2000u);
    float reach = 0.0f;
    for (const Vector3& corner : part.corners) {
      reach = std::max(reach, Vector3Length(corner));
    }
    EXPECT_GT(reach, 0.1f);
    EXPECT_LT(reach, 0.8f);
    EXPECT_GT(part.color.r, 200);
    EXPECT_GT(part.color.b, 150);
  }

  nanommo::Figure standing;
  standing.id = 1;
  standing.monster = true;
  standing.kind = kSkeleton;
  standing.position = {10.0f, 2.0f, -4.0f};
  const nanommo::Placing at_rest = skeleton.BoneAt(standing, head);
  EXPECT_NEAR(at_rest.at.x, 10.0f, 0.05f);
  EXPECT_GT(at_rest.at.y, 2.0f + 1.2f);
  EXPECT_LT(at_rest.at.y, 2.0f + 1.6f);
  EXPECT_NEAR(at_rest.at.z, -4.0f, 0.1f);
  EXPECT_NEAR(std::fabs(at_rest.turn.w), 1.0f, 0.05f);

  standing.yaw = 0.5f * PI;
  const nanommo::Placing turned = skeleton.BoneAt(standing, head);
  EXPECT_NEAR(std::fabs(turned.turn.y), std::sin(0.25f * PI), 0.05f);
  EXPECT_NEAR(std::fabs(turned.turn.w), std::cos(0.25f * PI), 0.05f);
  const Vector3 ahead =
      Vector3RotateByQuaternion({0.0f, 0.0f, 1.0f}, turned.turn);
  EXPECT_NEAR(ahead.x, 1.0f, 0.1f);
  EXPECT_NEAR(ahead.z, 0.0f, 0.1f);
}
