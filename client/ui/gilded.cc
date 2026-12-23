#include "client/ui/gilded.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/ui/theme.h"

namespace nanommo::gilded {

namespace {

Fonts fonts;

float Scatter(uint32_t seed) {
  seed ^= seed >> 16;
  seed *= 0x7feb352dU;
  seed ^= seed >> 15;
  seed *= 0x846ca68bU;
  seed ^= seed >> 16;
  return static_cast<float>(seed & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
}

}  // namespace

void LoadFonts(const std::string& folder) {
  fonts.title = LoadFont(folder, "Cinzel-Bold.ttf", "AlegreyaSans-Bold.ttf");
  fonts.text = LoadFont(folder, "AlegreyaSans-Medium.ttf");
}

const Fonts& GetFonts() {
  if (fonts.text != nullptr) {
    return fonts;
  }
  static Fonts fallback;
  fallback.text = fallback.title = ImGui::GetFont();
  return fallback;
}

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text) {
  draw->AddText(font, std::round(size), {std::floor(at.x), std::floor(at.y)},
                color, text);
}

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 top, ImU32 bottom, const char* text) {
  const float offset = std::max(1.0f, size / 14.0f);
  const float alpha =
      static_cast<float>((top >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
  draw->AddText(font, size, {at.x + offset, at.y + offset},
                Faded(IM_COL32_BLACK, 0.85f * alpha), text);
  const int first = draw->VtxBuffer.Size;
  draw->AddText(font, size, at, top, text);
  ImGui::ShadeVertsLinearColorGradientKeepAlpha(
      draw, first, draw->VtxBuffer.Size, {at.x, at.y + size * 0.2f},
      {at.x, at.y + size * 0.85f}, top, bottom);
}

void DrawTitle(ImDrawList* draw, ImVec2 top_centre, float size,
               const char* text) {
  ImFont* font = GetFonts().title;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  DrawGradientText(draw, font, size,
                   {top_centre.x - extent.x / 2.0f, top_centre.y},
                   colors::kGoldLight, colors::kGoldDark, text);
}

void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time, float alpha) {
  draw->AddRectFilled({0.0f, 0.0f}, size, Faded(colors::kNight, alpha));
  constexpr int kEmbers = 90;
  for (int i = 0; i < kEmbers; ++i) {
    const auto seed = static_cast<uint32_t>(i) * 4u;
    const float speed = 0.03f + 0.07f * Scatter(seed);
    const float rise = std::fmod(time * speed + Scatter(seed + 1), 1.0f);
    const float x = size.x * Scatter(seed + 2) +
                    std::sin(time * 0.7f + static_cast<float>(i)) * Ui(14.0f);
    const float y = size.y * (1.05f - 1.1f * rise);
    const float radius = Ui(1.0f + 2.2f * Scatter(seed + 3));
    const float flicker =
        0.6f + 0.4f * std::sin(time * 6.0f + static_cast<float>(i) * 1.7f);
    const float shown = (1.0f - rise) * flicker * alpha;
    const ImU32 color =
        Scatter(seed + 3) > 0.5f ? colors::kEmber : colors::kFlame;
    draw->AddCircleFilled({x, y}, radius * 3.0f, Faded(color, 0.12f * shown));
    draw->AddCircleFilled({x, y}, radius, Faded(color, shown));
  }
}

}  // namespace nanommo::gilded
