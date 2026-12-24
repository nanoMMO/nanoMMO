#include "client/figures/skull.h"

#include <algorithm>
#include <cstddef>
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

class SkullTest : public testing::Test {
 protected:
  SkullTest()
      : model_(nanommo::RigModel(
            nanommo::Skeleton(nanommo::ReadContent(NANOMMO_CONTENT)->rig, 0))) {
    part_.set_shape(nanommo::figures::Part::SHAPE_SKULL);
    part_.set_bone("Head");
    part_.set_color(0xE6DCC6FF);
    part_.mutable_size()->set_x(0.1f);
    part_.mutable_size()->set_y(0.1f);
    part_.mutable_size()->set_z(0.1f);
  }
  ~SkullTest() override { UnloadModel(model_); }

  Vector3 Joint() const {
    return model_.skeleton.bindPose[nanommo::BoneNamed(model_, "Head")]
        .translation;
  }

  Model model_;
  nanommo::figures::Part part_;
};

TEST_F(SkullTest, IsTwiceAsWideAsItsSizeAndTheSameOnBothSides) {
  const std::vector<SkinCorner> skull = nanommo::Skull(model_, part_, 1.0f);
  ASSERT_FALSE(skull.empty());
  EXPECT_EQ(skull.size() % 3, 0u);
  EXPECT_LT(skull.size(), 3u * 2600u);
  Vector3 low = skull.front().at;
  Vector3 high = low;
  for (const SkinCorner& corner : skull) {
    low = Vector3Min(low, corner.at);
    high = Vector3Max(high, corner.at);
  }
  low = Vector3Subtract(low, Joint());
  high = Vector3Subtract(high, Joint());
  EXPECT_NEAR(high.x, 0.1f, 0.01f);
  EXPECT_NEAR(low.x, -0.1f, 0.01f);
  EXPECT_NEAR(high.y, 0.2f, 0.01f);
  EXPECT_LT(low.y, -0.05f);
}

TEST_F(SkullTest, HasDarkSocketsBehindTheFaceAndFollowsItsBone) {
  const int head = nanommo::BoneNamed(model_, "Head");
  float face = 0.0f;
  float hollow = 0.0f;
  int dark = 0;
  for (const SkinCorner& corner : nanommo::Skull(model_, part_, 1.0f)) {
    EXPECT_EQ(corner.bones[0], head);
    EXPECT_FLOAT_EQ(corner.weights[0], 1.0f);
    EXPECT_NEAR(Vector3Length(corner.normal), 1.0f, 1e-3f);
    const float ahead = corner.at.z - Joint().z;
    if (corner.color.r < 60) {
      ++dark;
      hollow = std::max(hollow, ahead);
    } else {
      face = std::max(face, ahead);
    }
  }
  EXPECT_GT(dark, 0);
  EXPECT_LT(hollow, face);
}

TEST_F(SkullTest, FacesOutward) {
  const std::vector<SkinCorner> skull = nanommo::Skull(model_, part_, 1.0f);
  for (std::size_t i = 0; i < skull.size(); i += 3) {
    const Vector3 face =
        Vector3CrossProduct(Vector3Subtract(skull[i + 1].at, skull[i].at),
                            Vector3Subtract(skull[i + 2].at, skull[i].at));
    const Vector3 normal = Vector3Add(
        Vector3Add(skull[i].normal, skull[i + 1].normal), skull[i + 2].normal);
    EXPECT_GE(Vector3DotProduct(face, normal), -1e-6f);
  }
}

TEST_F(SkullTest, NeedsABoneOfTheModel) {
  part_.set_bone("LeftFin");
  EXPECT_TRUE(nanommo::Skull(model_, part_, 1.0f).empty());
}

}  // namespace
