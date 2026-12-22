#include "client/ui/gilded.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/i18n/translations.h"
#include "client/ui/theme.h"

namespace nanommo::gilded {

namespace {

Fonts fonts;

ImVec4 Float4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

ImVec4 Float4(ImU32 color, float alpha) {
  ImVec4 out = Float4(color);
  out.w = alpha;
  return out;
}

void FillPathGradient(ImDrawList* draw, float top_y, float bottom_y, ImU32 top,
                      ImU32 bottom) {
  const int first = draw->VtxBuffer.Size;
  draw->PathFillConvex(top);
  ImGui::ShadeVertsLinearColorGradientKeepAlpha(
      draw, first, draw->VtxBuffer.Size, {0.0f, top_y}, {0.0f, bottom_y}, top,
      bottom);
}

void DrawPanel(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  constexpr float kAlpha = 0.96f;
  const float cut = Ui(10.0f);
  const ImVec2 drop = Ui(ImVec2{3.0f, 4.0f});
  PathPanel(draw, {min.x + drop.x, min.y + drop.y},
            {max.x + drop.x, max.y + drop.y}, cut);
  draw->PathFillConvex(Faded(IM_COL32_BLACK, 0.45f * kAlpha));

  PathPanel(draw, min, max, cut);
  FillPathGradient(draw, min.y, max.y, Faded(IM_COL32(44, 21, 24, 255), kAlpha),
                   Faded(IM_COL32(20, 9, 11, 255), kAlpha));

  PathPanel(draw, min, max, cut);
  draw->PathStroke(Faded(colors::kBrass, kAlpha), ImDrawFlags_Closed, Ui(1.6f));
  const float inset = Ui(3.5f);
  PathPanel(draw, {min.x + inset, min.y + inset},
            {max.x - inset, max.y - inset}, cut * 0.75f);
  draw->PathStroke(Faded(colors::kGoldLight, 0.12f * kAlpha),
                   ImDrawFlags_Closed, std::max(1.0f, Ui(0.8f)));
}

// Gold when lit, otherwise dark wine. Returns the face, for its label.
ButtonFace DrawButtonFace(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                          bool hovered, bool held, bool enabled) {
  const float depth = ButtonShadow(max.y - min.y);
  const float sunk = held ? depth : 0.0f;
  ImU32 top = lit ? IM_COL32(242, 196, 96, 255) : IM_COL32(104, 18, 30, 255);
  ImU32 bottom = lit ? IM_COL32(170, 110, 22, 255) : IM_COL32(50, 8, 14, 255);
  ImU32 rim = lit ? IM_COL32(104, 66, 16, 255) : colors::kBrass;
  ImU32 ink = lit ? colors::kNight : colors::kPaper;
  float light = lit ? 0.5f : 0.16f;
  if (!enabled) {
    top = IM_COL32(56, 47, 48, 255);
    bottom = IM_COL32(34, 27, 28, 255);
    rim = Faded(colors::kBrass, 0.45f);
    ink = colors::kFaint;
    light = 0.06f;
  } else if (hovered) {
    top = lit ? IM_COL32(255, 226, 140, 255) : IM_COL32(140, 26, 40, 255);
    bottom = lit ? IM_COL32(204, 140, 34, 255) : IM_COL32(72, 11, 19, 255);
    rim = lit ? IM_COL32(132, 88, 22, 255) : colors::kGoldDark;
    ink = lit ? colors::kNight : colors::kGoldLight;
  }
  if (held) {
    std::swap(top, bottom);
  }
  const ButtonFace face{.min = {min.x, min.y + sunk},
                        .max = {max.x, max.y - depth + sunk},
                        .ink = ink};
  const float cut = std::min(Ui(7.0f), (face.max.y - face.min.y) * 0.25f);
  if (!held) {
    PathPanel(draw, {min.x, min.y + depth}, max, cut);
    draw->PathFillConvex(Faded(IM_COL32_BLACK, 0.55f));
  }
  PathPanel(draw, face.min, face.max, cut);
  FillPathGradient(draw, face.min.y, face.max.y, top, bottom);
  const float thin = std::max(1.0f, Ui(0.8f));
  if (!held) {
    const float inset = Ui(2.0f);
    draw->AddLine({face.min.x + cut, face.min.y + inset},
                  {face.max.x - cut, face.min.y + inset},
                  Faded(colors::kGoldLight, light), thin);
  }
  PathPanel(draw, face.min, face.max, cut);
  draw->PathStroke(rim, ImDrawFlags_Closed, std::max(1.0f, Ui(1.3f)));
  return face;
}

// From 0 to 1, the same for each seed.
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

Dressed::Dressed() : before_(ImGui::GetStyle()) {
  ImGuiStyle style;
  style.WindowPadding = {16.0f, 12.0f};
  style.FramePadding = {10.0f, 6.0f};
  style.ItemSpacing = {8.0f, 7.0f};
  style.ItemInnerSpacing = {6.0f, 5.0f};
  style.CellPadding = {6.0f, 4.0f};
  style.IndentSpacing = 18.0f;
  style.ScrollbarSize = 10.0f;
  style.GrabMinSize = 12.0f;
  style.WindowRounding = 0.0f;
  style.ChildRounding = 0.0f;
  style.FrameRounding = 0.0f;
  style.PopupRounding = 0.0f;
  style.ScrollbarRounding = 2.0f;
  style.GrabRounding = 0.0f;
  style.TabRounding = 0.0f;
  style.WindowBorderSize = 0.0f;
  style.ChildBorderSize = 0.0f;
  style.FrameBorderSize = 1.0f;
  style.PopupBorderSize = 1.0f;
  style.WindowTitleAlign = {0.5f, 0.5f};
  style.SeparatorTextAlign = {0.5f, 0.5f};
  style.SeparatorTextBorderSize = 1.0f;

  ImVec4* c = style.Colors;
  c[ImGuiCol_Text] = Float4(colors::kPaper);
  c[ImGuiCol_TextDisabled] = Float4(colors::kMuted);
  c[ImGuiCol_WindowBg] = Float4(colors::kNight, 0.94f);
  c[ImGuiCol_ChildBg] = Float4(colors::kNight, 0.0f);
  c[ImGuiCol_PopupBg] = Float4(IM_COL32(22, 10, 12, 255), 0.97f);
  c[ImGuiCol_Border] = Float4(colors::kBrass, 0.8f);
  c[ImGuiCol_BorderShadow] = Float4(colors::kNight, 0.0f);
  c[ImGuiCol_FrameBg] = Float4(colors::kNight, 0.85f);
  c[ImGuiCol_FrameBgHovered] = Float4(IM_COL32(40, 10, 15, 255));
  c[ImGuiCol_FrameBgActive] = Float4(IM_COL32(56, 12, 19, 255));
  c[ImGuiCol_TitleBg] = Float4(colors::kWine);
  c[ImGuiCol_TitleBgActive] = Float4(colors::kCrimson);
  c[ImGuiCol_TitleBgCollapsed] = Float4(colors::kWine, 0.6f);
  c[ImGuiCol_MenuBarBg] = Float4(colors::kCoal);
  c[ImGuiCol_ScrollbarBg] = Float4(colors::kNight, 0.0f);
  c[ImGuiCol_ScrollbarGrab] = Float4(colors::kWine);
  c[ImGuiCol_ScrollbarGrabHovered] = Float4(colors::kCrimson);
  c[ImGuiCol_ScrollbarGrabActive] = Float4(colors::kRed);
  c[ImGuiCol_CheckMark] = Float4(colors::kGold);
  c[ImGuiCol_CheckboxSelectedBg] = Float4(colors::kWine);
  c[ImGuiCol_SliderGrab] = Float4(colors::kGoldDark);
  c[ImGuiCol_SliderGrabActive] = Float4(colors::kGold);
  c[ImGuiCol_Button] = Float4(colors::kWine, 0.9f);
  c[ImGuiCol_ButtonHovered] = Float4(colors::kCrimson);
  c[ImGuiCol_ButtonActive] = Float4(colors::kRed);
  c[ImGuiCol_Header] = Float4(colors::kWine, 0.85f);
  c[ImGuiCol_HeaderHovered] = Float4(colors::kCrimson, 0.7f);
  c[ImGuiCol_HeaderActive] = Float4(colors::kCrimson);
  c[ImGuiCol_Separator] = Float4(colors::kBrass, 0.6f);
  c[ImGuiCol_SeparatorHovered] = Float4(colors::kGoldDark);
  c[ImGuiCol_SeparatorActive] = Float4(colors::kGold);
  c[ImGuiCol_ResizeGrip] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  c[ImGuiCol_ResizeGripHovered] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  c[ImGuiCol_ResizeGripActive] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
  c[ImGuiCol_InputTextCursor] = Float4(colors::kGold);
  c[ImGuiCol_Tab] = Float4(colors::kWine, 0.6f);
  c[ImGuiCol_TabHovered] = Float4(colors::kCrimson);
  c[ImGuiCol_TabSelected] = Float4(colors::kCrimson, 0.9f);
  c[ImGuiCol_TabSelectedOverline] = Float4(colors::kGold);
  c[ImGuiCol_TabDimmed] = Float4(colors::kWine, 0.4f);
  c[ImGuiCol_TabDimmedSelected] = Float4(colors::kWine);
  c[ImGuiCol_TabDimmedSelectedOverline] = Float4(colors::kGoldDark);
  c[ImGuiCol_PlotLines] = Float4(colors::kGold);
  c[ImGuiCol_PlotLinesHovered] = Float4(colors::kFlame);
  c[ImGuiCol_PlotHistogram] = Float4(colors::kGoldDark);
  c[ImGuiCol_PlotHistogramHovered] = Float4(colors::kGold);
  c[ImGuiCol_TableHeaderBg] = Float4(colors::kWine, 0.7f);
  c[ImGuiCol_TableBorderStrong] = Float4(colors::kBrass, 0.6f);
  c[ImGuiCol_TableBorderLight] = Float4(colors::kBrass, 0.3f);
  c[ImGuiCol_TableRowBg] = Float4(colors::kNight, 0.0f);
  c[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.03f);
  c[ImGuiCol_TextLink] = Float4(colors::kFlame);
  c[ImGuiCol_TextSelectedBg] = Float4(colors::kCrimson, 0.6f);
  c[ImGuiCol_TreeLines] = Float4(colors::kBrass, 0.5f);
  c[ImGuiCol_DragDropTarget] = Float4(colors::kGold);
  c[ImGuiCol_DragDropTargetBg] = Float4(colors::kGold, 0.1f);
  c[ImGuiCol_NavCursor] = Float4(colors::kGold);
  c[ImGuiCol_NavWindowingHighlight] = Float4(colors::kGold, 0.7f);
  c[ImGuiCol_NavWindowingDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);
  c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.6f);

