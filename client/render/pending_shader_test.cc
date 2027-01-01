#include "client/render/pending_shader.h"

#include <memory>

#include <raylib.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/glsl.h"

namespace {

constexpr const char* kTinted = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
out vec4 pixel;
void main() { pixel = texture(texture0, fragTexCoord) * fragColor; }
)";
constexpr const char* kBroken = R"(#version 330
out vec4 pixel;
void main() { pixel = nowhere; }
)";

class PendingShaderTest : public testing::Test {
 protected:
  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_ =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
};

TEST_F(PendingShaderTest, HasThePlacesThatRaylibFinds) {
  ASSERT_TRUE(window_.ok());
  const Shader ours = nanommo::LoadGlsl(nullptr, kTinted);
  const Shader theirs = LoadShaderFromMemory(nullptr, kTinted);

  for (int k = 0; k < RL_MAX_SHADER_LOCATIONS; ++k) {
    EXPECT_EQ(ours.locs[k] < 0, theirs.locs[k] < 0) << k;
  }
  EXPECT_EQ(ours.locs[SHADER_LOC_VERTEX_COLOR],
            RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR);

  UnloadShader(ours);
  UnloadShader(theirs);
}

TEST_F(PendingShaderTest, StandsInForAShaderThatDoesNotCompile) {
  ASSERT_TRUE(window_.ok());
  nanommo::PendingShader broken = nanommo::HandOverGlsl(nullptr, kBroken);
  nanommo::PendingShader whole = nanommo::HandOverGlsl(nullptr, kTinted);

  EXPECT_EQ(broken.Wait().id, rlGetShaderIdDefault());
  EXPECT_NE(whole.Wait().id, rlGetShaderIdDefault());
  EXPECT_EQ(whole.Wait().id, whole.Wait().id);

  UnloadShader(whole.Wait());
}

}  // namespace
