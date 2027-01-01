#include "client/render/uniforms.h"

#include <array>
#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/glsl.h"

namespace {

constexpr const char* kCheck = R"(#version 330
uniform int count;
uniform float one;
uniform vec2 two;
uniform vec3 three;
uniform vec3 listed;
uniform vec4 four;
uniform vec4 tint;
uniform mat4 turned;
uniform float floats[3];
uniform vec3 places[2];
uniform vec4 corners[2];
out vec4 pixel;

void main() {
  bool right = count == 7 && one == 0.5 && two == vec2(1.0, 2.0) &&
               three == vec3(3.0, 4.0, 5.0) && listed == vec3(6.0, 7.0, 8.0) &&
               four == vec4(9.0, 10.0, 11.0, 12.0) &&
               tint == vec4(1.0, 0.0, 1.0, 1.0) &&
               turned * vec4(0.0, 0.0, 0.0, 1.0) == vec4(1.0, 2.0, 3.0, 1.0) &&
               floats[0] == 1.0 && floats[1] == 2.0 && floats[2] == 0.0 &&
               places[1] == vec3(4.0, 5.0, 6.0) &&
               corners[1] == vec4(5.0, 6.0, 7.0, 8.0);
  bool unset = count == 0 && one == 0.0 && two == vec2(0.0) &&
               three == vec3(0.0) && listed == vec3(0.0) && four == vec4(0.0) &&
               tint == vec4(0.0) && turned == mat4(0.0) &&
               vec3(floats[0], floats[1], floats[2]) == vec3(0.0) &&
               places[1] == vec3(0.0) && corners[1] == vec4(0.0);
  pixel = vec4(0.0, right ? 1.0 : 0.0, unset ? 1.0 : 0.0, 1.0);
}
)";

Color Drawn(Shader shader) {
  const RenderTexture2D target = LoadRenderTexture(4, 4);
  BeginTextureMode(target);
  BeginShaderMode(shader);
  DrawRectangle(0, 0, 4, 4, WHITE);
  EndShaderMode();
  EndTextureMode();
  const Image image = LoadImageFromTexture(target.texture);
  const Color color = GetImageColor(image, 2, 2);
  UnloadImage(image);
  UnloadRenderTexture(target);
  return color;
}

class UniformsTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    shader_ = nanommo::LoadGlsl(nullptr, kCheck);
  }

  void TearDown() override {
    if (window_) {
      UnloadShader(shader_);
    }
  }

  static void SetAll(const nanommo::Uniforms& uniforms) {
    uniforms.Set("count", 7);
    uniforms.Set("one", 0.5f);
    uniforms.Set("two", Vector2{1.0f, 2.0f});
    uniforms.Set("three", Vector3{3.0f, 4.0f, 5.0f});
    uniforms.Set("listed", std::array{6.0f, 7.0f, 8.0f});
    uniforms.Set("four", Vector4{9.0f, 10.0f, 11.0f, 12.0f});
    uniforms.Set("tint", MAGENTA);
    uniforms.Set("turned", MatrixTranslate(1.0f, 2.0f, 3.0f));
    uniforms.SetAll("floats", std::vector{1.0f, 2.0f});
    uniforms.SetAll("places", std::array{Vector3{}, Vector3{4.0f, 5.0f, 6.0f}});
    uniforms.SetAll("corners",
                    std::array{Vector4{}, Vector4{5.0f, 6.0f, 7.0f, 8.0f}});
    uniforms.Set("absent", 1.0f);
  }

  bool Right() const {
    return ColorIsEqual(Drawn(shader_), Color{0, 255, 0, 255});
  }

  bool Unset() const {
    return ColorIsEqual(Drawn(shader_), Color{0, 0, 255, 255});
  }

  std::unique_ptr<nanommo::Window> window_;
  Shader shader_{};
};

TEST_F(UniformsTest, ArriveWithTheTypeOfTheirValue) {
  const nanommo::Uniforms uniforms(shader_);

  SetAll(uniforms);

  EXPECT_TRUE(Right());
}

TEST_F(UniformsTest, GoBackToAnEarlierValue) {
  const nanommo::Uniforms uniforms(shader_);
  SetAll(uniforms);
  uniforms.Set("one", 0.25f);
  uniforms.SetAll("floats", std::vector{2.0f});
  ASSERT_FALSE(Right());

  SetAll(uniforms);

  EXPECT_TRUE(Right());
}

TEST_F(UniformsTest, StartAgainFromZeroAfterClear) {
  nanommo::Uniforms uniforms(shader_);
  ASSERT_TRUE(Unset());
  uniforms.SetAll("floats", std::vector{1.0f, 2.0f, 3.0f});
  uniforms.SetAll("floats", std::vector{1.0f});
  uniforms.Clear();
  EXPECT_TRUE(Unset());

  SetAll(uniforms);
  EXPECT_TRUE(Right());
  uniforms.Clear();
  EXPECT_TRUE(Unset());
}

}  // namespace
