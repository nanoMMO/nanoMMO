#include "client/ui/theme.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/base/no_destructor.h"

#include "client/i18n/translations.h"
#include "client/platform/files.h"

namespace nanommo {

namespace {

Fonts fonts;
float scale = 1.0f;

ImVec4 Float4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

ImVec4 Float4(ImU32 color, float alpha) {
  ImVec4 out = Float4(color);
  out.w = alpha;
  return out;
}

// One of the fonts in the folder, or null when it isn't there. Merged, it
// goes into the font added before it, for the letters that one hasn't got.
ImFont* AddFont(const std::string& folder, const char* file,
                bool merge = false) {
  const std::string path = folder + "/" + file;
  if (!Readable(path)) {
    return nullptr;
  }
  ImFontConfig config;
  config.PixelSnapH = true;
  config.MergeMode = merge;
  return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), kTextSize,
                                                  &config);
}

// ImGui's own, for a face that isn't there, so that a client without its
// fonts still has words.
ImFont* OrDefault(ImFont* font) {
  if (font != nullptr) {
    return font;
  }
  ImFontConfig config;
  config.SizePixels = kTextSize;
  return ImGui::GetIO().Fonts->AddFontDefaultVector(&config);
}

}  // namespace

ImU32 Faded(ImU32 color, float share) {
  const float alpha = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF) *
                      std::clamp(share, 0.0f, 1.0f);
  return (color & ~IM_COL32_A_MASK) |
         (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

const Fonts& GetFonts() {
  static Fonts fallback;
  if (fonts.text == nullptr) {
    fallback.text = fallback.bold = fallback.title = fallback.proclamation =
        ImGui::GetFont();
    return fallback;
  }
  return fonts;
}

void LoadFonts(const std::string& folder) {
  fonts.bold = OrDefault(AddFont(folder, "AlegreyaSans-Bold.ttf"));
  fonts.title = AddFont(folder, "Cinzel-Bold.ttf");
  // Cinzel has no ș, ț or ă, which Romanian needs, so those, and any other
  // letter it hasn't got, come from Alegreya Sans's bold.
  if (fonts.title != nullptr) {
    AddFont(folder, "AlegreyaSans-Bold.ttf", true);
  }
  fonts.title = OrDefault(fonts.title);
  // The flourished capitals of the proclamations, with the same letters from
  // Alegreya Sans's bold where it has none.
  fonts.proclamation = AddFont(folder, "CinzelDecorative-Black.ttf");
  if (fonts.proclamation != nullptr) {
    AddFont(folder, "AlegreyaSans-Bold.ttf", true);
  }
  fonts.proclamation =
      fonts.proclamation != nullptr ? fonts.proclamation : fonts.title;
  // Last, as rlImGui merges Font Awesome's icons into the last font added.
  fonts.text = OrDefault(AddFont(folder, "AlegreyaSans-Medium.ttf"));
  ImGui::GetIO().FontDefault = fonts.text;
}

std::string FontFolder() { return AppFolder() + "fonts"; }

float InterfaceScale(float height, float player, float pixels_per_point) {
  constexpr float kReference = 1080.0f;
  constexpr float kSmallest = 0.75f;
  const float screen =
      std::max(height / pixels_per_point / kReference, kSmallest);
  return std::clamp(screen * std::clamp(player, 0.5f, 2.0f), 0.5f, 4.0f) *
         pixels_per_point;
}

float UiScale() { return scale; }

void ApplyTheme(float at) {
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
  // Square, as the panels' and the buttons' edges are, which have their
  // corners cut where a softer look would round them.
  style.FrameRounding = 0.0f;
  style.PopupRounding = 0.0f;
  style.ScrollbarRounding = 2.0f;
  style.GrabRounding = 0.0f;
  style.TabRounding = 0.0f;
  // Our panels draw their own borders.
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
  // A panel draws its own grip, in its cut corner (BeginPanel).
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

  style.ScaleAllSizes(at);
  // Scaling rounds sizes down, which takes a one-point border to nothing under
  // a scale of one, as it does the text cursor in a field, so the borders and
  // the cursor keep a pixel at the least.
  style.FrameBorderSize = std::max(style.FrameBorderSize, 1.0f);
  style.InputTextCursorSize = std::max(style.InputTextCursorSize, 1.0f);
  style.PopupBorderSize = std::max(style.PopupBorderSize, 1.0f);
  style.SeparatorTextBorderSize = std::max(style.SeparatorTextBorderSize, 1.0f);
  // A tooltip goes this many times 16 points right of the mouse and 10 below,
  // which ScaleAllSizes rounds down to nothing under a scale of one, putting
  // it under the pointer, which is as big at each scale.
  style.MouseCursorScale = std::max(at, 1.5f);
  style.FontSizeBase = kTextSize;
  style.FontScaleMain = at;
  ImGui::GetStyle() = style;
  scale = at;
}

namespace {

// Fills the path, as PathFillConvex does, in a colour going from top at the
// height top_y to bottom at bottom_y.
void FillPathGradient(ImDrawList* draw, float top_y, float bottom_y, ImU32 top,
                      ImU32 bottom) {
  const int first = draw->VtxBuffer.Size;
  draw->PathFillConvex(top);
  ImGui::ShadeVertsLinearColorGradientKeepAlpha(
      draw, first, draw->VtxBuffer.Size, {0.0f, top_y}, {0.0f, bottom_y}, top,
      bottom);
}

}  // namespace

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

void DrawDiamond(ImDrawList* draw, ImVec2 centre, float radius, ImU32 fill,
                 ImU32 outline) {
  const ImVec2 top{centre.x, centre.y - radius};
  const ImVec2 right{centre.x + radius, centre.y};
  const ImVec2 bottom{centre.x, centre.y + radius};
  const ImVec2 left{centre.x - radius, centre.y};
  draw->AddQuadFilled(top, right, bottom, left, fill);
  draw->AddQuad(top, right, bottom, left, outline, std::max(1.0f, Ui(1.0f)));
}

void DrawPanel(ImDrawList* draw, ImVec2 min, ImVec2 max, float alpha) {
  const float cut = Ui(10.0f);
  // A shadow, a little below and to the right, so that it lifts off the world.
  const ImVec2 drop = Ui(ImVec2{3.0f, 4.0f});
  PathPanel(draw, {min.x + drop.x, min.y + drop.y},
            {max.x + drop.x, max.y + drop.y}, cut);
  draw->PathFillConvex(Faded(IM_COL32_BLACK, 0.45f * alpha));

  // Dark, a little warmer at the top, as if the fire lit it from above.
  PathPanel(draw, min, max, cut);
  FillPathGradient(draw, min.y, max.y, Faded(IM_COL32(44, 21, 24, 255), alpha),
                   Faded(IM_COL32(20, 9, 11, 255), alpha));

  // Brass round it, and a thin light inside the brass.
  PathPanel(draw, min, max, cut);
  draw->PathStroke(Faded(colors::kBrass, alpha), ImDrawFlags_Closed, Ui(1.6f));
  const float inset = Ui(3.5f);
  PathPanel(draw, {min.x + inset, min.y + inset},
            {max.x - inset, max.y - inset}, cut * 0.75f);
  draw->PathStroke(Faded(colors::kGoldLight, 0.12f * alpha), ImDrawFlags_Closed,
                   std::max(1.0f, Ui(0.8f)));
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
  // The glyphs' boxes are taller than their capitals, so the gradient runs over
  // the middle of the line, where the letters are.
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

std::string Shown(const char* label) {
  const std::string all = label;
  return all.substr(0, all.find("##"));
}

namespace {

// The height of a panel's title, above what's in it.
float TitleHeight() { return Ui(34.0f); }

// A handle across the current window's title, short of its close button when
// it has one, which moves the window as it's dragged, keeping the title on
// the screen. Call it before the window's drawn, which it moves.
void DragByTitle(bool closes) {
  const ImVec2 at = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  const float inset = ImGui::GetStyle().WindowPadding.x;
  // Inside the window's padding, which keeps a window that fits what's in it
  // from growing to fit the handle.
  const float width =
      size.x - 2.0f * inset - (closes ? CloseSize() + Ui(4.0f) : 0.0f);
  if (width <= 0.0f) {
    return;
  }
  const ImVec2 saved = ImGui::GetCursorPos();
  ImGui::SetCursorScreenPos({at.x + inset, at.y});
  ImGui::InvisibleButton("##title", {width, TitleHeight()});
  if (ImGui::IsItemActive() &&
      ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const ImVec2 delta = ImGui::GetIO().MouseDelta;
    const float keep = Ui(60.0f);
    ImGui::SetWindowPos(
        {std::clamp(at.x + delta.x, keep - size.x, screen.x - keep),
         std::clamp(at.y + delta.y, 0.0f, screen.y - TitleHeight())});
  }
  if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
  }
  ImGui::SetCursorPos(saved);
}

}  // namespace

float CloseSize() { return Ui(20.0f); }

bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags,
                float alpha) {
  // Its background, title and close button are ours, drawn here. ImGui moves
  // a window dragged from anywhere in it, which we stop, as the title alone
  // moves it, below.
  const bool movable = (flags & ImGuiWindowFlags_NoMove) == 0;
  const bool shown = ImGui::Begin(
      name, nullptr,
      flags | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground |
          ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
          ImGuiWindowFlags_NoMove);
  const std::string title = Tr(Shown(name).c_str());
  if (movable && !title.empty()) {
    DragByTitle(open != nullptr);
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 min = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  const ImVec2 max{min.x + size.x, min.y + size.y};
  // Under everything in the window, as nothing else is drawn in it yet.
  draw->PushClipRectFullScreen();
  DrawPanel(draw, min, max, alpha);
  if ((flags &
       (ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize)) == 0) {
    // Three short strokes of brass across the bottom right corner, which the
    // window is resized by, as its edges are.
    const float thin = std::max(1.0f, Ui(1.2f));
    for (int stroke = 1; stroke <= 3; ++stroke) {
      const float reach = Ui(4.0f) * static_cast<float>(stroke) + Ui(3.0f);
      const float inset = Ui(7.0f);
      draw->AddLine({max.x - inset - reach, max.y - inset},
                    {max.x - inset, max.y - inset - reach},
                    Faded(colors::kBrass, 0.9f * alpha), thin);
    }
  }
  // In the player's language, while the window keeps its English name as its
  // ID.
  const float title_size = Ui(19.0f);
  if (!title.empty()) {
    DrawTitle(draw, {min.x + size.x / 2.0f, min.y + Ui(9.0f)}, title_size,
              title.c_str());
    DrawDivider(draw, {min.x + Ui(18.0f), min.y + TitleHeight()},
                size.x - Ui(36.0f));
  }
  draw->PopClipRect();

  if (open != nullptr) {
    // A small square with an X in the top right corner, as far in as the
    // window's padding: any further out, and a window that fits what's in it
    // would grow to fit the button, a little more each frame.
    const float button = CloseSize();
    const float inset = ImGui::GetStyle().WindowPadding.x;
    const ImVec2 corner{max.x - button - inset, min.y + Ui(8.0f)};
    const ImVec2 saved = ImGui::GetCursorPos();
    ImGui::SetCursorScreenPos(corner);
    if (ImGui::InvisibleButton("##close", {button, button})) {
      *open = false;
    }
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 middle{corner.x + button / 2.0f, corner.y + button / 2.0f};
    const float arm = button * 0.22f;
    const ImU32 ink = hovered ? colors::kEmber : colors::kMuted;
    if (hovered) {
      draw->AddCircleFilled(middle, button * 0.5f, Faded(colors::kWine, 0.9f));
    }
    draw->AddLine({middle.x - arm, middle.y - arm},
                  {middle.x + arm, middle.y + arm}, ink, Ui(2.0f));
    draw->AddLine({middle.x - arm, middle.y + arm},
                  {middle.x + arm, middle.y - arm}, ink, Ui(2.0f));
    ImGui::SetCursorPos(saved);
  }
  if (!title.empty()) {
    // What's in the panel starts under its title.
    ImGui::SetCursorPosY(
        std::max(ImGui::GetCursorPosY(), TitleHeight() + Ui(10.0f)));
  }
  return shown;
}

void EndPanel() {
  FadeWhenLeftAlone();
  ImGui::End();
}

namespace {

// The share the windows left alone keep, and, by the window's ImGui id, when
// the player last had each under the mouse or in use, by ImGui's clock.
float kept = 1.0f;
std::unordered_map<ImGuiID, double>& Touched() {
  static absl::NoDestructor<std::unordered_map<ImGuiID, double>> touched;
  return *touched;
}

// Each vertex the window and the windows inside it drew this frame, more
// see-through by a share.
void Thin(ImGuiWindow* window, float share) {
  for (ImDrawVert& vertex : window->DrawList->VtxBuffer) {
    const auto alpha =
        static_cast<float>((vertex.col >> IM_COL32_A_SHIFT) & 0xFFu);
    vertex.col =
        (vertex.col & ~IM_COL32_A_MASK) |
        (static_cast<ImU32>(std::lround(alpha * share)) << IM_COL32_A_SHIFT);
  }
  for (ImGuiWindow* child : window->DC.ChildWindows) {
    if (child->Active) {
      Thin(child, share);
    }
  }
}

}  // namespace

void SetFaded(float share) { kept = std::clamp(share, 0.0f, 1.0f); }

float Showing(double seconds, float faded) {
  const auto fading = static_cast<float>(
      std::clamp((seconds - kLeftAlone) / kFading, 0.0, 1.0));
  const float eased = fading * fading * (3.0f - 2.0f * fading);
  return 1.0f - (1.0f - faded) * eased;
}

void FadeWhenLeftAlone() {
  ImGuiWindow* window = ImGui::GetCurrentWindow();
  const double now = ImGui::GetTime();
  // A window that has just opened counts as touched.
  const auto found = Touched().try_emplace(window->ID, now).first;
  const bool in_use =
      ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
      (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
       (ImGui::IsAnyItemActive() || ImGui::GetIO().WantTextInput));
  if (in_use || window->Appearing) {
    found->second = now;
  }
  if (kept >= 1.0f) {
    return;
  }
  const float share = Showing(now - found->second, kept);
  if (share < 1.0f) {
    Thin(window, share);
  }
}

float ButtonShadow(float height) {
  return std::max(Ui(2.0f), std::round(height * 0.06f));
}

ButtonFace DrawButtonFace(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                          bool hovered, bool held, bool enabled) {
  // The panels' shape, with its corners cut, in a colour that darkens towards
  // the bottom, trimmed in brass, on a soft shadow below it. Lit, it's gold,
  // as the titles are, and otherwise the dark wine of the panels' reds. Held,
  // it sinks onto its shadow, its light turned round, as if pressed in.
  const float depth = ButtonShadow(max.y - min.y);
  const float sunk = held ? depth : 0.0f;
  ImU32 top = lit ? IM_COL32(242, 196, 96, 255) : IM_COL32(104, 18, 30, 255);
  ImU32 bottom = lit ? IM_COL32(170, 110, 22, 255) : IM_COL32(50, 8, 14, 255);
  ImU32 rim = lit ? IM_COL32(104, 66, 16, 255) : colors::kBrass;
  ImU32 ink = lit ? colors::kNight : colors::kPaper;
  float light = lit ? 0.5f : 0.16f;
  if (!enabled) {
    // Grey, whatever it would be, with its words faint, which tells it apart
    // from a button that's merely dark.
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
    // A line of light along its top, as if lit from above.
    const float inset = Ui(2.0f);
    draw->AddLine({face.min.x + cut, face.min.y + inset},
                  {face.max.x - cut, face.min.y + inset},
                  Faded(colors::kGoldLight, light), thin);
  }
  PathPanel(draw, face.min, face.max, cut);
  draw->PathStroke(rim, ImDrawFlags_Closed, std::max(1.0f, Ui(1.3f)));
  return face;
}

bool GameButton(const char* label, float width, bool primary, bool enabled) {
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
  const bool clicked = ImGui::InvisibleButton(label, size) && enabled;
  ImGui::EndDisabled();
  const bool hovered = enabled && ImGui::IsItemHovered();
  const bool held = enabled && ImGui::IsItemActive();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ButtonFace face =
      DrawButtonFace(draw, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                     primary, hovered, held, enabled);
  // A label wider than the face, as a long translation can be, gets smaller
  // until it fits on its one line.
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

void DrawBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
             ImU32 /*dark*/, const char* text) {
  share = std::clamp(share, 0.0f, 1.0f);
  draw->AddRectFilled(min, max, Faded(colors::kNight, 0.9f));
  if (share > 0.0f) {
    const ImVec2 full{min.x + (max.x - min.x) * share, max.y};
    draw->AddRectFilled(min, full, color);
    // A bright edge where it ends.
    draw->AddLine({full.x, min.y}, {full.x, max.y},
                  Faded(colors::kGoldLight, 0.6f), std::max(1.0f, Ui(1.0f)));
  }
  draw->AddRect(min, max, colors::kBrass, 0.0f, 0, std::max(1.0f, Ui(1.0f)));
  if (text != nullptr && text[0] != '\0') {
    ImFont* font = GetFonts().bold;
    const float size = std::floor(std::min(Ui(15.0f), (max.y - min.y) * 0.95f));
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    DrawShadowedText(
        draw, font, size,
        {(min.x + max.x - extent.x) / 2.0f, (min.y + max.y - extent.y) / 2.0f},
        colors::kPaper, text);
  }
}

void DrawSlot(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge) {
  draw->AddRectFilled({min.x + Ui(1.0f), min.y + Ui(2.0f)},
                      {max.x + Ui(1.0f), max.y + Ui(2.0f)},
                      Faded(IM_COL32_BLACK, 0.5f));
  // Darker at the top, as a well's shadow falls.
  draw->AddRectFilledMultiColor(
      min, max, IM_COL32(6, 3, 4, 240), IM_COL32(6, 3, 4, 240),
      IM_COL32(34, 16, 18, 240), IM_COL32(34, 16, 18, 240));
  draw->AddRect(min, max, colors::kBrass, 0.0f, 0, std::max(1.0f, Ui(1.4f)));
  const float inset = Ui(2.5f);
  draw->AddRect({min.x + inset, min.y + inset}, {max.x - inset, max.y - inset},
                Faded(colors::kNight, 0.9f), 0.0f, 0, std::max(1.0f, Ui(1.0f)));
  if (((edge >> IM_COL32_A_SHIFT) & 0xFF) != 0) {
    draw->AddRect({min.x - Ui(1.0f), min.y - Ui(1.0f)},
                  {max.x + Ui(1.0f), max.y + Ui(1.0f)}, edge, 0.0f, 0,
                  Ui(2.2f));
    draw->AddRectFilledMultiColor({min.x + inset, min.y + inset},
                                  {max.x - inset, max.y - inset},
                                  Faded(edge, 0.0f), Faded(edge, 0.0f),
                                  Faded(edge, 0.22f), Faded(edge, 0.22f));
  }
}

void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, bool active,
              bool hovered) {
  const float cut = Ui(4.0f);
  // Darker at the top, as a well's shadow falls, as the bag's slots are.
  PathPanel(draw, min, max, cut);
  FillPathGradient(draw, min.y, max.y, IM_COL32(6, 3, 4, 240),
                   IM_COL32(30, 14, 16, 240));
  if (active) {
    // A warm light rising from its floor while it's typed in.
    const float rise = (max.y - min.y) * 0.6f;
    draw->AddRectFilledMultiColor(
        {min.x + cut, max.y - rise}, {max.x - cut, max.y - Ui(1.0f)},
        Faded(colors::kGold, 0.0f), Faded(colors::kGold, 0.0f),
        Faded(colors::kGold, 0.10f), Faded(colors::kGold, 0.10f));
  }
  const ImU32 rim = active    ? colors::kGold
                    : hovered ? colors::kGoldDark
                              : colors::kBrass;
  PathPanel(draw, min, max, cut);
  draw->PathStroke(rim, ImDrawFlags_Closed, std::max(1.0f, Ui(1.2f)));
}

