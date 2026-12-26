#include "client/scenery/splashes.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/scenery/territory.h"
#include "client/scenery/wake.h"

namespace {

using nanommo::Swim;

constexpr auto kFlat = [](float, float) { return 0.0f; };

class SplashesTest : public testing::Test {
 protected:
  void SetUp() override {
    auto window = nanommo::Window::Create("splashes", 64, 64,
                                          nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok()) << window.status();
    window_ = *std::move(window);
    splashes_ = std::make_unique<nanommo::Splashes>(
        nanommo::Liquid{.shallow = BLUE, .edge = WHITE}, false, Shader{});
  }

  void TearDown() override {
    splashes_.reset();
    window_.reset();
  }

  int Shown(Swim swim, float strokes = 0.0f,
            const nanommo::Territory& territory = {}) {
    const nanommo::Figure figure{
        .id = 7, .depth = 1.3f, .swim = swim, .strokes = strokes};
    splashes_->Follow({figure}, territory);
    splashes_->Update(0.05f, kFlat);
    return splashes_->triangles();
  }

  std::unique_ptr<nanommo::Window> window_;
  std::unique_ptr<nanommo::Splashes> splashes_;
};

}  // namespace

TEST_F(SplashesTest, ComeFromADiveAndAreGoneSoonAfter) {
  EXPECT_EQ(Shown(Swim::kSurface), 0);
  EXPECT_EQ(Shown(Swim::kSurface), 0);
  EXPECT_GT(Shown(Swim::kUnder), 0);
  splashes_->Follow({});
  for (int frame = 0; frame < 40; ++frame) {
    splashes_->Update(0.1f, kFlat);
  }
  EXPECT_EQ(splashes_->triangles(), 0);
}

TEST_F(SplashesTest, LeaveOutTheSwimmersOfAnotherLand) {
  constexpr nanommo::Territory kBeside{.north = 1.0f};
  Shown(Swim::kSurface, 0.0f, kBeside);
  EXPECT_EQ(Shown(Swim::kUnder, 0.0f, kBeside), 0);
}

TEST_F(SplashesTest, DropsFallFromTheWetUntilTheyDry) {
  nanommo::Figure figure{.id = 7, .height = 1.8f, .wet = 1.0f, .soaked = 1.8f};
  const auto dripping = [&] {
    int most = 0;
    for (int frame = 0; frame < 30; ++frame) {
      splashes_->Follow({figure});
      splashes_->Update(0.05f, kFlat);
      most = std::max(most, splashes_->triangles());
    }
    return most;
  };
  EXPECT_GT(dripping(), 0);
  figure.wet = 0.3f;
  dripping();
  EXPECT_EQ(dripping(), 0);
}

TEST(Wake, KeepsTheCourseOfASwimmerAndNoneOfAWader) {
  nanommo::Wake wake;
  wake.Stir(1, 0.0f, 0.0f, 1.3f, 0.0f, true);
  wake.Stir(1, 0.0f, 1.0f, 1.3f, 0.5f, true);
  wake.Stir(1, 1.0f, 1.0f, 1.3f, 1.0f, true);
  wake.Stir(1, 2.0f, 1.0f, 0.4f, 1.5f);
  ASSERT_EQ(wake.ripples().size(), 4u);
  EXPECT_EQ(wake.ripples()[0].course, 0);
  EXPECT_EQ(wake.ripples()[1].course, 1);
  EXPECT_EQ(wake.ripples()[2].course, 1 + nanommo::Wake::kCourses / 4);
  EXPECT_EQ(wake.ripples()[3].course, 0);
}
