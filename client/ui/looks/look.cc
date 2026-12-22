#include "client/ui/looks/look.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/base/no_destructor.h"

#include "client/ui/looks/carve.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

UiLook current = UiLook::kWineAndGold;

struct Range {
  const ImDrawList* draw;
  int from;
  int to;
};

int kept_at = 0;
std::vector<Range>& KeptAsDrawn() {
  static absl::NoDestructor<std::vector<Range>> kept;
  return *kept;
}

constexpr ImU32 kFadedInk = IM_COL32(98, 80, 62, 255);
constexpr ImU32 kFaintInk = IM_COL32(126, 106, 84, 255);
constexpr ImU32 kRust = IM_COL32(142, 46, 24, 255);
constexpr ImU32 kMoss = IM_COL32(70, 98, 40, 255);
constexpr ImU32 kWoad = IM_COL32(40, 84, 130, 255);
constexpr ImU32 kTanned = IM_COL32(206, 188, 150, 255);
constexpr ImU32 kStraw = IM_COL32(214, 186, 136, 255);

using Inks = std::pair<ImU32, ImU32>;

// What the windows' files draw text in, beside the theme's colors.
constexpr ImU32 kTitle = IM_COL32(255, 209, 77, 255);
constexpr ImU32 kEnough = IM_COL32(125, 214, 112, 255);
constexpr ImU32 kShort = IM_COL32(143, 122, 112, 255);
constexpr ImU32 kGivingUp = IM_COL32(255, 179, 102, 255);
constexpr ImU32 kEnemy = IM_COL32(255, 79, 69, 255);
constexpr ImU32 kRare = IM_COL32(96, 165, 255, 255);
constexpr ImU32 kEpic = IM_COL32(196, 120, 255, 255);
constexpr ImU32 kSpeaker = IM_COL32(255, 161, 74, 255);
constexpr ImU32 kServer = IM_COL32(255, 212, 77, 255);
constexpr ImU32 kGuildLine = IM_COL32(115, 230, 115, 255);
constexpr ImU32 kWhisperLine = IM_COL32(255, 128, 204, 255);
constexpr ImU32 kEmoteLine = IM_COL32(158, 158, 158, 255);
constexpr ImU32 kTimeLine = IM_COL32(128, 128, 128, 255);
constexpr ImU32 kLandLine = IM_COL32(255, 242, 196, 255);
constexpr ImU32 kRefusedLine = IM_COL32(255, 115, 97, 255);

constexpr std::array kOnPaper = std::to_array<Inks>({
    {colors::kNight, kTanned},
    {colors::kCoal, kTanned},
    {colors::kWine, kStraw},
    {colors::kCrimson, kOchre},
    {colors::kRed, kRed},
    {colors::kEmber, kRed},
    {colors::kFlame, kRust},
    {colors::kGold, kRust},
    {colors::kGoldLight, kInk},
    {colors::kGoldDark, kRust},
    {colors::kPin, kWoad},
    {colors::kBrass, kFadedInk},
    {colors::kPaper, kInk},
    {colors::kMuted, kFadedInk},
    {colors::kFaint, kFaintInk},
    {colors::kHealth, kRed},
    {colors::kGood, kMoss},
    {kTitle, kRust},
    {kEnough, kMoss},
    {kShort, kFaintInk},
    {kGivingUp, kRed},
    {kEnemy, kRed},
    {kRare, kWoad},
    {kEpic, IM_COL32(104, 50, 120, 255)},
});

constexpr std::array kOnInk = std::to_array<Inks>({
    {colors::kNight, kInk},
    {colors::kCoal, kInk},
    {colors::kWine, kUncut},
    {colors::kCrimson, kRed},
    {colors::kRed, kRed},
    {colors::kEmber, kRed},
    {colors::kFlame, kOchre},
    {colors::kGold, kOchre},
    {colors::kGoldLight, kBone},
    {colors::kGoldDark, kOchre},
    {colors::kPin, IM_COL32(126, 168, 190, 255)},
    {colors::kBrass, kUncut},
    {colors::kPaper, kBone},
    {colors::kMuted, IM_COL32(184, 164, 136, 255)},
    {colors::kFaint, kWaiting},
    {colors::kHealth, kRed},
    {colors::kGood, kGreen},
    {kSpeaker, kOchre},
    {kServer, kOchre},
    {kGuildLine, kGreen},
    {kWhisperLine, IM_COL32(222, 124, 92, 255)},
    {kEmoteLine, IM_COL32(184, 164, 136, 255)},
    {kTimeLine, kWaiting},
    {kLandLine, kBone},
    {kRefusedLine, IM_COL32(226, 96, 66, 255)},
    {IM_COL32_WHITE, kBone},
});

