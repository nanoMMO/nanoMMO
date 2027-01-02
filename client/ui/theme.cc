#include "client/ui/theme.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>

#include "client/i18n/translations.h"
#include "client/platform/files.h"
#include "client/ui/control.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/parts.h"
#include "client/ui/looks/slab.h"
#include "client/ui/page_letters.h"
#include "client/ui/told.h"
#include "client/ui/ui_state.h"

namespace nanommo {

namespace {

// With merge, adds the missing glyphs to the previous font.
ImFont* AddFont(const std::string& folder, const char* file, bool merge,
                float scale = 1.0f) {
  const std::string path = folder + "/" + file;
  if (!Readable(path)) {
    return nullptr;
  }
  ImFontConfig config;
  // Whole points would squeeze some of the spaces between words shut.
  config.PixelSnapH = false;
  config.MergeMode = merge;
  return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(),
                                                  kTextSize * scale, &config);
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
  UiState& state = State();
  if (state.fonts.text != nullptr) {
    return state.fonts;
  }
  Fonts& fallback = state.fallback;
  fallback.text = fallback.bold = fallback.title = fallback.number =
      fallback.speech = ImGui::GetFont();
  return fallback;
}

ImFont* LoadFont(const std::string& folder, const char* file,
                 const char* others, const char* thai, float thai_scale) {
  ImFont* font = AddFont(folder, file, false);
  if (font == nullptr) {
    ImFontConfig config;
    config.SizePixels = kTextSize;
    return ImGui::GetIO().Fonts->AddFontDefaultVector(&config);
  }
  if (others != nullptr) {
    AddFont(folder, others, true);
  }
  if (thai != nullptr) {
    AddFont(folder, thai, true, thai_scale);
  }
  return font;
}

void LoadFonts(const std::string& folder) {
  Fonts& fonts = State().fonts;
  constexpr const char* kLetters = "AlegreyaSans-Medium.ttf";
  constexpr const char* kBoldLetters = "AlegreyaSans-Bold.ttf";
  constexpr const char* kThai = "NotoSansThai-Regular.ttf";
  constexpr const char* kBoldThai = "NotoSansThai-SemiBold.ttf";
  // ImGui fits a font's ascent and descent into the text size. These are the
  // heights of the Thai font over those of Commissioner and Alegreya.
  constexpr float kThaiScale = 1.24f;
  constexpr float kThaiSpeechScale = 1.11f;
  constexpr int kRegular = 400;
  constexpr int kBold = 600;
  fonts.title =
      LoadFont(folder, "GrenzeGotisch-SemiBold.ttf", kBoldLetters, kBoldThai);
  AddPageLetters(kTextSize, kBold);
  fonts.bold = LoadFont(folder, "Commissioner-SemiBold.ttf", kBoldLetters,
                        kBoldThai, kThaiScale);
  AddPageLetters(kTextSize, kBold);
  fonts.number = LoadFont(folder, "Commissioner-FlairBold.ttf", kBoldLetters,
                          kBoldThai, kThaiScale);
  AddPageLetters(kTextSize, kBold);
  fonts.speech = LoadFont(folder, "Alegreya-Medium.ttf", kLetters, kThai,
                          kThaiSpeechScale);
  AddPageLetters(kTextSize, kRegular);
  // Must be last, since rlImGui merges Font Awesome into the last font added.
  fonts.text =
      LoadFont(folder, "Commissioner-Regular.ttf", kLetters, kThai, kThaiScale);
  AddPageLetters(kTextSize, kRegular);
  ImGui::GetIO().FontDefault = fonts.text;
}

void ShareDensity() {
  const float density = ImGui::GetFont()->CurrentRasterizerDensity;
  for (ImFont* font : ImGui::GetIO().Fonts->Fonts) {
    font->CurrentRasterizerDensity = density;
  }
}

void ShareIcons() {
  const Fonts& fonts = State().fonts;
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
  config.DstFont = fonts.bold;
  ImGui::GetIO().Fonts->AddFont(&config);
}

std::string FontFolder() { return AppFolder() + "fonts"; }

float InterfaceScale(float height, float player, float pixels_per_point) {
  constexpr float kReference = 1080.0f;
  constexpr float kSmallest = 0.75f;
  // Points that the windows need of the height, and the player's setting that
  // applies on a screen with fewer.
  constexpr float kNeeded = 540.0f;
  constexpr float kAlways = 1.5f;
  const float points = height / pixels_per_point;
  const float screen = std::max(points / kReference, kSmallest);
  const float most = std::max(kAlways * screen, points / kNeeded);
  return std::clamp(screen * std::max(player, 0.5f), 0.5f,
                    std::min(most, 4.0f)) *
         pixels_per_point;
}

float UiScale() { return State().scale; }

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
  looks::Dress(style);
  ImGui::GetStyle() = style;
  State().scale = at;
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

std::string Shown(const char* label) {
  const std::string all = label;
  return all.substr(0, all.find("##"));
}

namespace {

float TitleHeight() { return Ui(34.0f); }

// Call before drawing, since it moves the window.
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

// Points. Sheets draw their title outside the window.
float ScreenEdge() { return Ui(20.0f); }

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

// On opening and after a resize. Dragging a window partly off is allowed.
void KeepInside() {
  ImGuiWindow* window = ImGui::GetCurrentWindow();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float now = screen.x * 7.0f + screen.y * 3.0f + UiScale() * 1000.0f;
  const ImGuiID seen = ImGui::GetID("##seen");
  const ImGuiID settling = ImGui::GetID("##settling");
  int left = window->StateStorage.GetInt(settling);
  if (window->Appearing || window->StateStorage.GetFloat(seen) != now) {
    window->StateStorage.SetFloat(seen, now);
    // Auto-resize takes a few frames to settle.
    left = 4;
  }
  if (left == 0) {
    return;
  }
  window->StateStorage.SetInt(settling, left - 1);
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

bool BeginPanel(const char* name, bool* open, ImGuiWindowFlags flags,
                float alpha) {
  const bool movable = (flags & ImGuiWindowFlags_NoMove) == 0;
  alpha = looks::MoreContrast() ? 1.0f : alpha;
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
  // Without a title, a window that closes is dragged by its upper edge.
  const bool untitled = movable && open != nullptr && title.empty();
  if (movable && (untitled || !title.empty())) {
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
                         : looks::Ground::kSlab);
  looks::DrawGround(draw,
                    {.min = min,
                     .max = max,
                     .title = title,
                     .alpha = alpha,
                     .resizes = resizes},
                    looks::GroundNow());

  draw->PopClipRect();
  if ((flags & ImGuiWindowFlags_NoFocusOnAppearing) == 0) {
    TellWindow(title);
  }

  if (open != nullptr) {
    // Outside the padding it would enlarge the window each frame.
    const float button = CloseSize();
    const float inset = ImGui::GetStyle().WindowPadding.x;
    const float down =
        looks::GroundNow() == looks::Ground::kSlab ? 18.0f : 8.0f;
    const ImVec2 corner{max.x - button - inset, min.y + Ui(down)};
    const ImVec2 saved = ImGui::GetCursorPos();
    ImGui::SetCursorScreenPos(corner);
    // Tab goes to the content first, and Escape closes a window as well.
    ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, true);
    if (Control("##close", {button, button})) {
      *open = false;
    }
    TellAbout(Tr("Close"));
    ImGui::PopItemFlag();
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 middle{corner.x + button / 2.0f, corner.y + button / 2.0f};
    const float arm = button * 0.22f;
    looks::DrawCross(draw, middle, arm, hovered,
                     looks::GroundNow() != looks::Ground::kInk || alpha > 0.5f);
    ImGui::SetCursorPos(saved);
  }
  float top = min.y;
  if (!title.empty()) {
    const bool airy = looks::GroundNow() == looks::Ground::kSlab;
    const float below = airy ? Ui(64.0f) : TitleHeight() + Ui(10.0f);
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), below));
    // The title stays in place while the content scrolls.
    if (ImGui::GetScrollY() > 0.0f) {
      top += below;
    }
  } else if (untitled) {
    ImGui::SetCursorPosY(TitleHeight());
  }
  ImGui::PushClipRect({min.x, top}, max, true);
  return shown;
}

