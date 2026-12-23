#include "client/figures/shells.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/figures/solids.h"
#include "client/platform/window.h"
#include "client/render/triangles.h"
#include "common/content/content.h"
#include "common/content/figures.h"
#include "common/content/rig.h"

using nanommo::SkinCorner;

namespace {

class ShellsTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    model_ = nanommo::RigModel(
        nanommo::Skeleton(nanommo::ReadContent(NANOMMO_CONTENT)->rig, 0));
  }

  void TearDown() override { UnloadModel(model_); }

  std::vector<SkinCorner> Cut(std::string_view bone, std::string_view shell,
                              std::size_t nth = 0) const {
    const nanommo::figures::Figures figures =
        *nanommo::ParseFigures(absl::StrCat(
            "body { shape: SHAPE_SHELL bone: \"", bone,
            "\" mirrored: true color: 0x808080FF shell { ", shell, " } }"));
    return nanommo::Shell(model_, nanommo::Unfold(figures.body()).at(nth),
                          1.0f);
  }

  Vector3 Joint(const char* name) const {
    return model_.skeleton.bindPose[nanommo::BoneNamed(model_, name)]
        .translation;
  }

  float WeightOf(const SkinCorner& corner, const char* name) const {
    const int bone = nanommo::BoneNamed(model_, name);
    float sum = 0.0f;
    for (std::size_t i = 0; i < corner.bones.size(); ++i) {
      sum += corner.bones[i] == bone ? corner.weights[i] : 0.0f;
    }
    return sum;
  }

  std::unique_ptr<nanommo::Window> window_;
  Model model_{};
};

constexpr std::string_view kTube =
    "rings { width: 0.2 depth: 0.1 } "
    "rings { at { y: -0.3 } width: 0.2 depth: 0.1 } ";

float Across(const SkinCorner& corner, Vector3 middle) {
  return std::hypot((corner.at.x - middle.x) / 0.2f,
                    (corner.at.z - middle.z) / 0.1f);
}

}  // namespace

TEST_F(ShellsTest, LiesOnTheEllipsesOfItsRingsAndFacesOut) {
  const Vector3 hips = Joint("Hips");

  const std::vector<SkinCorner> corners =
      Cut("Hips", absl::StrCat(kTube, "sides: 12"));

  ASSERT_EQ(corners.size(), 12u * 2 * 3);
  for (std::size_t i = 0; i < corners.size(); i += 3) {
    const Vector3 normal = nanommo::FaceNormal(corners[i].at, corners[i + 1].at,
                                               corners[i + 2].at);
    for (std::size_t k = i; k < i + 3; ++k) {
      EXPECT_NEAR(Across(corners[k], hips), 1.0f, 0.001f);
      const Vector3 out = Vector3Subtract(corners[k].at, hips);
      EXPECT_GT(Vector3DotProduct(normal, {out.x, 0.0f, out.z}), 0.0f);
      EXPECT_GT(Vector3DotProduct(corners[k].normal, {out.x, 0.0f, out.z}),
                0.0f);
      EXPECT_FLOAT_EQ(WeightOf(corners[k], "Hips"), 1.0f);
    }
  }
}

TEST_F(ShellsTest, CoversTheSweepAroundWhereItFaces) {
  const Vector3 hips = Joint("Hips");

  const std::vector<SkinCorner> front =
      Cut("Hips", absl::StrCat(kTube, "sweep: 90"));
  const std::vector<SkinCorner> back =
      Cut("Hips", absl::StrCat(kTube, "sweep: 90 facing { z: -1 }"));

  ASSERT_FALSE(front.empty());
  ASSERT_EQ(front.size(), back.size());
  EXPECT_TRUE(std::ranges::all_of(front, [&](const SkinCorner& corner) {
    return corner.at.z > hips.z + 0.05f;
  }));
  EXPECT_TRUE(std::ranges::all_of(back, [&](const SkinCorner& corner) {
    return corner.at.z < hips.z - 0.05f;
  }));
}

