#include "client/figures/figures.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/figures/skin.h"
#include "client/platform/window.h"
#include "common/content/content.h"
#include "common/content/figures.h"
#include "common/content/rig.h"

namespace {

int BoneNamed(const Model& model, const std::string& name) {
  for (int i = 0; i < static_cast<int>(model.skeleton.boneCount); ++i) {
    if (name == model.skeleton.bones[i].name) {
      return i;
    }
  }
  return -1;
}

}  // namespace

TEST(Figures, BindsEachCornerToItsPartsBone) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  Model model = nanommo::RigModel(
      nanommo::Skeleton(nanommo::ReadContent(NANOMMO_CONTENT)->rig, 0));
  // An arm, a head, and a tail, which the rig doesn't have.
  const nanommo::figures::Figures figures = *nanommo::ParseFigures(R"pb(
    body {
      shape: SHAPE_LIMB
      bone: "LeftArm"
      to: "LeftForeArm"
      start_radius: 0.06
      end_radius: 0.05
    }
    body {
      shape: SHAPE_BALL
      bone: "Head"
      size { x: 0.2 y: 0.2 z: 0.2 }
    }
    body {
      shape: SHAPE_BALL
      bone: "Tail"
      size { x: 0.2 y: 0.2 z: 0.2 }
    }
  )pb");

  nanommo::Dress(model, nanommo::Unfold(figures.body()), 1.0f);

  // A limb is eight sides of six rings, which is 64 triangles, and a ball is
  // an icosahedron's 20 faces split in four, and there's no tail.
  ASSERT_EQ(model.meshCount, 1);
  const Mesh& mesh = model.meshes[0];
  ASSERT_EQ(mesh.triangleCount, 64 + 80);
  const int arm = BoneNamed(model, "LeftArm");
  const int head = BoneNamed(model, "Head");
  for (int i = 0; i < mesh.vertexCount; ++i) {
    EXPECT_EQ(mesh.boneIndices[4 * i], i < 64 * 3 ? arm : head);
    EXPECT_FLOAT_EQ(mesh.boneWeights[4 * i], 1.0f);
    EXPECT_FLOAT_EQ(mesh.boneWeights[4 * i + 1], 0.0f);
  }
  UnloadModel(model);
}

TEST(Figures, PressesHairToTheHeadUnderAHood) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  Model model = nanommo::RigModel(nanommo::Skeleton(content.rig, 0));
  const std::vector<nanommo::figures::Part> body =
      nanommo::Unfold(content.figures.body());
  const Vector3 joint =
      model.skeleton.bindPose[BoneNamed(model, "Head")].translation;
  const Vector3 middle = {joint.x, joint.y + 0.115f, joint.z + 0.025f};
  auto farthest = [&](float most) {
    const Mesh mesh = nanommo::GrowHair(
        model, body, content.figures.hairs(0).locks(), 1.0f, {}, most);
    EXPECT_GT(mesh.vertexCount, 0);
    float far = 0.0f;
    for (int i = 0; i < mesh.vertexCount; ++i) {
      far = std::max(far, std::hypot(mesh.vertices[3 * i] - middle.x,
                                     mesh.vertices[3 * i + 1] - middle.y,
                                     mesh.vertices[3 * i + 2] - middle.z));
    }
    UnloadMesh(mesh);
    return far;
  };
  EXPECT_GT(farthest(0.0f), 0.2f);
  EXPECT_LT(farthest(0.1f), 0.175f * 1.1f + 0.001f);
  UnloadModel(model);
}

TEST(Skin, BendsWithBothBonesWhereTwoLimbsMeet) {
  const std::vector<nanommo::Solid> leg = {
      {.start = {0, 1, 0},
       .end = {0, 0.5f, 0},
       .size = {0.1f, 0.1f},
       .bone = 1},
      {.start = {0, 0.5f, 0}, .size = {0.1f, 0.1f}, .bone = 2}};

  const std::vector<nanommo::SkinCorner> skin = nanommo::Skin(leg, 0.04f);

  const auto knee = std::ranges::min_element(skin, {}, [](const auto& corner) {
    return std::fabs(corner.at.y - 0.5f);
  });
  ASSERT_NE(knee, skin.end());
  EXPECT_NEAR(knee->weights[0], 0.5f, 0.1f);
  EXPECT_NEAR(nanommo::Density(leg, knee->at, 0.04f), 1.0f, 0.02f);
}
