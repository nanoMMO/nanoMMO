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
#include "client/ui/gilded.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/parts.h"

namespace nanommo {

namespace {

Fonts fonts;
float scale = 1.0f;

// With merge, adds the missing glyphs to the previous font.
ImFont* AddFont(const std::string& folder, const char* file, bool merge) {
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

}  // namespace

ImU32 Faded(ImU32 color, float share) {
  const float alpha = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF) *
                      std::clamp(share, 0.0f, 1.0f);
  return (color & ~IM_COL32_A_MASK) |
         (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

ImU32 Mixed(ImU32 from, ImU32 to, float share) {
  const auto channel = [&](int shift) {
    const float a = static_cast<float>((from >> shift) & 0xFFu);
    const float b = static_cast<float>((to >> shift) & 0xFFu);
    return static_cast<ImU32>(std::lround(a + (b - a) * share)) << shift;
  };
  return channel(IM_COL32_R_SHIFT) | channel(IM_COL32_G_SHIFT) |
         channel(IM_COL32_B_SHIFT) | (from & IM_COL32_A_MASK);
}

const Fonts& GetFonts() {
  if (fonts.text != nullptr) {
    return fonts;
  }
  static Fonts fallback;
  fallback.text = fallback.bold = fallback.title = fallback.proclamation =
      fallback.number = ImGui::GetFont();
  return fallback;
}

ImFont* LoadFont(const std::string& folder, const char* file,
                 const char* others) {
  ImFont* font = AddFont(folder, file, false);
  if (font == nullptr) {
    ImFontConfig config;
    config.SizePixels = kTextSize;
    return ImGui::GetIO().Fonts->AddFontDefaultVector(&config);
  }
  if (others != nullptr) {
    AddFont(folder, others, true);
  }
  return font;
}

void LoadFonts(const std::string& folder) {
  constexpr const char* kLetters = "AlegreyaSans-Medium.ttf";
  constexpr const char* kBoldLetters = "AlegreyaSans-Bold.ttf";
  gilded::LoadFonts(folder);
  fonts.title = LoadFont(folder, "GrenzeGotisch-SemiBold.ttf", kBoldLetters);
  fonts.proclamation = fonts.title;
  fonts.bold = LoadFont(folder, "Commissioner-SemiBold.ttf", kBoldLetters);
  fonts.number = LoadFont(folder, "Commissioner-FlairBold.ttf", kBoldLetters);
  // Must be last, since rlImGui merges Font Awesome into the last font added.
  fonts.text = LoadFont(folder, "Commissioner-Regular.ttf", kLetters);
  ImGui::GetIO().FontDefault = fonts.text;
}

void ShareIcons() {
  if (fonts.text == nullptr || fonts.text->Sources.empty() ||
      !fonts.text->Sources.back()->MergeMode) {
    return;
  }
  const ImFontConfig& icons = *fonts.text->Sources.back();
  ImFontConfig config;
  config.FontData = icons.FontData;
  config.FontDataSize = icons.FontDataSize;
  config.FontDataOwnedByAtlas = false;
  config.SizePixels = icons.SizePixels;
  config.PixelSnapH = true;
  config.OversampleH = icons.OversampleH;
  config.OversampleV = icons.OversampleV;
  config.RasterizerMultiply = icons.RasterizerMultiply;
  config.GlyphRanges = icons.GlyphRanges;
  config.MergeMode = true;
  for (ImFont* font : {fonts.bold, gilded::GetFonts().text}) {
    config.DstFont = font;
    ImGui::GetIO().Fonts->AddFont(&config);
  }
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
  style.WindowPadding = {24.0f, 20.0f};
  style.FramePadding = {10.0f, 6.0f};
  style.ItemSpacing = {9.0f, 9.0f};
  style.ItemInnerSpacing = {6.0f, 5.0f};
  style.CellPadding = {6.0f, 4.0f};
  style.IndentSpacing = 18.0f;
  style.ScrollbarSize = 5.0f;
  style.GrabMinSize = 12.0f;
  style.WindowRounding = 0.0f;
  style.ChildRounding = 0.0f;
  style.FrameRounding = 0.0f;
  style.PopupRounding = 0.0f;
  style.ScrollbarRounding = 0.0f;
  style.GrabRounding = 0.0f;
  style.TabRounding = 0.0f;
  style.WindowBorderSize = 0.0f;
  style.ChildBorderSize = 0.0f;
  style.FrameBorderSize = 1.0f;
  style.PopupBorderSize = 1.0f;
  style.WindowTitleAlign = {0.5f, 0.5f};
  style.SeparatorTextAlign = {0.0f, 0.5f};
  style.SeparatorTextPadding = {0.0f, 6.0f};
  style.ScaleAllSizes(at);
  // ScaleAllSizes() rounds down and would drop 1-point borders and the cursor.
  style.FrameBorderSize = std::max(style.FrameBorderSize, 1.0f);
  style.InputTextCursorSize = std::max(style.InputTextCursorSize, 1.0f);
  style.PopupBorderSize = std::max(style.PopupBorderSize, 1.0f);
  style.SeparatorTextBorderSize = 0.0f;
  // ImGui scales the tooltip offset by MouseCursorScale.
  style.MouseCursorScale = std::max(at, 1.5f);
  style.FontSizeBase = kTextSize;
  style.FontScaleMain = at;
  looks::Dress(style, looks::Ground::kInk);
  ImGui::GetStyle() = style;
  scale = at;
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
  looks::DrawGround(draw, {.min = min, .max = max, .alpha = alpha},
                    looks::Ground::kInk);
}

void DrawShadowedText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, const char* text) {
  color = looks::InkFor(color, looks::GroundNow());
  draw->AddText(font, std::round(size), {std::floor(at.x), std::floor(at.y)},
                color, text);
}

void DrawGradientText(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                      ImU32 color, ImU32, const char* text) {
  looks::DrawCutTitle(draw, font, size, at, color, text);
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

float TitleHeight() { return Ui(34.0f); }

// Drags the window by its title. Call before drawing,
// since it moves the window.
void DragByTitle(bool closes) {
  const ImVec2 at = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  const float inset = ImGui::GetStyle().WindowPadding.x;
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

// Margin to the edge of the screen, in points. Sheets draw their
// title outside the window.
float ScreenEdge() { return Ui(20.0f); }

// Limits the window to the size of the screen.
void KeepSmall() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float edge = ScreenEdge();
  const ImVec2 most{std::max(screen.x - 2.0f * edge, 1.0f),
                    std::max(screen.y - 2.0f * edge, 1.0f)};
  ImGuiNextWindowData& next = ImGui::GetCurrentContext()->NextWindowData;
  if ((next.HasFlags & ImGuiNextWindowDataFlags_HasSizeConstraint) == 0) {
    ImGui::SetNextWindowSizeConstraints({0.0f, 0.0f}, most);
    return;
  }
  ImRect& sizes = next.SizeConstraintRect;
  sizes.Min = {std::min(sizes.Min.x, most.x), std::min(sizes.Min.y, most.y)};
  sizes.Max = {std::min(sizes.Max.x, most.x), std::min(sizes.Max.y, most.y)};
}

// Moves a window back on screen when it opens or the screen or scale changes.
// The player can still drag it partly off.
void KeepInside() {
  ImGuiWindow* window = ImGui::GetCurrentWindow();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float now = screen.x * 7.0f + screen.y * 3.0f + scale * 1000.0f;
  float* seen = window->StateStorage.GetFloatRef(ImGui::GetID("##seen"));
  int* left = window->StateStorage.GetIntRef(ImGui::GetID("##settling"));
  if (window->Appearing || *seen != now) {
    *seen = now;
    // Auto-resize takes a few frames to settle.
    *left = 4;
  }
  if (*left == 0) {
    return;
  }
  --*left;
  const float edge = ScreenEdge();
  const auto kept = [edge](float at, float size, float screen) {
    return std::max(std::min(at, screen - size - edge), edge);
  };
  const ImVec2 at{kept(window->Pos.x, window->Size.x, screen.x),
                  kept(window->Pos.y, window->Size.y, screen.y)};
  if (at.x != window->Pos.x || at.y != window->Pos.y) {
    ImGui::SetWindowPos(at);
  }
}

}  // namespace

float CloseSize() { return Ui(20.0f); }

namespace {

looks::Ground next_ground = looks::Ground::kSlab;

}  // namespace

bool BeginSheet(const char* name, bool* open, ImGuiWindowFlags flags) {
  next_ground = looks::Ground::kPaper;
  return BeginPanel(name, open, flags);
}

bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags,
                float alpha) {
  const bool movable = (flags & ImGuiWindowFlags_NoMove) == 0;
  KeepSmall();
  const bool shown = ImGui::Begin(
      name, nullptr,
      flags | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground |
          ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
          ImGuiWindowFlags_NoMove);
  // The English name is the ImGui id, independent of the language.
  const std::string title = Tr(Shown(name).c_str());
  if (movable && (flags & ImGuiWindowFlags_NoFocusOnAppearing) == 0) {
    KeepInside();
  }
  if (movable && !title.empty()) {
    DragByTitle(open != nullptr);
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 min = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  const ImVec2 max{min.x + size.x, min.y + size.y};
  const bool resizes = (flags & (ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_AlwaysAutoResize)) == 0;
  draw->PushClipRectFullScreen();
  // Windows without focus are part of the HUD, drawn with ink on the world.
  looks::EnterGround((flags & ImGuiWindowFlags_NoFocusOnAppearing) != 0
                         ? looks::Ground::kInk
                         : next_ground);
  next_ground = looks::Ground::kSlab;
  looks::DrawGround(draw,
                    {.min = min,
                     .max = max,
                     .title = title,
                     .alpha = alpha,
                     .resizes = resizes},
                    looks::GroundNow());

  draw->PopClipRect();

  if (open != nullptr) {
    // Outside the padding it would enlarge the window each frame.
    const float button = CloseSize();
    const float inset = ImGui::GetStyle().WindowPadding.x;
    const float down =
        looks::GroundNow() == looks::Ground::kSlab ? 18.0f : 8.0f;
    const ImVec2 corner{max.x - button - inset, min.y + Ui(down)};
    const ImVec2 saved = ImGui::GetCursorPos();
    ImGui::SetCursorScreenPos(corner);
    if (ImGui::InvisibleButton("##close", {button, button})) {
      *open = false;
    }
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 middle{corner.x + button / 2.0f, corner.y + button / 2.0f};
    const float arm = button * 0.22f;
    looks::DrawCross(draw, middle, arm, hovered,
                     looks::GroundNow() != looks::Ground::kInk || alpha > 0.5f);
    ImGui::SetCursorPos(saved);
  }
  if (!title.empty()) {
    const bool airy = looks::GroundNow() == looks::Ground::kSlab;
    ImGui::SetCursorPosY(std::max(
        ImGui::GetCursorPosY(), airy ? Ui(64.0f) : TitleHeight() + Ui(10.0f)));
  }
  return shown;
}

void EndPanel(bool fades) {
  looks::Reink(ImGui::GetCurrentWindow(), looks::GroundNow());
  if (fades) {
    FadeWhenLeftAlone();
  }
  ImGui::End();
  looks::LeaveGround();
}

namespace {

float kept = 1.0f;
std::unordered_map<ImGuiID, double>& Touched() {
  static absl::NoDestructor<std::unordered_map<ImGuiID, double>> touched;
  return *touched;
}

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
  const auto found = Touched().try_emplace(window->ID, now).first;
  const bool in_use =
      ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
      (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
       (ImGui::IsAnyItemActive() || ImGui::GetIO().WantTextInput));
  if (in_use || window->Appearing) {
    found->second = now;
  }
  // The ink style is unreadable at half opacity.
  if (kept >= 1.0f || looks::GroundNow() == looks::Ground::kInk) {
    return;
  }
  // Below this, the background makes the text hard to read.
  constexpr float kLeast = 0.95f;
  const float share = Showing(now - found->second, std::max(kept, kLeast));
  if (share < 1.0f) {
    Thin(window, share);
  }
}

void FadeWindow(float share) {
  if (share < 1.0f) {
    Thin(ImGui::GetCurrentWindow(), std::max(share, 0.0f));
  }
}

bool GameButton(const char* label, float width, bool primary, bool enabled,
                ImGuiButtonFlags flags) {
  const std::string text = Tr(Shown(label).c_str());
  ImFont* font = GetFonts().bold;
  float text_size = Ui(primary ? 21.0f : 19.0f);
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
  const ButtonFace face = looks::DrawCutButton(draw, ImGui::GetItemRectMin(),
                                               ImGui::GetItemRectMax(), primary,
                                               hovered, held, enabled);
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
  looks::DrawCutBar(draw, min, max, share, color, text);
}

void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit) {
  looks::DrawCutWell(draw, min, max, lit);
}

namespace {

// RAII tooltip with a paper background.
class PaperTooltip {
 public:
  PaperTooltip() {
    looks::EnterGround(looks::Ground::kPaper);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32_BLACK_TRANS);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
    ImGui::BeginTooltip();
    // Uses the size of the last frame. ImGui hides a tooltip in its first one.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PushClipRectFullScreen();
    looks::Paper(draw, min, {min.x + size.x, min.y + size.y}, 581);
    draw->PopClipRect();
  }
  PaperTooltip(const PaperTooltip&) = delete;
  PaperTooltip& operator=(const PaperTooltip&) = delete;
  ~PaperTooltip() {
    ImGui::EndTooltip();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    looks::LeaveGround();
  }
};

}  // namespace

void Tooltip(const std::string& text) {
  const PaperTooltip paper;
  ImGui::TextUnformatted(text.c_str());
}

void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines, ImTextureID picture,
                    float picture_size) {
  const PaperTooltip paper;
  ImFont* title_font = GetFonts().title;
  const float title_size = 27.0f;
  ImGui::PushFont(title_font, title_size);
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
  ImGui::PushFont(title_font, title_size);
  centre(ImGui::CalcTextSize(title.c_str()).x);
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(looks::kInk), "%s",
                     title.c_str());
  ImGui::PopFont();
  for (const std::string& line : lines) {
    centre(ImGui::CalcTextSize(line.c_str()).x);
    ImGui::TextDisabled("%s", line.c_str());
  }
}

}  // namespace nanommo