bool SideTab(const char* id, const char* icon, const char* text, bool picked,
             ImU32 ink, bool carved) {
  const float height = Ui(carved ? 34.0f : 30.0f);
  const float width = ImGui::GetContentRegionAvail().x;
  const bool clicked = ImGui::InvisibleButton(id, {width, height});
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRect(min, max, true);
  const float line = std::max(1.0f, Ui(1.0f));
  if (picked) {
    // A glow of crimson from a gold edge on the left, fading to the right,
    // between two lines of gold that fade with it.
    draw->AddRectFilledMultiColor(
        min, max, Faded(colors::kCrimson, 0.6f), Faded(colors::kWine, 0.0f),
        Faded(colors::kWine, 0.0f), Faded(colors::kCrimson, 0.6f));
    for (const float y : {min.y, max.y - line}) {
      draw->AddRectFilledMultiColor(
          {min.x, y}, {max.x, y + line}, Faded(colors::kGoldDark, 0.8f),
          Faded(colors::kGoldDark, 0.0f), Faded(colors::kGoldDark, 0.0f),
          Faded(colors::kGoldDark, 0.8f));
    }
    draw->AddRectFilled(min, {min.x + Ui(3.0f), max.y}, colors::kGold);
  } else if (hovered) {
    draw->AddRectFilledMultiColor(
        min, max, Faded(colors::kWine, 0.6f), Faded(colors::kWine, 0.0f),
        Faded(colors::kWine, 0.0f), Faded(colors::kWine, 0.6f));
  }
  const float middle = (min.y + max.y) / 2.0f;
  float x = min.x + Ui(14.0f);
  if (icon != nullptr) {
    ImFont* font = GetFonts().text;
    const float size = Ui(15.0f);
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, icon);
    const ImU32 color = picked    ? colors::kGold
                        : hovered ? colors::kGoldDark
                                  : Faded(colors::kGoldDark, 0.7f);
    draw->AddText(font, size,
                  {x + (Ui(18.0f) - extent.x) / 2.0f, middle - extent.y / 2.0f},
                  color, icon);
    x += Ui(28.0f);
  }
  ImFont* font = carved ? GetFonts().title : GetFonts().text;
  const float size = Ui(carved ? 15.0f : 16.0f);
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  ImU32 color = picked    ? colors::kGoldLight
                : hovered ? colors::kPaper
                          : colors::kMuted;
  if (((ink >> IM_COL32_A_SHIFT) & 0xFF) != 0 && !picked) {
    color = ink;
  }
  DrawShadowedText(draw, font, size, {x, middle - extent.y / 2.0f}, color,
                   text);
  draw->PopClipRect();
  return clicked;
}

