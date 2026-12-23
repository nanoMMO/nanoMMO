#include "client/figures/plumes.h"

#include <algorithm>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/figures/solids.h"
#include "common/content/content.h"
#include "common/content/figures.h"
#include "common/content/rig.h"

using nanommo::SkinCorner;

namespace {

class PlumesTest : public testing::Test {
 protected:
  PlumesTest()
      : model_(nanommo::RigModel(nanommo::Skeleton(
            nanommo::ReadContent(NANOMMO_CONTENT)->rig, 0))) {}
  ~PlumesTest() override { UnloadModel(model_); }

  std::vector<SkinCorner> Row(const char* second, int nth) const {
    nanommo::figures::Figures figures;
    nanommo::figures::Part& part = *figures.add_body();
    part.set_shape(nanommo::figures::Part::SHAPE_PLUMES);
    part.set_bone("LeftArm");
    part.set_color(0xFFFFFFFF);
    part.set_mirrored(true);
    nanommo::figures::Plumes& plumes = *part.mutable_plumes();
    plumes.set_count(5);
    plumes.mutable_up()->set_y(1.0f);
    for (const char* bone : {"LeftArm", second}) {
      nanommo::figures::Plumes::Root& root = *plumes.add_roots();
      root.set_bone(bone);
      root.mutable_tip()->set_z(-1.0f);
      root.set_width(0.1f);
    }
    return nanommo::Feathered(model_, nanommo::Unfold(figures.body()).at(nth),
                              1.0f);
  }

  Model model_;
};

TEST_F(PlumesTest, SharesTheFeathersBetweenTheBonesOfTheirRoots) {
  const std::vector<SkinCorner> row = Row("LeftForeArm", 0);
  ASSERT_FALSE(row.empty());
  EXPECT_EQ(row.size() % 3, 0u);
  EXPECT_FLOAT_EQ(row.front().weights[0], 1.0f);
  EXPECT_FLOAT_EQ(row[row.size() / 2].weights[0], 0.5f);
  EXPECT_FLOAT_EQ(row.back().weights[1], 1.0f);
  const float back = std::ranges::min(row, {}, [](const SkinCorner& corner) {
                       return corner.at.z;
                     }).at.z;
  const Vector3 joint =
      model_.skeleton.bindPose[nanommo::BoneNamed(model_, "LeftArm")]
          .translation;
  EXPECT_NEAR(back, joint.z - 1.0f, 0.05f);
}

TEST_F(PlumesTest, FacesUpAndDownOnBothSidesOfTheBody) {
  for (const int nth : {0, 1}) {
    int up = 0;
    int down = 0;
    const std::vector<SkinCorner> row = Row("LeftForeArm", nth);
    for (std::size_t i = 0; i < row.size(); i += 3) {
      const Vector3 face = Vector3CrossProduct(row[i + 1].at - row[i].at,
                                               row[i + 2].at - row[i].at);
      EXPECT_GT(Vector3DotProduct(face, row[i].normal), 0.0f);
      ++(face.y > 0.0f ? up : down);
    }
    EXPECT_EQ(up, down);
  }
}

TEST_F(PlumesTest, LeavesOutARowOnABoneTheModelLacks) {
  EXPECT_TRUE(Row("LeftFin", 0).empty());
}

}  // namespace
