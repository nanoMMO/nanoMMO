#include "client/render/program.h"

#include <vector>

#include <raylib.h>
#include <rlgl.h>
#include "gtest/gtest.h"

#include "client/platform/window.h"

namespace {

TEST(ProgramPool, LendsAShaderThatWasGivenBack) {
  const auto window = nanommo::Window::Create(
      "test", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool pool;
  unsigned int first = 0;
  {
    const nanommo::Program sea(pool, "sea.vert", "sea.frag");
    first = sea.shader().id;
    ASSERT_NE(first, 0u);
  }

  const nanommo::Program falls(pool, "fall.vert", "fall.frag");
  const nanommo::Program sea(pool, "sea.vert", "sea.frag");
  const nanommo::Program another(pool, "sea.vert", "sea.frag");

  EXPECT_NE(falls.shader().id, first);
  EXPECT_EQ(sea.shader().id, first);
  EXPECT_NE(another.shader().id, first);
}

TEST(ProgramPool, HasWhatWasPrepared) {
  const auto window = nanommo::Window::Create(
      "test", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool pool;
  const std::vector<nanommo::ProgramPool::Files> both = {
      {"sea.vert", "sea.frag"}, {"sea.vert", "sea.frag"}};
  pool.Prepare(both);
  pool.Prepare(both);

  const nanommo::Program sea(pool, "sea.vert", "sea.frag");
  const nanommo::Program another(pool, "sea.vert", "sea.frag");
  EXPECT_EQ(pool.late(), 0);
  const nanommo::Program third(pool, "sea.vert", "sea.frag");
  EXPECT_EQ(pool.late(), 1);

  EXPECT_NE(sea.shader().id, rlGetShaderIdDefault());
  EXPECT_NE(another.shader().id, sea.shader().id);
}

}  // namespace