void DrawUpright(ImDrawList* draw, ImVec2 top, float height) {
  const float middle = top.y + height / 2.0f;
  const float thickness = std::max(1.0f, Ui(1.0f));
  const ImVec2 left{top.x - thickness / 2.0f, top.y};
  const ImVec2 right{top.x + thickness / 2.0f, top.y + height};
  draw->AddRectFilledMultiColor(
      left, {right.x, middle}, Faded(colors::kGoldDark, 0.0f),
      Faded(colors::kGoldDark, 0.0f), Faded(colors::kGoldDark, 0.6f),
      Faded(colors::kGoldDark, 0.6f));
  draw->AddRectFilledMultiColor(
      {left.x, middle}, right, Faded(colors::kGoldDark, 0.6f),
      Faded(colors::kGoldDark, 0.6f), Faded(colors::kGoldDark, 0.0f),
      Faded(colors::kGoldDark, 0.0f));
}

void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines, ImTextureID picture,
                    float picture_size) {
  ImGui::BeginTooltip();
  ImGui::PushFont(GetFonts().title, 15.0f);
  float width = ImGui::CalcTextSize(title.c_str()).x;
  ImGui::PopFont();
  for (const std::string& line : lines) {
    width = std::max(width, ImGui::CalcTextSize(line.c_str()).x);
  }
  if (picture != 0) {
    width = std::max(width, picture_size);
  }
  const float start = ImGui::GetCursorPosX();
  const auto centre = [&](float wide) {
    ImGui::SetCursorPosX(start + (width - wide) / 2.0f);
  };
  if (picture != 0) {
    centre(picture_size);
    ImGui::Image(picture, {picture_size, picture_size}, {0.0f, 1.0f},
                 {1.0f, 0.0f});
  }
  ImGui::PushFont(GetFonts().title, 15.0f);
  centre(ImGui::CalcTextSize(title.c_str()).x);
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors::kGoldLight), "%s",
                     title.c_str());
  ImGui::PopFont();
  for (const std::string& line : lines) {
    centre(ImGui::CalcTextSize(line.c_str()).x);
    ImGui::TextDisabled("%s", line.c_str());
  }
  ImGui::EndTooltip();
}