  style.ScaleAllSizes(UiScale());
  // Scaling rounds down, which would lose a one-point border or cursor.
  style.FrameBorderSize = std::max(style.FrameBorderSize, 1.0f);
  style.InputTextCursorSize = std::max(style.InputTextCursorSize, 1.0f);
  style.PopupBorderSize = std::max(style.PopupBorderSize, 1.0f);
  style.SeparatorTextBorderSize = std::max(style.SeparatorTextBorderSize, 1.0f);
  // ImGui multiplies a tooltip's distance from the mouse by this.
  style.MouseCursorScale = std::max(UiScale(), 1.5f);
  style.FontSizeBase = kTextSize;
  style.FontScaleMain = UiScale();
  ImGui::GetStyle() = style;
  ImGui::PushFont(GetFonts().text, 0.0f);
}

Dressed::~Dressed() {
  ImGui::PopFont();
  ImGui::GetStyle() = before_;
}

void PathPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float cut) {
  draw->PathLineTo({min.x + cut, min.y});
  draw->PathLineTo({max.x - cut, min.y});
  draw->PathLineTo({max.x, min.y + cut});
  draw->PathLineTo({max.x, max.y - cut});
  draw->PathLineTo({max.x - cut, max.y});
  draw->PathLineTo({min.x + cut, max.y});
  draw->PathLineTo({min.x, max.y - cut});
  draw->PathLineTo({min.x, min.y + cut});
}