void EndPanel(bool fades) {
  ImGui::PopClipRect();
  looks::Reink(ImGui::GetCurrentWindow(), looks::GroundNow());
  if (fades) {
    FadeWhenLeftAlone();
  }
  CrossColumns();
  ImGui::End();
  looks::LeaveGround();
}

namespace {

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

void SetFaded(float share) { State().faded = std::clamp(share, 0.0f, 1.0f); }

float Showing(double seconds, float faded) {
  const auto fading = static_cast<float>(
      std::clamp((seconds - kLeftAlone) / kFading, 0.0, 1.0));
  const float eased = fading * fading * (3.0f - 2.0f * fading);
  return 1.0f - (1.0f - faded) * eased;
}

void FadeWhenLeftAlone() {
  ImGuiWindow* window = ImGui::GetCurrentWindow();
  const double now = ImGui::GetTime();
  const auto found = State().touched.try_emplace(window->ID, now).first;
  const bool in_use =
      ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
      (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
       (ImGui::IsAnyItemActive() || ImGui::GetIO().WantTextInput));
  if (in_use || window->Appearing) {
    found->second = now;
  }
  // The ink style is unreadable at half opacity.
  const float faded = State().faded;
  if (faded >= 1.0f || looks::MoreContrast() ||
      looks::GroundNow() == looks::Ground::kInk) {
    return;
  }
  constexpr float kLeast = 0.95f;
  const float share = Showing(now - found->second, std::max(faded, kLeast));
  if (share < 1.0f) {
    Thin(window, share);
  }
}

void FadeWindow(float share) {
  if (share < 1.0f) {
    Thin(ImGui::GetCurrentWindow(), std::max(share, 0.0f));
  }
}

bool GameButton(const char* label, float width, bool primary, bool enabled) {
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
  const bool clicked = Control(label, size) && enabled;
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
  TellAbout(text);
  draw->AddText(font, text_size,
                {(face.min.x + face.max.x - extent.x) / 2.0f,
                 (face.min.y + face.max.y - extent.y) / 2.0f},
                face.ink, text.c_str());
  return clicked;
}

void SpokenText(const std::string& words) {
  TellTalk(words);
  ImGui::PushFont(GetFonts().speech, 22.0f);
  ImGui::TextWrapped("%s", words.c_str());
  ImGui::PopFont();
}

void NameText(const std::string& name) {
  ImGui::PushFont(GetFonts().title, 26.0f);
  ImGui::TextUnformatted(name.c_str());
  ImGui::PopFont();
}

void DrawBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, ImU32 color,
             ImU32 /*dark*/, const char* text) {
  looks::DrawCutBar(draw, min, max, share, color, text);
}

void DrawWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit) {
  looks::DrawCutWell(draw, min, max, lit);
}

namespace {

class SlabTooltip {
 public:
  SlabTooltip() {
    looks::EnterGround(looks::Ground::kSlab);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32_BLACK_TRANS);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
    ImGui::BeginTooltip();
    // Uses the size of the last frame. ImGui hides a tooltip in its first one.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PushClipRectFullScreen();
    looks::Slab(draw, min, {min.x + size.x, min.y + size.y}, 581, 1.0f, 0.4f);
    draw->PopClipRect();
  }
  SlabTooltip(const SlabTooltip&) = delete;
  SlabTooltip& operator=(const SlabTooltip&) = delete;
  ~SlabTooltip() {
    ImGui::EndTooltip();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    looks::LeaveGround();
  }
};

}  // namespace

void Tooltip(const std::string& text) {
  const SlabTooltip slab;
  TellWords({}, text);
  ImGui::TextUnformatted(text.c_str());
}

void CentredTooltip(const std::string& title,
                    const std::vector<std::string>& lines, ImTextureID picture,
                    float picture_size, const std::vector<TintedLine>& below) {
  const SlabTooltip slab;
  TellWords({}, title);
  for (const std::string& line : lines) {
    TellWords({}, line);
  }
  for (const TintedLine& line : below) {
    TellWords({}, line.words);
  }
  ImFont* title_font = GetFonts().title;
  const float title_size = 27.0f;
  ImGui::PushFont(title_font, title_size);
  float width = ImGui::CalcTextSize(title.c_str()).x;
  ImGui::PopFont();
  for (const std::string& line : lines) {
    width = std::max(width, ImGui::CalcTextSize(line.c_str()).x);
  }
  for (const TintedLine& line : below) {
    width = std::max(width, ImGui::CalcTextSize(line.words.c_str()).x);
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
  ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(looks::kChalk), "%s",
                     title.c_str());
  ImGui::PopFont();
  for (const std::string& line : lines) {
    centre(ImGui::CalcTextSize(line.c_str()).x);
    ImGui::TextDisabled("%s", line.c_str());
  }
  for (const TintedLine& line : below) {
    centre(ImGui::CalcTextSize(line.words.c_str()).x);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(line.color), "%s",
                       line.words.c_str());
  }
}

}  // namespace nanommo
