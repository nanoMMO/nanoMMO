#include "client/scenery/blaze.h"

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/scenery/territory.h"

TEST(Blaze, BurnsOnThoseInLavaAndGoesOutAfterwards) {
  const auto window = nanommo::Window::Create(
      "blaze", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok()) << window.status();
  nanommo::Blaze blaze(Shader{});
  const Camera3D camera{.position = {0.0f, 2.0f, 5.0f},
                        .up = {0.0f, 1.0f, 0.0f}};
  nanommo::Figure figure{.id = 3, .height = 1.8f, .charred = 1.0f};
  const auto shown = [&](const nanommo::Territory& territory = {}) {
    blaze.Update(
        {figure}, camera, [](float, float) { return 0.0f; }, 0.1f, territory);
    return blaze.triangles();
  };
  EXPECT_EQ(shown(), 0);
  figure.burning = true;
  EXPECT_GT(shown(), 0);
  EXPECT_EQ(shown({.north = 1.0f}), 0);
  figure.burning = false;
  EXPECT_EQ(shown(), 0);
}
