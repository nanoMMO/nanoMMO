#include "client/figures/moves.h"

#include <array>
#include <cstring>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

namespace {
nanommo::skills::Key Bow(uint32_t at_ms, float pitch,
                         nanommo::skills::Ease ease = nanommo::skills::SMOOTH) {
  nanommo::skills::Key key;
  key.set_at_ms(at_ms);
  key.set_ease(ease);
  nanommo::skills::Turn* turn = key.add_turns();
  turn->set_joint(nanommo::skills::CHEST);
  turn->set_pitch(pitch);
  return key;
}

float Pitch(const nanommo::Bend& bend) {
  return QuaternionToEuler(bend.turns[nanommo::skills::CHEST]).x * RAD2DEG;
}

}  // namespace

TEST(Moves, StartFromTheClipAndHoldTheLastKey) {
  nanommo::skills::Move move;
  *move.add_keys() = Bow(200, 40.0f);

  EXPECT_NEAR(Pitch(nanommo::BendAt(move, 0.0f)), 0.0f, 0.01f);
  EXPECT_NEAR(Pitch(nanommo::BendAt(move, 100.0f)), 20.0f, 0.01f);
  EXPECT_NEAR(Pitch(nanommo::BendAt(move, 900.0f)), 40.0f, 0.01f);
}

TEST(Moves, SnapGetsThereSoonerThanSmooth) {
  nanommo::skills::Move smooth;
  *smooth.add_keys() = Bow(100, 60.0f);
  nanommo::skills::Move snap;
  *snap.add_keys() = Bow(100, 60.0f, nanommo::skills::SNAP);

  EXPECT_GT(Pitch(nanommo::BendAt(snap, 25.0f)),
            Pitch(nanommo::BendAt(smooth, 25.0f)));
}

TEST(Moves, LinearTurnsAtAnEvenSpeed) {
  nanommo::skills::Move move;
  *move.add_keys() = Bow(100, 40.0f, nanommo::skills::LINEAR);

  EXPECT_NEAR(Pitch(nanommo::BendAt(move, 25.0f)), 10.0f, 0.01f);
  EXPECT_NEAR(Pitch(nanommo::BendAt(move, 75.0f)), 30.0f, 0.01f);
}

TEST(Moves, TurnTheBonesBelowAJoint) {
  std::array<BoneInfo, 3> bones{};
  std::array<Transform, 3> bind{};
  std::array<Transform, 3> pose{};
  std::array<Matrix, 3> skin{};
  for (int i = 0; i < 3; ++i) {
    bones[i].parent = i - 1;
    bind[i] = {.translation = {0.0f, static_cast<float>(i), 0.0f},
               .rotation = QuaternionIdentity(),
               .scale = {1.0f, 1.0f, 1.0f}};
    pose[i] = bind[i];
  }
  Model model{};
  model.skeleton.boneCount = 3;
  model.skeleton.bones = bones.data();
  model.skeleton.bindPose = bind.data();
  model.currentPose = pose.data();
  model.boneMatrices = skin.data();
  nanommo::Joints joints;
  joints.fill(-1);
  joints[nanommo::skills::CHEST] = 1;
  nanommo::skills::Move move;
  *move.add_keys() = Bow(100, 90.0f);

  nanommo::Apply(nanommo::BendAt(move, 100.0f), joints, 1.0f, model);

  const Vector3 head = pose[2].translation;
  EXPECT_NEAR(head.x, 0.0f, 1e-5f);
  EXPECT_NEAR(head.y, 1.0f, 1e-5f);
  EXPECT_NEAR(head.z, 1.0f, 1e-5f);
  const Vector3 skinned = Vector3Transform({0.0f, 2.0f, 0.0f}, skin[2]);
  EXPECT_NEAR(skinned.y, 1.0f, 1e-5f);
  EXPECT_NEAR(skinned.z, 1.0f, 1e-5f);
}