bool GameSlider(const char* label, int* value, int lowest, int highest,
                const char* format) {
  // Its name on the left and its value on the right, over the line.
  const std::string name = Shown(label);
  std::array<char, 32> shown{};
  std::snprintf(shown.data(), shown.size(), format, *value);
  const float width = ImGui::GetContentRegionAvail().x;
  const float start = ImGui::GetCursorPosX();
  ImGui::TextDisabled("%s", name.c_str());
  ImGui::SameLine(start + width - ImGui::CalcTextSize(shown.data()).x);
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors::kGoldLight), "%s",
                     shown.data());

  const float radius = Ui(7.0f);
  ImGui::InvisibleButton(label, {width, Ui(22.0f)});
  const bool hovered = ImGui::IsItemHovered();
  const bool held = ImGui::IsItemActive();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  const float left = min.x + radius;
  const float right = max.x - radius;
  bool changed = false;
  if (held && highest > lowest) {
    const float share = std::clamp(
        (ImGui::GetIO().MousePos.x - left) / (right - left), 0.0f, 1.0f);
    const int picked =
        lowest + static_cast<int>(
                     std::lround(share * static_cast<float>(highest - lowest)));
    if (picked != *value) {
      *value = picked;
      changed = true;
      ImGui::MarkItemEdited(ImGui::GetItemID());
    }
  }
  if (hovered || held) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  const float share = highest > lowest
                          ? std::clamp(static_cast<float>(*value - lowest) /
                                           static_cast<float>(highest - lowest),
                                       0.0f, 1.0f)
                          : 0.0f;
  const float at = left + (right - left) * share;
  const float middle = (min.y + max.y) / 2.0f;
  const float thick = std::max(1.0f, Ui(2.0f));
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled({left, middle - thick / 2.0f},
                      {right, middle + thick / 2.0f},
                      Faded(colors::kBrass, 0.55f));
  draw->AddRectFilledMultiColor({left, middle - thick / 2.0f},
                                {at, middle + thick / 2.0f},
                                Faded(colors::kGoldDark, 0.5f), colors::kGold,
                                colors::kGold, Faded(colors::kGoldDark, 0.5f));
  const float size = held ? radius * 1.1f : hovered ? radius : radius * 0.9f;
  DrawDiamond(draw, {at, middle}, size,
              held || hovered ? colors::kGold : colors::kGoldDark,
              colors::kNight);
  return changed;
}

