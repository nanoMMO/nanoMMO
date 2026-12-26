#include "client/scenery/knots.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"

namespace {
constexpr int kMeadows = 0;
constexpr int kAcross = 96;

class KnotsTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    terrain_ = std::make_unique<nanommo::Terrain>(
        1, nanommo::ShapeOf(world, kMeadows));
    knots_ = std::make_unique<nanommo::Knots>();
    knots_->Hang(*terrain_, kMeadows);
  }

  Vector3 Feet(const nanommo::Knot& knot, float away) const {
    return {knot.at.x + away, terrain_->Height(knot.at.x + away, knot.at.z),
            knot.at.z};
  }

  std::vector<Color> Picture(const nanommo::Knot& knot, float past = 0.0f,
                             bool follows = false) {
    const Camera3D camera{
        .position = Vector3Add(knot.at, {0.0f, 1.0f, 6.0f}),
        .target = Vector3Add(knot.at, {0.0f, -past / 6, -past}),
        .up = {0.0f, 1.0f, 0.0f},
        .fovy = 45.0f,
        .projection = CAMERA_PERSPECTIVE};
    const RenderTexture2D target = LoadRenderTexture(kAcross, kAcross);
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode3D(camera);
    draws_ =
        knots_->Draw(camera, nanommo::LookOf(kMeadows).atmosphere, follows,
                     [&knot](const BoundingBox& box) {
                       return box.min.x < knot.at.x && box.max.x > knot.at.x &&
                              box.min.z < knot.at.z && box.max.z > knot.at.z;
                     });
    EndMode3D();
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    Color* colors = LoadImageColors(image);
    std::vector<Color> picture(colors, colors + kAcross * kAcross);
    UnloadImageColors(colors);
    UnloadImage(image);
    UnloadRenderTexture(target);
    return picture;
  }

  std::unique_ptr<nanommo::Window> window_;
  std::unique_ptr<nanommo::Terrain> terrain_;
  std::unique_ptr<nanommo::Knots> knots_;
  int draws_ = 0;
};

bool Lit(Color color) { return color.r > 8 || color.g > 8 || color.b > 8; }

// Share of the pixels within `half` of the middle.
float LitInTheMiddle(const std::vector<Color>& picture, int half) {
  int lit = 0;
  for (int y = kAcross / 2 - half; y < kAcross / 2 + half; ++y) {
    for (int x = kAcross / 2 - half; x < kAcross / 2 + half; ++x) {
      lit += Lit(picture[y * kAcross + x]) ? 1 : 0;
    }
  }
  return static_cast<float>(lit) / static_cast<float>(4 * half * half);
}

int Different(const std::vector<Color>& a, const std::vector<Color>& b) {
  int different = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    different += ColorIsEqual(a[i], b[i]) ? 0 : 1;
  }
  return different;
}

}  // namespace

TEST_F(KnotsTest, HangOneOverEachGateInTheColorOfTheLandItLeadsTo) {
  const auto gates =
      std::ranges::count(nanommo::Gates(), kMeadows, &nanommo::Gate::land);
  ASSERT_EQ(std::ssize(knots_->all()), gates);
  for (const nanommo::Knot& knot : knots_->all()) {
    const nanommo::Gate* gate = nanommo::GateBetween(kMeadows, knot.to);
    ASSERT_NE(gate, nullptr);
    EXPECT_EQ(knot.at.x, gate->place.x);
    EXPECT_EQ(knot.at.z, gate->place.z);
    EXPECT_GT(knot.at.y, terrain_->Height(knot.at.x, knot.at.z) + 1.5f);
    for (const nanommo::Knot& other : knots_->all()) {
      EXPECT_EQ(ColorIsEqual(knot.color, other.color), knot.to == other.to);
    }
  }
  EXPECT_EQ(knots_->Lights(1.0f).size(), knots_->all().size());
}

TEST_F(KnotsTest, HangInOneLandBesideThoseOfAnother) {
  constexpr int kAshlands = 1;
  const std::size_t before = knots_->all().size();
  const auto gates =
      std::ranges::count(nanommo::Gates(), kAshlands, &nanommo::Gate::land);
  ASSERT_GT(gates, 0);
  knots_->Hang(*terrain_, kAshlands);
  EXPECT_EQ(knots_->all().size(), before + gates);
  knots_->Clear();
  EXPECT_TRUE(knots_->all().empty());
}

TEST_F(KnotsTest, RageAsAPlayerComesNear) {
  const nanommo::Knot& knot = knots_->all().front();
  const float before = knot.phase;
  for (int i = 0; i < 120; ++i) {
    knots_->Update(1.0f / 60.0f, Feet(knot, 20.0f));
  }
  const float calm = knot.phase - before;
  EXPECT_NEAR(knot.anger, 0.0f, 0.01f);
  for (int i = 0; i < 120; ++i) {
    knots_->Update(1.0f / 60.0f, Feet(knot, 1.0f));
  }
  EXPECT_GT(knot.anger, 0.9f);
  EXPECT_GT(knot.phase - before - calm, 1.3f * calm);
}