void DrawDivider(ImDrawList* draw, ImVec2 left, float width) {
  const float middle = left.x + width / 2.0f;
  const float thickness = std::max(1.0f, Ui(1.0f));
  draw->AddRectFilledMultiColor({left.x, left.y}, {middle, left.y + thickness},
                                Faded(colors::kGoldDark, 0.0f),
                                colors::kGoldDark, colors::kGoldDark,
                                Faded(colors::kGoldDark, 0.0f));
  draw->AddRectFilledMultiColor(
      {middle, left.y}, {left.x + width, left.y + thickness}, colors::kGoldDark,
      Faded(colors::kGoldDark, 0.0f), Faded(colors::kGoldDark, 0.0f),
      colors::kGoldDark);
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

void BeginPanel(const char* name, ImGuiWindowFlags flags) {
  ImGui::Begin(name, nullptr,
               flags | ImGuiWindowFlags_NoTitleBar |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoCollapse |
                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
  // The window keeps its English name as its ID.
  const std::string title = Tr(Shown(name).c_str());
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 min = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  draw->PushClipRectFullScreen();
  DrawPanel(draw, min, {min.x + size.x, min.y + size.y});
  if (!title.empty()) {
    const float under = Ui(34.0f);
    DrawTitle(draw, {min.x + size.x / 2.0f, min.y + Ui(9.0f)}, Ui(19.0f),
              title.c_str());
    DrawDivider(draw, {min.x + Ui(18.0f), min.y + under}, size.x - Ui(36.0f));
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), under + Ui(10.0f)));
  }
  draw->PopClipRect();
}