// The game's colors, then the woodcut's inks, which it puts on paper.
constexpr auto kInModern = std::to_array<Inks>({
    {colors::kNight, kSoot},
    {colors::kCoal, kSoot},
    {colors::kWine, kPeat},
    {colors::kCrimson, kVermilion},
    {colors::kRed, kVermilion},
    {colors::kEmber, kVermilion},
    {colors::kFlame, kChalk},
    {colors::kGold, kChalk},
    {colors::kGoldLight, kChalk},
    {colors::kGoldDark, kAsh},
    {colors::kBrass, kDust},
    {colors::kPaper, kChalk},
    {colors::kMuted, kAsh},
    {colors::kFaint, kDust},
    {colors::kHealth, kVermilion},
    {colors::kGood, kOchre},
    {colors::kPin, kVermilion},
    {kTitle, kChalk},
    {kEnough, kOchre},
    {kShort, kDust},
    {kGivingUp, kVermilion},
    {kEnemy, kVermilion},
    {kSpeaker, kChalk},
    {kServer, IM_COL32(216, 209, 199, 255)},
    {kGuildLine, IM_COL32(204, 222, 184, 255)},
    {kWhisperLine, IM_COL32(255, 186, 158, 255)},
    {kEmoteLine, IM_COL32(216, 209, 199, 255)},
    {kTimeLine, kDust},
    {kLandLine, kChalk},
    {kRefusedLine, kVermilion},
    {kRed, kVermilion},
    {kUncut, kDust},
    {kWaiting, IM_COL32(216, 209, 199, 255)},
    {kGreen, kOchre},
});
constexpr auto kModernPaper = std::to_array<Inks>({
    {kInk, kChalk},
    {kBone, kSoot},
    {kSheet, kSoot},
    {kUnder, kPeat},
});
constexpr auto kModernInk = std::to_array<Inks>({
    {kInk, kSoot},
    {kBone, kChalk},
    {kSheet, kChalk},
});

std::span<const Inks> InksOn(Ground ground) {
  return ground == Ground::kPaper ? std::span<const Inks>(kOnPaper)
                                  : std::span<const Inks>(kOnInk);
}

ImVec4 Of(ImU32 color, float alpha = 1.0f) {
  ImVec4 out = ImGui::ColorConvertU32ToFloat4(color);
  out.w = alpha;
  return out;
}

struct Palette {
  ImU32 text;
  ImU32 quiet;
  ImU32 ground;
  ImU32 field;
  ImU32 over;
  ImU32 held;
  ImU32 line;
  ImU32 picked;
};

constexpr Palette kPaperPalette = {.text = kInk,
                                   .quiet = kFadedInk,
                                   .ground = kSheet,
                                   .field = kTanned,
                                   .over = kStraw,
                                   .held = kOchre,
                                   .line = kInk,
                                   .picked = kOchre};
constexpr Palette kInkPalette = {.text = kBone,
                                 .quiet = IM_COL32(184, 164, 136, 255),
                                 .ground = kInk,
                                 .field = IM_COL32(46, 37, 31, 255),
                                 .over = kUncut,
                                 .held = kRed,
                                 .line = kUncut,
                                 .picked = kRed};

constexpr Palette kModernPalette = {.text = kChalk,
                                    .quiet = kAsh,
                                    .ground = kSoot,
                                    .field = kPeat,
                                    .over = IM_COL32(56, 51, 47, 255),
                                    .held = kDust,
                                    .line = kDust,
                                    .picked = kDust};

}  // namespace

UiLook Current() { return current; }

void Use(UiLook look) { current = look; }

ImU32 InkFor(ImU32 color, Ground ground) {
  const ImU32 solid = color | IM_COL32_A_MASK;
  const auto found = [&](std::span<const Inks> inks) -> std::optional<ImU32> {
    for (const auto& [from, to] : inks) {
      if (from == solid) {
        return (to & ~IM_COL32_A_MASK) | (color & IM_COL32_A_MASK);
      }
    }
    return std::nullopt;
  };
  if (Modern() && ground != Ground::kPaper) {
    const std::optional<ImU32> own =
        found(ground == Ground::kSlab ? std::span<const Inks>(kModernPaper)
                                      : std::span<const Inks>(kModernInk));
    return own ? *own : found(kInModern).value_or(color);
  }
  return found(InksOn(ground)).value_or(color);
}

AsDrawn::AsDrawn(const ImDrawList* draw)
    : draw_(draw), first_(draw->VtxBuffer.Size) {}

AsDrawn::~AsDrawn() {
  if (kept_at != ImGui::GetFrameCount()) {
    kept_at = ImGui::GetFrameCount();
    KeptAsDrawn().clear();
  }
  KeptAsDrawn().push_back({draw_, first_, draw_->VtxBuffer.Size});
}

