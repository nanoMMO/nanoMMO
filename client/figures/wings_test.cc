#include "client/figures/wings.h"

#include <utility>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/figures/solids.h"
#include "common/content/content.h"
#include "common/content/rig.h"

namespace {

class WingsTest : public testing::Test {
 protected:
  WingsTest()
      : content_(*nanommo::ReadContent(NANOMMO_CONTENT)),
        rig_(content_.monsters.rigs.at("griffin")),
        model_(nanommo::RigModel(nanommo::Skeleton(rig_, -1))),
        wings_(rig_.wings(), model_) {}
  ~WingsTest() override { UnloadModel(model_); }

  std::vector<Transform> Posed(const nanommo::WingPose& pose) const {
    std::vector<Transform> bones(
        model_.skeleton.bindPose,
        model_.skeleton.bindPose + model_.skeleton.boneCount);
    wings_.Pose(pose, model_.skeleton, bones.data());
    return bones;
  }

  int Bone(const char* name) const { return nanommo::BoneNamed(model_, name); }

  Vector3 TipOf(const std::vector<Transform>& bones) const {
    const Transform& feather = bones[Bone("LeftFeather9")];
    return feather.translation +
           Vector3RotateByQuaternion({1.7f, 0.0f, 0.0f}, feather.rotation);
  }

  nanommo::Content content_;
  nanommo::rig::Rig rig_;
  Model model_;
  nanommo::FeatheredWings wings_;
};

TEST_F(WingsTest, FoldsAlongTheBodyAndSpreadsToTheSides) {
  const Vector3 folded = TipOf(Posed(wings_.folded()));
  const Vector3 spread = TipOf(Posed(wings_.Flying(0.0f, 0.0f, 0.0f)));

  EXPECT_LT(folded.x, 1.0f);
  EXPECT_LT(folded.z, -1.5f);
  EXPECT_GT(folded.y, 0.3f);
  EXPECT_GT(spread.x, 3.0f);
}

TEST_F(WingsTest, BeatsFromHighToLowAndLoops) {
  const Vector3 high = TipOf(Posed(wings_.Flying(0.0f, 1.0f, 0.0f)));
  const Vector3 low = TipOf(Posed(wings_.Flying(0.42f, 1.0f, 0.0f)));
  const Vector3 last = TipOf(Posed(wings_.Flying(0.9999f, 1.0f, 0.0f)));

  EXPECT_GT(high.y - low.y, 2.0f);
  EXPECT_LT(Vector3Distance(high, last), 0.01f);
}

TEST_F(WingsTest, KeepsTheLengthsOfTheArmInEachPose) {
  const Transform* bind = model_.skeleton.bindPose;
  for (const float beats : {0.0f, 0.3f, 0.6f, 0.8f}) {
    const std::vector<Transform> bones =
        Posed(nanommo::Mix(wings_.folded(), wings_.Flying(beats, 1.0f, 0.0f),
                           0.25f + 0.75f * beats));
    for (const auto& [from, to] :
         {std::pair{Bone("LeftWing1"), Bone("LeftWing2")},
          std::pair{Bone("LeftWing2"), Bone("LeftWing3")}}) {
      EXPECT_NEAR(
          Vector3Distance(bones[from].translation, bones[to].translation),
          Vector3Distance(bind[from].translation, bind[to].translation),
          0.001f);
    }
  }
}

TEST_F(WingsTest, MirrorsTheRightWing) {
  const std::vector<Transform> bones = Posed(wings_.Flying(0.7f, 1.0f, 0.0f));
  const Transform& left = bones[Bone("LeftFeather7")];
  const Transform& right = bones[Bone("RightFeather7")];
  const Vector3 left_up =
      Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, left.rotation);
  const Vector3 right_up =
      Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, right.rotation);

  EXPECT_NEAR(left.translation.x, -right.translation.x, 0.001f);
  EXPECT_NEAR(left.translation.y, right.translation.y, 0.001f);
  EXPECT_NEAR(left_up.x, -right_up.x, 0.001f);
  EXPECT_NEAR(left_up.z, right_up.z, 0.001f);
}

}  // namespace
