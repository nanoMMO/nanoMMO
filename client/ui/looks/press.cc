#include "client/ui/looks/press.h"

#include <array>
#include <cstdint>
#include <map>
#include <utility>

#include <imgui.h>
#include <raylib.h>
#include <rlgl.h>
#include "absl/base/no_destructor.h"

#include "client/render/glsl.h"

namespace nanommo::looks {

namespace {

constexpr int kPixels = 384;
// In frames, for a picture drawn again under the same id.
constexpr int kKept = 240;

struct Print {
  RenderTexture2D sheet{};
  int cut_at = 0;
};

using Prints = std::map<std::pair<unsigned int, ImU32>, Print>;

Prints& Kept() {
  static absl::NoDestructor<Prints> prints;
  return *prints;
}

std::array<float, 4> Channels(ImU32 color) {
  const ImVec4 c = ImGui::ColorConvertU32ToFloat4(color);
  return {c.x, c.y, c.z, c.w};
}

void Press(const Texture2D& picture, const PressCut& cut, Print& print) {
  static const Shader shader = LoadGlslFiles(nullptr, "woodcut.frag");
  if (print.sheet.id == 0) {
    print.sheet = LoadRenderTexture(kPixels, kPixels);
  }
  const auto set = [](const char* name, const auto& value, int type) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &value, type);
  };
  set("ink", Channels(cut.ink), SHADER_UNIFORM_VEC4);
  set("body", Channels(cut.body), SHADER_UNIFORM_VEC4);
  set("tint", cut.tint, SHADER_UNIFORM_FLOAT);
  set("line", cut.line, SHADER_UNIFORM_FLOAT);
  set("gap", cut.gap, SHADER_UNIFORM_FLOAT);
  set("around", cut.around, SHADER_UNIFORM_FLOAT);
  set("margin", cut.margin, SHADER_UNIFORM_FLOAT);
  SetTextureFilter(picture, TEXTURE_FILTER_BILINEAR);
  // Its foot would show through at its top.
  SetTextureWrap(picture, TEXTURE_WRAP_CLAMP);
  BeginTextureMode(print.sheet);
  ClearBackground(BLANK);
  rlDisableColorBlend();
  BeginShaderMode(shader);
  DrawTexturePro(
      picture,
      {0.0f, 0.0f, static_cast<float>(picture.width),
       -static_cast<float>(picture.height)},
      {0.0f, 0.0f, static_cast<float>(kPixels), static_cast<float>(kPixels)},
      {0.0f, 0.0f}, 0.0f, WHITE);
  EndShaderMode();
  rlEnableColorBlend();
  EndTextureMode();
  SetTextureFilter(picture, TEXTURE_FILTER_POINT);
  GenTextureMipmaps(&print.sheet.texture);
  SetTextureFilter(print.sheet.texture, TEXTURE_FILTER_TRILINEAR);
}

}  // namespace

ImTextureID Printed(const Texture2D& picture, const PressCut& cut, bool moves) {
  Print& print = Kept()[{picture.id, cut.body}];
  const int now = ImGui::GetFrameCount();
  if (print.sheet.id == 0 || moves || now - print.cut_at > kKept) {
    Press(picture, cut, print);
    // Apart, for those cut in one frame not to fall due in one frame.
    print.cut_at = now + static_cast<int>(picture.id % 60);
  }
  return static_cast<ImTextureID>(print.sheet.texture.id);
}

}  // namespace nanommo::looks