void EndPanel() { ImGui::End(); }

float ButtonShadow(float height) {
  return std::max(Ui(2.0f), std::round(height * 0.06f));
}

bool GameButton(const char* label, float width, bool primary, bool enabled,
                ImGuiButtonFlags flags) {
  const std::string text = Tr(Shown(label).c_str());
  ImFont* font = GetFonts().title;
  float text_size = primary ? Ui(17.0f) : Ui(15.0f);
  ImVec2 extent = font->CalcTextSizeA(text_size, FLT_MAX, 0.0f, text.c_str());
  if (width < 0.0f) {
    width = ImGui::GetContentRegionAvail().x;
  } else if (width == 0.0f) {
    width = extent.x + Ui(36.0f);
  }
  const ImVec2 size{width, Ui(kButtonHeight)};
  ImGui::BeginDisabled(!enabled);
  const bool clicked = ImGui::InvisibleButton(label, size, flags) && enabled;
  ImGui::EndDisabled();
  const bool hovered = enabled && ImGui::IsItemHovered();
  const bool held = enabled && ImGui::IsItemActive();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ButtonFace face =
      DrawButtonFace(draw, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                     primary, hovered, held, enabled);
  const float room = face.max.x - face.min.x - Ui(16.0f);
  if (extent.x > room && room > 0.0f) {
    text_size *= room / extent.x;
    extent = font->CalcTextSizeA(text_size, FLT_MAX, 0.0f, text.c_str());
  }
  draw->AddText(font, text_size,
                {(face.min.x + face.max.x - extent.x) / 2.0f,
                 (face.min.y + face.max.y - extent.y) / 2.0f},
                face.ink, text.c_str());
  return clicked;
}

void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit) {
  const float cut = Ui(4.0f);
  PathPanel(draw, min, max, cut);
  FillPathGradient(draw, min.y, max.y, IM_COL32(6, 3, 4, 240),
                   IM_COL32(30, 14, 16, 240));
  const float rise = (max.y - min.y) * 0.6f;
  draw->AddRectFilledMultiColor(
      {min.x + cut, max.y - rise}, {max.x - cut, max.y - Ui(1.0f)},
      Faded(colors::kGold, 0.0f), Faded(colors::kGold, 0.0f),
      Faded(colors::kGold, 0.12f * lit), Faded(colors::kGold, 0.12f * lit));
  PathPanel(draw, min, max, cut);
  draw->PathStroke(Mixed(colors::kBrass, colors::kGold, lit),
                   ImDrawFlags_Closed, std::max(1.0f, Ui(1.2f)));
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