void DrawIconButton(ImDrawList* draw, ImVec2 centre, float radius,
                    const char* icon, bool hovered, bool on) {
  const ButtonFace face = DrawButtonFace(
      draw, {centre.x - radius, centre.y - radius},
      {centre.x + radius, centre.y + radius}, on, hovered, false, true);
  // The icon, a little under half as wide as the button.
  ImFont* font = GetFonts().text;
  const float size = radius * 0.83f;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, icon);
  draw->AddText(font, size,
                {(face.min.x + face.max.x - extent.x) / 2.0f,
                 (face.min.y + face.max.y - extent.y) / 2.0f},
                on ? face.ink : colors::kGoldLight, icon);
}

void DrawSlotIcon(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                  ImU32 color, float alpha) {
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const float size = (max.y - min.y) * 0.48f;
  // A glow of the icon's colour behind it, fading out from the middle.
  const float glow = (max.y - min.y) * 0.42f;
  for (int ring = 4; ring >= 1; --ring) {
    draw->AddCircleFilled(middle, glow * static_cast<float>(ring) / 4.0f,
                          Faded(color, 0.05f * alpha));
  }
  ImFont* font = GetFonts().text;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, icon);
  DrawShadowedText(draw, font, size,
                   {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f},
                   Faded(color, alpha), icon);
}

