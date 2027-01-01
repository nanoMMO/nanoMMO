#include "client/ui/looks/shaded.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <imgui.h>
#include <raylib.h>
#include <rlgl.h>
#include "absl/base/no_destructor.h"

#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

// Value noise that tiles, `cells` to a side.
float Noise(float x, float y, int cells) {
  const auto value = [cells](int i, int j) {
    uint32_t hash = static_cast<uint32_t>(i % cells) * 374761393u +
                    static_cast<uint32_t>(j % cells) * 668265263u +
                    static_cast<uint32_t>(cells) * 2246822519u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    return static_cast<float>((hash ^ (hash >> 16)) & 0xffffu) / 65535.0f;
  };
  const int i = static_cast<int>(x);
  const int j = static_cast<int>(y);
  float u = x - static_cast<float>(i);
  float v = y - static_cast<float>(j);
  u = u * u * (3.0f - 2.0f * u);
  v = v * v * (3.0f - 2.0f * v);
  return std::lerp(std::lerp(value(i, j), value(i + 1, j), u),
                   std::lerp(value(i, j + 1), value(i + 1, j + 1), u), v);
}

Texture2D NoiseTexture() {
  constexpr int kSide = 256;
  Image image = GenImageColor(kSide, kSide, BLACK);
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      const float u = static_cast<float>(x) / kSide;
      const float v = static_cast<float>(y) / kSide;
      float clouds = 0.0f;
      float share = 0.5f / 0.9375f;
      for (int cells = 8; cells <= 64; cells *= 2) {
        const auto side = static_cast<float>(cells);
        clouds += share * Noise(u * side, v * side, cells);
        share *= 0.5f;
      }
      ImageDrawPixel(
          &image, x, y,
          {static_cast<unsigned char>(255.0f * clouds),
           static_cast<unsigned char>(255.0f * Noise(u * 32, v * 32, 32)), 0,
           255});
    }
  }
  const Texture2D texture = LoadTextureFromImage(image);
  UnloadImage(image);
  SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
  return texture;
}

}  // namespace

const InterfaceShaders& Shaders() {
  static const absl::NoDestructor<InterfaceShaders> shaders;
  return *shaders;
}

void BeginShaded(const Program& program, ImVec2 min, ImVec2 max) {
  // Kept until the process ends.
  static const Texture2D noise = NoiseTexture();
  // ImGui works in units of the display, gl_FragCoord in pixels.
  const float point = Ui(1.0f);
  const Vector2 screen{static_cast<float>(GetRenderHeight()),
                       point * static_cast<float>(GetRenderWidth()) /
                           std::max(1.0f, ImGui::GetIO().DisplaySize.x)};
  const Vector4 box{min.x / point, min.y / point, (max.x - min.x) / point,
                    (max.y - min.y) / point};
  BeginShaderMode(program.shader());
  program.Set("screen", screen);
  program.Set("box", box);
  // GuiRenderer empties the batch after a callback, which would drop a texture
  // set through Uniforms.
  constexpr int kSlot = 1;
  program.Set("noise", kSlot);
  rlActiveTextureSlot(kSlot);
  rlEnableTexture(noise.id);
  rlActiveTextureSlot(0);
}

void EndShaded(const ImDrawList* /*list*/, const ImDrawCmd* /*command*/) {
  rlDrawRenderBatchActive();
  rlActiveTextureSlot(1);
  rlDisableTexture();
  rlActiveTextureSlot(0);
  EndShaderMode();
}

}  // namespace nanommo::looks