TEST_F(KnotsTest, DrawTheOnesInViewAndMove) {
  const nanommo::Knot& knot = knots_->all().front();
  knots_->Update(0.5f, Feet(knot, 1.0f));
  const std::vector<Color> before = Picture(knot);
  EXPECT_EQ(draws_, 1);
  const auto drawn = std::ranges::count_if(before, Lit);
  EXPECT_GT(drawn, kAcross * kAcross / 20);
  EXPECT_LT(drawn, kAcross * kAcross / 2);
  knots_->Update(0.1f, Feet(knot, 1.0f));
  EXPECT_GT(Different(before, Picture(knot)), 200);
}

TEST_F(KnotsTest, ShrinkInFrontOfThePlayerTheCameraFollows) {
  const nanommo::Knot& knot = knots_->all().front();
  for (int i = 0; i < 6; ++i) {
    knots_->Update(0.37f, Feet(knot, 3.0f));
    EXPECT_GT(LitInTheMiddle(Picture(knot, 3.0f), 8), 0.5f);
    EXPECT_LT(LitInTheMiddle(Picture(knot, 3.0f, true), 8), 0.02f);
    EXPECT_GT(LitInTheMiddle(Picture(knot, -3.0f, true), 8), 0.5f);
  }
}

TEST_F(KnotsTest, StayWholeBesideThePlayerAndCloseToTheLens) {
  const nanommo::Knot& knot = knots_->all().front();
  const auto camera = [&](Vector3 eye, Vector3 chest) {
    return Camera3D{.position = Vector3Add(knot.at, eye),
                    .target = Vector3Add(knot.at, chest),
                    .up = {0.0f, 1.0f, 0.0f},
                    .fovy = 45.0f,
                    .projection = CAMERA_PERSPECTIVE};
  };
  EXPECT_EQ(nanommo::Knots::Fits(knot, camera({3, 0, 5}, {3, 0, -3}), 1), 1);
  const Camera3D past = camera({1, 0, 5}, {1, 0, -3});
  const float beside = nanommo::Knots::Fits(knot, past, 1);
  EXPECT_GT(beside, 0.2f);
  EXPECT_LT(beside, 0.6f);
  EXPECT_EQ(nanommo::Knots::Fits(knot, past, 0), 1);
  float before = 1.0f;
  for (float away = 4.0f; away > 0.5f; away -= 0.05f) {
    const float left =
        nanommo::Knots::Fits(knot, camera({0, 0, away}, {0, 0, 9}), 1);
    EXPECT_LE(left, before);
    EXPECT_LT(before - left, 0.05f);
    // The whips end before the lens.
    EXPECT_LT(2.4f * left * knot.size, away);
    before = left;
  }
  EXPECT_LT(before, 0.05f);
}

TEST_F(KnotsTest, HoldEachPose) {
  const nanommo::Knot& knot = knots_->all().front();
  int poses = 0;
  float last = knot.shown;
  for (int i = 0; i < 60; ++i) {
    knots_->Update(1.0f / 60.0f, Feet(knot, 1.0f));
    poses += knot.shown != last ? 1 : 0;
    last = knot.shown;
  }
  EXPECT_NEAR(poses, 12, 2);
}

TEST_F(KnotsTest, SwallowTheOneBesideThem) {
  const nanommo::Knot& knot = knots_->all().front();
  EXPECT_EQ(knots_->Swallow(Feet(knot, 6.0f), 3.0f), nullptr);
  const Vector3 from = Feet(knot, 2.0f);
  EXPECT_EQ(knots_->Swallow(from, 3.0f), &knot);

  EXPECT_EQ(nanommo::Knots::Drawn(0.0f), 0.0f);
  EXPECT_EQ(nanommo::Knots::Drawn(nanommo::Knots::kSwallow), 1.0f);
  EXPECT_LT(Vector3Distance(nanommo::Knots::Path(knot.at, from, 0.0f), from),
            1e-3f);
  const Vector3 gone = nanommo::Knots::Path(knot.at, from, 1.0f);
  EXPECT_LT(Vector3Distance(gone, knot.at), nanommo::Knots::kRadius);
}

TEST_F(KnotsTest, ArePickedFromNearby) {
  const nanommo::Knot& knot = knots_->all().front();
  const Vector3 eye = Vector3Add(knot.at, {0.0f, 5.0f, 9.0f});
  const Ray ray{eye, Vector3Normalize(Vector3Subtract(knot.at, eye))};
  EXPECT_EQ(nanommo::PickKnot(knots_->all(), ray, Feet(knot, 3.0f)), &knot);
  EXPECT_EQ(nanommo::PickKnot(knots_->all(), ray, Feet(knot, 30.0f)), nullptr);
  const Vector3 behind = Vector3Add(Feet(knot, 0.0f), {0.0f, 0.0f, -3.0f});
  EXPECT_EQ(nanommo::PickKnot(knots_->all(), ray, behind), nullptr);
  const Ray up{eye, {0.0f, 1.0f, 0.0f}};
  EXPECT_EQ(nanommo::PickKnot(knots_->all(), up, Feet(knot, 3.0f)), nullptr);
}