void DrawDragged(const char* icon, ImU32 color, float size, ImVec2 grab) {
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 mouse = ImGui::GetMousePos();
  const ImVec2 min{mouse.x - grab.x, mouse.y - grab.y};
  const ImVec2 max{min.x + size, min.y + size};
  // Lifted off the screen: a deeper shadow, and a gold edge.
  draw->AddRectFilled({min.x + Ui(4.0f), min.y + Ui(6.0f)},
                      {max.x + Ui(4.0f), max.y + Ui(6.0f)},
                      Faded(IM_COL32_BLACK, 0.45f));
  DrawSlot(draw, min, max, colors::kGold);
  DrawSlotIcon(draw, min, max, icon, color);
}

namespace {

// A number from 0 to 1 that looks random, the same for each seed.
float Scatter(uint32_t seed) {
  seed ^= seed >> 16;
  seed *= 0x7feb352dU;
  seed ^= seed >> 15;
  seed *= 0x846ca68bU;
  seed ^= seed >> 16;
  return static_cast<float>(seed & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
}

}  // namespace

void DrawBackdrop(ImDrawList* draw, ImVec2 size, float time, float alpha) {
  draw->AddRectFilled({0.0f, 0.0f}, size, Faded(colors::kNight, alpha));
  // Embers, each rising at its own pace, drifting, and flickering.
  constexpr int kEmbers = 90;
  for (int i = 0; i < kEmbers; ++i) {
    const auto seed = static_cast<uint32_t>(i) * 4u;
    const float speed = 0.03f + 0.07f * Scatter(seed);
    const float rise = std::fmod(time * speed + Scatter(seed + 1), 1.0f);
    const float x = size.x * Scatter(seed + 2) +
                    std::sin(time * 0.7f + static_cast<float>(i)) * Ui(14.0f);
    const float y = size.y * (1.05f - 1.1f * rise);
    const float radius = Ui(1.0f + 2.2f * Scatter(seed + 3));
    // Brightest low down, gone by the top.
    const float flicker =
        0.6f + 0.4f * std::sin(time * 6.0f + static_cast<float>(i) * 1.7f);
    const float shown = (1.0f - rise) * flicker * alpha;
    const ImU32 color =
        Scatter(seed + 3) > 0.5f ? colors::kEmber : colors::kFlame;
    draw->AddCircleFilled({x, y}, radius * 3.0f, Faded(color, 0.12f * shown));
    draw->AddCircleFilled({x, y}, radius, Faded(color, shown));
  }
}

}  // namespace nanommo
