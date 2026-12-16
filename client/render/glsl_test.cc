#include "client/render/glsl.h"

#include <fstream>
#include <sstream>

#include "gtest/gtest.h"

namespace {

TEST(Glsl, TheBuildEmbedsEachShaderFileAsItIs) {
  std::ifstream file(NANOMMO_SHADERS "/world.frag", std::ios::binary);
  std::stringstream text;
  text << file.rdbuf();
  ASSERT_NE(nanommo::EmbeddedGlsl("world.frag"), nullptr);
  EXPECT_EQ(nanommo::EmbeddedGlsl("world.frag"), text.str());
  EXPECT_EQ(nanommo::EmbeddedGlsl("nowhere.frag"), nullptr);
}

}  // namespace