TEST_F(ShellsTest, FollowsTheThighOfEachSideWhereARingIsSplit) {
  const std::vector<SkinCorner> skirt =
      Cut("Hips",
          "rings { width: 0.2 } rings { at { y: -0.3 } width: 0.2 "
          "with: \"LeftUpLeg\" share: 0.8 split: true }");

  int lowest = 0;
  for (const SkinCorner& corner : skirt) {
    if (corner.at.y > Joint("Hips").y - 0.29f) {
      EXPECT_FLOAT_EQ(WeightOf(corner, "Hips"), 1.0f);
      continue;
    }
    ++lowest;
    EXPECT_NEAR(WeightOf(corner, "Hips"), 0.2f, 0.001f);
    if (corner.at.x > 0.12f) {
      EXPECT_NEAR(WeightOf(corner, "LeftUpLeg"), 0.8f, 0.001f);
    } else if (corner.at.x < -0.12f) {
      EXPECT_NEAR(WeightOf(corner, "RightUpLeg"), 0.8f, 0.001f);
    }
  }
  EXPECT_GT(lowest, 0);
}

TEST_F(ShellsTest, LapsEachLameOverTheNext) {
  const Vector3 hips = Joint("Hips");
  const std::vector<SkinCorner> lames =
      Cut("Hips", absl::StrCat(kTube, "lames: 3 flare: 0.02"));

  float over = 0.0f;
  float under = 1.0f;
  for (const SkinCorner& corner : lames) {
    if (std::abs(corner.at.y - (hips.y - 0.1f)) < 0.001f) {
      const float out = std::hypot(corner.at.x - hips.x, corner.at.z - hips.z);
      over = std::max(over, out);
      under = std::min(under, std::abs(corner.at.x) > 0.19f ? out : 1.0f);
    }
  }
  EXPECT_NEAR(over, 0.22f, 0.001f);
  EXPECT_NEAR(under, 0.2f, 0.001f);
}

TEST_F(ShellsTest, LaysAStrapOverItsFacesOnTheSameBones) {
  const Vector3 hips = Joint("Hips");
  const std::string shell =
      absl::StrCat(kTube,
                   "rings { bone: \"LeftUpLeg\" at { x: -0.09 y: -0.5 } "
                   "width: 0.2 depth: 0.1 } sides: 10 ");
  const std::size_t bare = Cut("Hips", shell).size();

  const std::vector<SkinCorner> strapped = Cut(
      "Hips", absl::StrCat(shell,
                           "straps { from_turn: -170 from_ring: 0.2 "
                           "to_turn: 170 to_ring: 1.8 width: 0.02 height: 0.01 "
                           "color: 0xFF0000FF buckles: 0.5 studs: 2 }"));

  ASSERT_GT(strapped.size(), bare);
  int tops = 0;
  for (std::size_t i = bare; i < strapped.size(); i += 3) {
    const Color& color = strapped[i].color;
    if (color.r != 255 || color.g != 0) {
      continue;
    }
    ++tops;
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(strapped[i].at, strapped[i + 1].at),
                                strapped[i + 2].at),
                     1.0f / 3.0f);
    EXPECT_GT(Across({.at = middle}, hips), 1.0f);
    if (strapped[i].at.y > hips.y - 0.25f) {
      EXPECT_GT(WeightOf(strapped[i], "Hips"), 0.99f);
    }
  }
  EXPECT_GE(tops, 20);
}

TEST_F(ShellsTest, MirrorsAPlateWithItsStraps) {
  constexpr std::string_view kPlate =
      "facing { x: 1 z: 1 } sweep: 120 lames: 2 flare: 0.01 thickness: 0.01 "
      "rim: 0.01 point: 0.02 rings { width: 0.1 } "
      "rings { at { x: 0.01 y: -0.2 } width: 0.09 } "
      "straps { from_turn: -40 to_turn: 50 to_ring: 1 width: 0.02 "
      "height: 0.005 buckles: 0.7 }";
  const std::vector<SkinCorner> left = Cut("LeftUpLeg", kPlate);

  const std::vector<SkinCorner> right = Cut("LeftUpLeg", kPlate, 1);

  ASSERT_EQ(left.size(), right.size());
  for (const SkinCorner& corner : left) {
    const Vector3 mirrored{-corner.at.x, corner.at.y, corner.at.z};
    EXPECT_TRUE(std::ranges::any_of(right,
                                    [&](const SkinCorner& other) {
                                      return Vector3Distance(
                                                 other.at, mirrored) < 0.0005f;
                                    }))
        << corner.at.x << ", " << corner.at.y << ", " << corner.at.z;
  }
  EXPECT_FLOAT_EQ(WeightOf(right[0], "RightUpLeg"), 1.0f);
}

TEST_F(ShellsTest, IsEmptyOnAJointThatTheModelLacks) {
  EXPECT_TRUE(Cut("Tail", kTube).empty());
}