TEST(Moves, TurnABoneByItsName) {
  std::array<BoneInfo, 3> bones{};
  std::strncpy(bones[0].name, "Hips", sizeof(bones[0].name) - 1);
  std::strncpy(bones[1].name, "Tail1", sizeof(bones[1].name) - 1);
  std::strncpy(bones[2].name, "Tail2", sizeof(bones[2].name) - 1);
  std::array<Transform, 3> bind{};
  std::array<Transform, 3> pose{};
  for (int i = 0; i < 3; ++i) {
    bones[i].parent = i - 1;
    bind[i] = {.translation = {0.0f, 1.0f, -static_cast<float>(i)},
               .rotation = QuaternionIdentity(),
               .scale = {1.0f, 1.0f, 1.0f}};
    pose[i] = bind[i];
  }
  ModelSkeleton skeleton{
      .boneCount = 3, .bones = bones.data(), .bindPose = bind.data()};
  nanommo::Joints joints;
  joints.fill(-1);
  nanommo::skills::Move move;
  nanommo::skills::Key& key = *move.add_keys();
  key.set_at_ms(200);
  nanommo::skills::Turn& turn = *key.add_turns();
  turn.set_bone("Tail1");
  turn.set_yaw(-90.0f);

  const nanommo::Bend half = nanommo::BendAt(move, 100.0f);
  ASSERT_EQ(half.bones.size(), 1u);
  EXPECT_EQ(half.bones[0].first, "Tail1");
  EXPECT_NEAR(QuaternionToEuler(half.bones[0].second).y * RAD2DEG, -45.0f,
              0.01f);
  nanommo::Turn(nanommo::BendAt(move, 200.0f), joints, 1.0f, skeleton,
                pose.data());

  EXPECT_NEAR(pose[1].translation.z, -1.0f, 1e-5f);
  EXPECT_NEAR(pose[2].translation.x, 1.0f, 1e-5f);
  EXPECT_NEAR(pose[2].translation.z, -1.0f, 1e-5f);

  std::strncpy(bones[1].name, "Neck", sizeof(bones[1].name) - 1);
  pose = bind;
  nanommo::Turn(nanommo::BendAt(move, 200.0f), joints, 1.0f, skeleton,
                pose.data());
  EXPECT_NEAR(pose[2].translation.x, 0.0f, 1e-5f);
}

TEST(Moves, BothTurnTheJointsAndBonesOfEach) {
  nanommo::skills::Move bow;
  *bow.add_keys() = Bow(0, 30.0f);
  nanommo::skills::Move tail;
  nanommo::skills::Key& key = *tail.add_keys();
  nanommo::skills::Turn& turn = *key.add_turns();
  turn.set_bone("Tail1");
  turn.set_pitch(10.0f);
  key.set_lift(0.1f);

  const nanommo::Bend both =
      nanommo::Both(nanommo::BendAt(bow, 0.0f), nanommo::BendAt(tail, 0.0f));

  EXPECT_NEAR(Pitch(both), 30.0f, 0.01f);
  ASSERT_EQ(both.bones.size(), 1u);
  EXPECT_NEAR(both.shift.y, 0.1f, 1e-6f);
}

TEST(Moves, MixGoesFromOneBendToTheOther) {
  nanommo::skills::Move bow;
  *bow.add_keys() = Bow(0, 30.0f);
  nanommo::skills::Move tail;
  nanommo::skills::Key& key = *tail.add_keys();
  nanommo::skills::Turn& turn = *key.add_turns();
  turn.set_bone("Tail1");
  turn.set_pitch(10.0f);
  key.set_lift(0.1f);

  const nanommo::Bend mix = nanommo::Mix(nanommo::BendAt(bow, 0.0f),
                                         nanommo::BendAt(tail, 0.0f), 0.25f);

  EXPECT_NEAR(Pitch(mix), 22.5f, 0.05f);
  ASSERT_EQ(mix.bones.size(), 1u);
  EXPECT_NEAR(QuaternionToEuler(mix.bones[0].second).x * RAD2DEG, 2.5f, 0.01f);
  EXPECT_NEAR(mix.shift.y, 0.025f, 1e-6f);
}