void Reink(ImGuiWindow* window, Ground ground) {
  ImU32 last = 0;
  ImU32 ink = 0;
  ImVector<ImDrawVert>& vertices = window->DrawList->VtxBuffer;
  std::vector<std::pair<int, int>> kept;
  for (const Range& range : KeptAsDrawn()) {
    if (range.draw == window->DrawList) {
      kept.emplace_back(range.from, range.to);
    }
  }
  std::size_t next = 0;
  for (int i = 0; i < vertices.Size; ++i) {
    if (next < kept.size() && i >= kept[next].first) {
      i = kept[next++].second - 1;
      continue;
    }
    ImDrawVert& vertex = vertices[i];
    if (vertex.col != last) {
      last = vertex.col;
      ink = InkFor(last, ground);
    }
    vertex.col = ink;
  }
  for (ImGuiWindow* child : window->DC.ChildWindows) {
    if (child->Active && (child->Flags & ImGuiWindowFlags_Popup) == 0) {
      Reink(child, ground);
    }
  }
}

void Dress(ImGuiStyle& style, Ground ground) {
  const Palette& of = ground == Ground::kPaper ? kPaperPalette
                      : Modern()               ? kModernPalette
                                               : kInkPalette;
  ImVec4* c = style.Colors;
  c[ImGuiCol_Text] = Of(of.text);
  c[ImGuiCol_TextDisabled] = Of(of.quiet);
  c[ImGuiCol_WindowBg] = Of(of.ground);
  c[ImGuiCol_ChildBg] = Of(of.ground, 0.0f);
  c[ImGuiCol_PopupBg] = Of(of.ground);
  c[ImGuiCol_Border] = Of(of.line);
  c[ImGuiCol_BorderShadow] = Of(of.ground, 0.0f);
  c[ImGuiCol_FrameBg] = Of(of.field);
  c[ImGuiCol_FrameBgHovered] = Of(of.over);
  c[ImGuiCol_FrameBgActive] = Of(of.over);
  c[ImGuiCol_ScrollbarBg] = Of(of.ground, 0.0f);
  c[ImGuiCol_ScrollbarGrab] = Of(of.quiet, 0.8f);
  c[ImGuiCol_ScrollbarGrabHovered] = Of(of.text);
  c[ImGuiCol_ScrollbarGrabActive] = Of(kRed);
  c[ImGuiCol_CheckMark] = Of(of.text);
  c[ImGuiCol_CheckboxSelectedBg] = Of(of.picked);
  c[ImGuiCol_SliderGrab] = Of(of.text);
  c[ImGuiCol_SliderGrabActive] = Of(kRed);
  c[ImGuiCol_Button] = Of(of.field);
  c[ImGuiCol_ButtonHovered] = Of(of.over);
  c[ImGuiCol_ButtonActive] = Of(of.held);
  c[ImGuiCol_Header] = Of(of.picked, 0.65f);
  c[ImGuiCol_HeaderHovered] = Of(of.picked, 0.45f);
  c[ImGuiCol_HeaderActive] = Of(of.picked);
  c[ImGuiCol_Separator] = Of(of.line);
  c[ImGuiCol_SeparatorHovered] = Of(of.text);
  c[ImGuiCol_SeparatorActive] = Of(kRed);
  c[ImGuiCol_InputTextCursor] = Of(kRed);
  c[ImGuiCol_Tab] = Of(of.ground, 0.0f);
  c[ImGuiCol_TabHovered] = Of(of.over);
  c[ImGuiCol_TabSelected] = Of(of.picked);
  c[ImGuiCol_TabSelectedOverline] = Of(of.picked, 0.0f);
  c[ImGuiCol_TabDimmed] = Of(of.ground, 0.0f);
  c[ImGuiCol_TabDimmedSelected] = Of(of.picked);
  c[ImGuiCol_TabDimmedSelectedOverline] = Of(of.picked, 0.0f);
  c[ImGuiCol_TableHeaderBg] = Of(of.field);
  c[ImGuiCol_TableBorderStrong] = Of(of.line);
  c[ImGuiCol_TableBorderLight] = Of(of.line, 0.4f);
  c[ImGuiCol_TableRowBgAlt] = Of(of.text, 0.06f);
  c[ImGuiCol_TextLink] = Of(ground == Ground::kPaper ? kRust : kOchre);
  c[ImGuiCol_TextSelectedBg] = Of(of.picked, 0.6f);
  c[ImGuiCol_TreeLines] = Of(of.line, 0.6f);
  c[ImGuiCol_DragDropTarget] = Of(kRed);
  c[ImGuiCol_DragDropTargetBg] = Of(kOchre, 0.2f);
  c[ImGuiCol_NavCursor] = Of(kRed);
  c[ImGuiCol_NavWindowingHighlight] = Of(kRed, 0.7f);
}

}  // namespace nanommo::looks
