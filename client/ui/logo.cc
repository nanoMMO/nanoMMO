#include "client/ui/logo.h"

#include <string>

#include <imgui.h>
#include <raylib.h>

#include "client/platform/files.h"
#include "client/ui/gilded.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In pixels, as scripts/logo.py prints them.
constexpr ImVec2 kPicture{2076.0f, 324.0f};
constexpr ImVec2 kLettersMin{38.0f, 38.0f};
constexpr ImVec2 kLettersMax{2038.0f, 286.0f};
constexpr float kLettersWide = kLettersMax.x - kLettersMin.x;
constexpr float kLettersTall = kLettersMax.y - kLettersMin.y;

// Read once. Its id is 0 where it can't be read.
const Texture2D& Picture() {
  static const Texture2D picture = [] {
    const std::string path = AppFolder() + "images/logo.png";
    Texture2D texture{};
    if (IsWindowReady() && Readable(path)) {
      texture = LoadTexture(path.c_str());
    }
    if (texture.id != 0) {
      GenTextureMipmaps(&texture);
      SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
      SetTextureWrap(texture, TEXTURE_WRAP_CLAMP);
    }
    return texture;
  }();
  return picture;
}

}  // namespace

float LogoHeight(float width) { return width * kLettersTall / kLettersWide; }

void DrawLogo(ImDrawList* draw, ImVec2 middle, float width, float alpha) {
  const Texture2D& picture = Picture();
  if (picture.id == 0) {
    const float size = LogoHeight(width);
    gilded::DrawTitle(draw, {middle.x, middle.y - size / 2.0f}, size,
                      "nanoMMO");
    return;
  }
  const float scale = width / kLettersWide;
  const ImVec2 min{middle.x - (kLettersMin.x + kLettersMax.x) / 2.0f * scale,
                   middle.y - (kLettersMin.y + kLettersMax.y) / 2.0f * scale};
  draw->AddImage(static_cast<ImTextureID>(picture.id), min,
                 {min.x + kPicture.x * scale, min.y + kPicture.y * scale},
                 {0.0f, 0.0f}, {1.0f, 1.0f}, Faded(IM_COL32_WHITE, alpha));
}

}  // namespace nanommo
