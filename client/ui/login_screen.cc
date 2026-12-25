#include "client/ui/login_screen.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/messages.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/text_field.h"
#include "client/render/login_scene.h"
#include "client/render/scene.h"
#include "client/ui/logo.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "common/protocol/limits.h"
#include "common/protocol/version.h"

namespace nanommo {

namespace {

using looks::kAsh;
using looks::kChalk;
using looks::kDust;
using looks::kOchre;
using looks::kPeat;
using looks::kSoot;

constexpr ImGuiWindowFlags kBare =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings;

constexpr const char* kColumn = "##login";

// Between ash and chalk, for a contrast of 4.5 in the lightest places.
constexpr ImU32 kLink = IM_COL32(214, 199, 171, 255);
// The vermilion of the interface, lighter for small letters.
constexpr ImU32 kWrong = IM_COL32(248, 156, 128, 255);

// Radians.
constexpr float kTurnPerPixel = 0.012f;

// Seconds between refreshes of the world list.
constexpr double kRelist = 5.0;
constexpr double kLookAgain = 2.0;

// Seconds for a step to fade in.
constexpr float kFadeIn = 0.25f;

// Points at scale 1.
constexpr float kWide = 420.0f;
constexpr float kPadding = 28.0f;
constexpr float kTallest = 560.0f;
constexpr float kTallestTight = 436.0f;
constexpr float kShortScreen = 640.0f;
constexpr float kSmall = 17.0f;
constexpr float kText = 21.0f;

bool Tight() { return ImGui::GetIO().DisplaySize.y < Ui(kShortScreen); }

float Eased(float share) {
  const float clamped = std::clamp(share, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

// Points. The column is at the same place in all steps.
struct Column {
  ImVec2 at;
  float wide = 0.0f;
  /// Above a view that's taller than wide, the scene is over the column.
  bool upright = false;
};

Column ColumnNow() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  Column column{.upright = screen.x < screen.y};
  column.wide =
      std::min(Ui(kWide), screen.x - safe.left - safe.right - Ui(32.0f));
  const float lowest =
      screen.y - safe.bottom - Ui(Tight() ? kTallestTight : kTallest);
  const float top = screen.y * (column.upright ? 0.44f : 0.36f);
  column.at.y = std::max(safe.top + Ui(10.0f), std::min(top, lowest));
  column.at.x = column.upright
                    ? (screen.x - column.wide) / 2.0f
                    : safe.left + std::max(Ui(kPadding), 0.07f * screen.x);
  return column;
}

// Darkens the picture round the column, less the further from its texts, which
// have a contrast of 4.5 or more with what's behind them.
void DrawShade(ImDrawList* draw, const Column& column) {
  constexpr int kAcross = 16;
  constexpr int kDown = 12;
  constexpr float kWash = 0.34f;
  constexpr float kPool = 0.44f;
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const ImVec2 middle{
      column.at.x + 0.42f * column.wide,
      column.at.y + Ui(0.42f * (Tight() ? kTallestTight : kTallest))};
  const ImVec2 reach{column.upright
                         ? 1.3f * column.wide
                         : std::min(1.25f * column.wide, 0.36f * screen.x),
                     Ui(460.0f)};
  const auto dark = [&](ImVec2 at) {
    const float past = column.upright
                           ? (column.at.y - at.y) / Ui(260.0f)
                           : (at.x - column.at.x - 0.5f * column.wide) /
                                 std::min(1.9f * column.wide, 0.5f * screen.x);
    const float x = (at.x - middle.x) / reach.x;
    const float y = (at.y - middle.y) / reach.y;
    const float wash = kWash * Eased(1.0f - past);
    const float pool = kPool * Eased(1.35f - std::hypot(x, y));
    return Faded(kSoot, wash + pool);
  };
  const ImVec2 step{screen.x / kAcross, screen.y / kDown};
  for (int j = 0; j < kDown; ++j) {
    for (int i = 0; i < kAcross; ++i) {
      const ImVec2 min{step.x * static_cast<float>(i),
                       step.y * static_cast<float>(j)};
      const ImVec2 max{min.x + step.x, min.y + step.y};
      draw->AddRectFilledMultiColor(min, max, dark(min), dark({max.x, min.y}),
                                    dark(max), dark({min.x, max.y}));
    }
  }
}

void DrawLogoOver(ImDrawList* draw, const Column& column) {
  const float tall = LogoHeight(column.wide);
  const float top = ScreenSafeArea().top;
  const float middle =
      column.upright ? top + Ui(48.0f) + tall / 2.0f
                     : column.at.y - Ui(Tight() ? 14.0f : 54.0f) - tall / 2.0f;
  if (middle - tall / 2.0f < top + Ui(8.0f)) {
    return;
  }
  DrawLogo(draw, {column.at.x + column.wide / 2.0f, middle}, column.wide);
}

void Space(float points) {
  ImGui::Dummy({1.0f, Ui(Tight() ? 0.55f * points : points)});
}

float WidthLeft() { return ImGui::GetContentRegionAvail().x; }

// Text wrapped at the column's width.
void Line(ImFont* font, float size, ImU32 color, const std::string& text) {
  const float tall =
      looks::Say(ImGui::GetWindowDrawList(), font, Ui(size),
                 ImGui::GetCursorScreenPos(), color, text, WidthLeft());
  ImGui::Dummy({WidthLeft(), tall});
}

void Heading(const std::string& text) {
  Line(GetFonts().title, Tight() ? 26.0f : 34.0f, kChalk, text);
  Space(16.0f);
}

bool Focused() { return ImGui::GetIO().NavVisible && ImGui::IsItemFocused(); }

bool Pointed() {
  return ImGui::IsItemHovered() || ImGui::IsItemActive() || Focused();
}

// Enter that no focused button takes.
bool EnterPressed() {
  return !ImGui::GetIO().WantTextInput &&
         !(ImGui::GetIO().NavVisible && ImGui::IsAnyItemFocused()) &&
         (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
          ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
}

// -1 for up or left and 1 for down or right. Keeps the arrows from ImGui.
int ArrowPressed() {
  int way = 0;
  for (const auto& [key, step] :
       {std::pair{ImGuiKey_UpArrow, -1}, std::pair{ImGuiKey_LeftArrow, -1},
        std::pair{ImGuiKey_DownArrow, 1}, std::pair{ImGuiKey_RightArrow, 1}}) {
    if (ImGui::IsKeyPressed(key)) {
      way = step;
    }
    ImGui::SetKeyOwner(key, ImGui::GetID("##arrows"));
  }
  return way;
}

bool Field(const char* id, const char* hint, std::span<char> text, bool wrong,
           ImGuiInputTextFlags flags = 0) {
  for (const ImGuiCol color :
       {ImGuiCol_NavCursor, ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered,
        ImGuiCol_FrameBgActive}) {
    ImGui::PushStyleColor(color, IM_COL32_BLACK_TRANS);
  }
  ImGui::PushStyleColor(ImGuiCol_Text, kChalk);
  ImGui::PushStyleColor(ImGuiCol_TextDisabled, kLink);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      {Ui(2.0f), Ui(Tight() ? 7.0f : 10.0f)});
  ImGui::PushFont(GetFonts().text, kText);
  ImGui::SetNextItemWidth(WidthLeft());
  const bool done =
      TextField(id, hint, text, flags | ImGuiInputTextFlags_EnterReturnsTrue);
  const bool lit = ImGui::IsItemActive() || Focused();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  looks::Rule(ImGui::GetWindowDrawList(), min.x, max.x, max.y - Ui(2.0f), 820,
              wrong ? kWrong : (lit ? kOchre : kDust));
  ImGui::PopFont();
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(6);
  return done;
}

// The one main button of a step. `id` is stable, `text` is translated.
bool MainButton(const char* id, const std::string& text, bool enabled = true) {
  const ImVec2 size{WidthLeft(), Ui(Tight() ? 46.0f : 54.0f)};
  ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
  const bool clicked =
      ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav) && enabled;
  ImGui::PopStyleColor();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  looks::Block(draw, min, max, looks::SeedAt(min),
               !enabled ? kPeat : (Pointed() ? kOchre : looks::kBone));
  ImFont* font = GetFonts().bold;
  float tall = Ui(22.0f);
  const float room = size.x - Ui(28.0f);
  tall *= std::min(
      1.0f, room / font->CalcTextSizeA(tall, FLT_MAX, 0.0f, text.c_str()).x);
  looks::WriteMiddle(draw, font, tall,
                     {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f},
                     enabled ? kSoot : kAsh, text);
  return clicked;
}

// Quiet text buttons on one line, or on more where they don't fit.
class Links {
 public:
  Links() : wide_(WidthLeft()) {}

  bool Add(const char* id, const std::string& text) {
    constexpr float kApart = 26.0f;
    ImFont* font = GetFonts().text;
    const float size = Ui(18.0f);
    const ImVec2 extent =
        font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
    const float tall = TouchScreen() ? Ui(42.0f) : extent.y + Ui(12.0f);
    if (used_ > 0.0f && used_ + Ui(kApart) + extent.x <= wide_) {
      ImGui::SameLine(0.0f, Ui(kApart));
      used_ += Ui(kApart);
    } else {
      used_ = 0.0f;
    }
    used_ += extent.x;
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    const bool clicked = ImGui::InvisibleButton(id, {extent.x, tall},
                                                ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 at{min.x, min.y + (tall - extent.y) / 2.0f};
    const bool lit = Pointed();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (lit) {
      const float y = at.y + extent.y + Ui(1.0f);
      looks::Hairline(draw, {at.x, y}, {at.x + extent.x, y}, kOchre, 1.5f);
    }
    looks::Say(draw, font, size, at, lit ? kChalk : kLink, text);
    return clicked;
  }

 private:
  float wide_;
  float used_ = 0.0f;
};

// A label on the left. Returns the width that's left for the control, at the
// cursor. Call EndRow() after the control.
struct LabelRow {
  ImVec2 at;
  float tall = 0.0f;
  float room = 0.0f;
};

LabelRow BeginRow(const char* label) {
  constexpr float kLead = 122.0f;
  LabelRow row{.at = ImGui::GetCursorScreenPos(),
               .tall = Ui(Tight() ? 36.0f : 42.0f)};
  const float size = Ui(kSmall);
  const float tall =
      GetFonts().text->CalcTextSizeA(size, FLT_MAX, 0.0f, label).y;
  looks::Say(ImGui::GetWindowDrawList(), GetFonts().text, size,
             {row.at.x, row.at.y + (row.tall - tall) / 2.0f}, kLink, label);
  row.room = WidthLeft() - Ui(kLead);
  ImGui::SetCursorScreenPos({row.at.x + Ui(kLead), row.at.y});
  return row;
}

void EndRow(const LabelRow& row) {
  ImGui::SetCursorScreenPos(row.at);
  ImGui::Dummy({WidthLeft(), row.tall});
}

bool Arrow(const char* id, ImVec2 size, float way) {
  ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
  const bool clicked =
      ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
  ImGui::PopStyleColor();
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 middle{min.x + size.x / 2.0f, min.y + size.y / 2.0f};
  const float half = Ui(5.5f);
  const std::array<ImVec2, 3> points = {
      {{middle.x - way * 0.5f * half, middle.y - half},
       {middle.x + way * 0.5f * half, middle.y},
       {middle.x - way * 0.5f * half, middle.y + half}}};
  ImGui::GetWindowDrawList()->AddPolyline(
      points.data(), static_cast<int>(points.size()), Pointed() ? kOchre : kAsh,
      ImDrawFlags_None, Ui(2.2f));
  return clicked;
}

void Stepper(const char* label, const std::vector<std::string>& names,
             uint32_t* at) {
  if (names.size() < 2) {
    return;
  }
  const auto count = static_cast<uint32_t>(names.size());
  *at %= count;
  ImGui::PushID(label);
  const LabelRow row = BeginRow(Tr(label));
  const ImVec2 arrow{Ui(44.0f), row.tall};
  if (Arrow("##back", arrow, -1.0f)) {
    *at = (*at + count - 1) % count;
  }
  const ImVec2 min = ImGui::GetItemRectMin();
  ImGui::SetCursorScreenPos({min.x + row.room - arrow.x, min.y});
  if (Arrow("##on", arrow, 1.0f)) {
    *at = (*at + 1) % count;
  }
  looks::WriteMiddle(ImGui::GetWindowDrawList(), GetFonts().text, Ui(18.0f),
                     {min.x + row.room / 2.0f, min.y + row.tall / 2.0f}, kChalk,
                     names[*at]);
  EndRow(row);
  ImGui::PopID();
}

google::protobuf::RepeatedField<uint32_t> Shirts() {
  google::protobuf::RepeatedField<uint32_t> colors;
  for (int shirt = 0; shirt < kShirtColors; ++shirt) {
    colors.Add(static_cast<uint32_t>(
        ColorToInt(ShirtColor(static_cast<uint32_t>(shirt)))));
  }
  return colors;
}

// palette in 0xRRGGBBAA. Hidden for a single color.
void Swatches(const char* label,
              const google::protobuf::RepeatedField<uint32_t>& palette,
              uint32_t* at, bool by_lightness = false) {
  if (palette.size() < 2) {
    return;
  }
  *at %= static_cast<uint32_t>(palette.size());
  ImGui::PushID(label);
  std::vector<int> order(palette.size());
  std::iota(order.begin(), order.end(), 0);
  if (by_lightness) {
    const auto lightness = [&](int i) {
      const Color c = GetColor(palette[i]);
      return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
    };
    std::ranges::stable_sort(
        order, [&](int a, int b) { return lightness(a) > lightness(b); });
  }
  LabelRow row = BeginRow(Tr(label));
  // Without the label where that would make them too narrow for a finger.
  constexpr float kFinger = 34.0f;
  if (TouchScreen() &&
      row.room < Ui(kFinger) * static_cast<float>(palette.size())) {
    ImGui::SetCursorScreenPos(row.at);
    row.room = WidthLeft();
  }
  const float step = std::min(Ui(TouchScreen() ? 44.0f : 32.0f),
                              row.room / static_cast<float>(palette.size()));
  const ImVec2 from = ImGui::GetCursorScreenPos();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (int n = 0; n < palette.size(); ++n) {
    const int i = order[n];
    ImGui::PushID(i);
    ImGui::SetCursorScreenPos({from.x + step * static_cast<float>(n), from.y});
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    if (ImGui::InvisibleButton("##swatch", {step, row.tall},
                               ImGuiButtonFlags_EnableNav)) {
      *at = static_cast<uint32_t>(i);
    }
    ImGui::PopStyleColor();
    const bool picked = *at == static_cast<uint32_t>(i);
    const ImVec2 middle{from.x + step * (static_cast<float>(n) + 0.5f),
                        from.y + row.tall / 2.0f};
    const Color color = GetColor(palette[i]);
    const float round = std::min(0.36f * step, Ui(11.0f));
    draw->AddCircleFilled(middle, round,
                          IM_COL32(color.r, color.g, color.b, 255));
    if (picked || Pointed()) {
      draw->AddCircle(middle, round + Ui(3.0f), picked ? kOchre : kAsh, 0,
                      Ui(2.0f));
    }
    ImGui::PopID();
  }
  EndRow(row);
  ImGui::PopID();
}

/// A bust with the colors and the hair of a preset.
void DrawBust(ImDrawList* draw, ImVec2 min, float size,
              const figures::Figures& figures, const figures::Preset& preset) {
  const auto paint = [](uint32_t rgba) {
    const Color c = GetColor(rgba);
    return IM_COL32(c.r, c.g, c.b, 255);
  };
  const Color cloth = ShirtColor(preset.shirt());
  const ImU32 shirt = IM_COL32(cloth.r, cloth.g, cloth.b, 255);
  const ImU32 skin = paint(figures.skins(static_cast<int>(preset.skin())));
  const ImU32 hair =
      paint(figures.hair_colors(static_cast<int>(preset.hair_color())));
  const figures::Hair& style = figures.hairs(static_cast<int>(preset.hair()));
  const figures::Locks& locks = style.locks();
  const bool bald = !style.has_locks() || locks.bald();
  const ImVec2 head{min.x + 0.5f * size, min.y + 0.43f * size};
  const float radius = 0.22f * size;
  const float broad = 0.25f + 0.035f * static_cast<float>(preset.build());
  // How far down the hair falls at the back, in head radii.
  const float fall = bald ? 0.0f : -locks.end_back();
  draw->PushClipRect(min, {min.x + size, min.y + size}, true);
  if (locks.tail() > 0.0f) {
    draw->AddCircleFilled({head.x + 1.05f * radius, head.y - 0.5f * radius},
                          0.42f * radius, hair);
  }
  if (fall > 1.0f) {
    draw->AddRectFilled(
        {head.x - 1.15f * radius, head.y - 0.3f * radius},
        {head.x + 1.15f * radius, head.y + std::min(fall, 2.2f) * radius}, hair,
        0.5f * radius);
  }
  draw->AddRectFilled({head.x - broad * size, head.y + 1.25f * radius},
                      {head.x + broad * size, min.y + 1.3f * size}, shirt,
                      0.16f * size);
  draw->AddRectFilled({head.x - 0.36f * radius, head.y + 0.6f * radius},
                      {head.x + 0.36f * radius, head.y + 1.5f * radius}, skin,
                      0.2f * radius);
  draw->AddCircleFilled(head, radius, skin);
  if (locks.beard() > 0.0f) {
    draw->PathArcTo(head, 1.06f * radius, 0.16f * PI, 0.84f * PI);
    draw->PathFillConvex(hair);
  }
  if (!bald) {
    draw->PathArcTo({head.x, head.y - 0.06f * radius}, 1.14f * radius,
                    1.12f * PI, 1.88f * PI);
    draw->PathFillConvex(hair);
  }
  draw->PopClipRect();
}

/// Returns the preset that was clicked, or null.
const figures::Preset* Presets(const figures::Figures& figures,
                               const protocol::Looks& looks) {
  const int count = figures.presets_size();
  if (count == 0) {
    return nullptr;
  }
  const figures::Preset* clicked = nullptr;
  const float gap = Ui(8.0f);
  const float size =
      std::min(Ui(Tight() ? 50.0f : 60.0f),
               (WidthLeft() + gap) / static_cast<float>(count) - gap);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImGui::PushID("presets");
  for (int i = 0; i < count; ++i) {
    const figures::Preset& preset = figures.presets(i);
    if (i > 0) {
      ImGui::SameLine(0.0f, gap);
    }
    ImGui::PushID(i);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    if (ImGui::InvisibleButton("##preset", {size, size},
                               ImGuiButtonFlags_EnableNav)) {
      clicked = &preset;
    }
    ImGui::PopStyleColor();
    const bool picked = looks.build() == preset.build() &&
                        looks.skin() == preset.skin() &&
                        looks.hair() == preset.hair() &&
                        looks.hair_color() == preset.hair_color() &&
                        looks.shirt() == preset.shirt();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    draw->AddRectFilled(min, max, kPeat);
    DrawBust(draw, min, size, figures, preset);
    if (picked || Pointed()) {
      draw->AddRect(min, max, picked ? kOchre : kAsh, 0.0f, 0, Ui(2.0f));
    }
    ImGui::PopID();
  }
  ImGui::PopID();
  return clicked;
}

template <typename Named>
std::vector<std::string> NamesOf(
    const google::protobuf::RepeatedPtrField<Named>& each) {
  std::vector<std::string> names;
  names.reserve(each.size());
  for (int i = 0; i < each.size(); ++i) {
    names.push_back(each[i].name().empty() ? absl::StrCat(i + 1)
                                           : NameOf(each[i]));
  }
  return names;
}

// Four lines of eight bytes, the format of scripts/certificates.sh.
std::string FourLines(const std::string& fingerprint) {
  const std::vector<std::string_view> pairs = absl::StrSplit(fingerprint, ':');
  std::vector<std::string> lines;
  for (std::size_t i = 0; i < pairs.size(); i += 8) {
    const std::size_t end = std::min(pairs.size(), i + 8);
    lines.push_back(absl::StrJoin(pairs.begin() + i, pairs.begin() + end, ":"));
  }
  return absl::StrJoin(lines, "\n");
}

// What the login server refuses, by its text in English.
LoginScreen::About AboutOf(std::string_view refusal) {
  using About = LoginScreen::About;
  for (const auto& [text, about] : {
           std::pair<std::string_view, About>{"Wrong name or password.",
                                              About::kPassword},
           {"Passwords are at least 8 characters long.", About::kPassword},
           {"Passwords are at most 128 characters long.", About::kPassword},
           {"That name is taken.", About::kUsername},
           {"Names are 3 to 16 characters long.", About::kUsername},
           {"Names are letters, digits and underscores.", About::kUsername},
           {"Someone in $0 is called that already.", About::kUsername},
       }) {
    if (refusal == text) {
      return about;
    }
  }
  return About::kForm;
}

}  // namespace

Figure LoginScreen::FigureOf(const protocol::CharacterListing& character,
                             const ItemTable& items,
                             const figures::Figures& figures) {
  Figure figure;
  figure.id = character.id();
  if (character.has_looks()) {
    figure.features = FeaturesOf(figures, character.looks());
  }
  figure.name = character.name();
  figure.level = static_cast<int>(character.level());
  figure.weapon = character.weapon();
  figure.wearing = {character.wearing().begin(), character.wearing().end()};
  if (character.fresh()) {
    std::vector<items::Slot> taken;
    for (const items::Stack& stack : items.starting) {
      const auto item = items.by_id.find(stack.item());
      if (item == items.by_id.end() || !item->second.has_equip()) {
        continue;
      }
      const items::Slot slot = item->second.equip().slot();
      if (std::ranges::find(taken, slot) != taken.end()) {
        continue;
      }
      taken.push_back(slot);
      if (slot == items::SLOT_MAIN_HAND) {
        figure.weapon = stack.item();
      } else {
        figure.wearing.push_back(stack.item());
      }
    }
  }
  figure.from = protocol::MOTION_IDLE;
  figure.to = protocol::MOTION_IDLE;
  figure.blend = 1.0f;
  return figure;
}

void LoginScreen::Remember(const ServerSettings& last) {
  last_ = last;
  if (username_[0] == '\0') {
    const std::size_t length =
        std::min(last.username.size(), username_.size() - 1);
    std::copy_n(last.username.begin(), length, username_.begin());
    username_[length] = '\0';
  }
}

std::optional<protocol::LoginRequest> LoginScreen::Build() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  const Column column = ColumnNow();
  ImDrawList* back = ImGui::GetBackgroundDrawList();
  if (scene_ < 1.0f) {
    constexpr ImU32 kGround = IM_COL32(20, 17, 17, 255);
    back->AddRectFilled({0.0f, 0.0f}, screen, Faded(kGround, 1.0f - scene_));
  }
  DrawShade(back, column);
  DrawLogoOver(back, column);

  const std::string version = absl::StrCat("nanoMMO ", kVersion);
  constexpr float kCorner = 14.0f;
  const float size = Ui(14.0f);
  const ImVec2 extent =
      GetFonts().text->CalcTextSizeA(size, FLT_MAX, 0.0f, version.c_str());
  looks::WriteOver(back, GetFonts().text, size,
                   {screen.x - safe.right - extent.x - Ui(kCorner),
                    screen.y - safe.bottom - extent.y - Ui(kCorner)},
                   kAsh, version);

  if (shown_step_ != step_ || shown_since_ == 0.0) {
    shown_step_ = step_;
    shown_since_ = ImGui::GetTime();
  }
  // A step taller than the room for it moves up.
  const ImGuiWindow* was = ImGui::FindWindowByName(kColumn);
  const float tall = was != nullptr ? was->Size.y : 0.0f;
  const ImVec2 padding{Ui(kPadding), Ui(8.0f)};
  const float top = std::min(column.at.y - padding.y,
                             screen.y - safe.bottom - Ui(6.0f) - tall);
  ImGui::SetNextWindowPos({column.at.x - padding.x, std::max(top, safe.top)});
  ImGui::SetNextWindowSize({column.wide + 2.0f * padding.x, 0.0f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {Ui(9.0f), 0.0f});
  ImGui::Begin(kColumn, nullptr, kBare);
  std::optional<protocol::LoginRequest> request;
  if (!lost_.empty()) {
    request = BuildLost();
  } else if (outdated()) {
    request = BuildOutdated();
  } else {
    ImGui::BeginDisabled(connecting_);
    switch (step_) {
      case Step::kAccount:
        if (question_) {
          BuildQuestion();
        } else {
          request = BuildAccount();
        }
        break;
      case Step::kWorlds:
        request = BuildWorlds();
        break;
      case Step::kCharacters:
        request = BuildCharacters();
        break;
      case Step::kCreate:
        request = BuildCreate();
        break;
    }
    ImGui::EndDisabled();
  }
  FadeWindow(
      Eased(static_cast<float>(ImGui::GetTime() - shown_since_) / kFadeIn));
  ImGui::End();
  ImGui::PopStyleVar(2);
  if (request) {
    quiet_ = !request->session().empty() && !request->enter() &&
             !request->create_character() && !request->delete_character();
  }
  return request;
}

void LoginScreen::ShowError(std::string error, About about) {
  if (!lost_.empty() && about == About::kServer) {
    restarting_ = true;
  }
  // The refresh in the background repeats an error.
  if (!error.empty() && error_.empty()) {
    refocus_ = true;
  }
  error_ = std::move(error);
  about_ = about;
  // The address that the error is about is in the field.
  server_open_ = server_open_ || (!error_.empty() && about == About::kServer);
}

void LoginScreen::GoTo(Step step) {
  step_ = step;
  error_.clear();
  deleting_ = false;
  turn_ = 0.0f;
  refocus_ = true;
  // A list that's old is asked for at once.
  listed_at_ = -kRelist;
}

void LoginScreen::LogOut() {
  session_.clear();
  characters_.clear();
  worlds_.clear();
  world_.reset();
  password_.fill('\0');
  GoTo(Step::kAccount);
}

void LoginScreen::LeaveServer() {
  server_version_.clear();
  LogOut();
}

void LoginScreen::GoBack() {
  if (ImGui::GetIO().WantTextInput || connecting_ || !lost_.empty()) {
    return;
  }
  if (question_) {
    answer_ = Answer::kCancel;
    question_.reset();
    return;
  }
  if (outdated()) {
    LeaveServer();
    return;
  }
  if (deleting_) {
    deleting_ = false;
    return;
  }
  switch (step_) {
    case Step::kAccount:
      if (server_open_) {
        server_open_ = false;
      } else if (registering_) {
        registering_ = false;
        error_.clear();
      }
      break;
    case Step::kWorlds:
      if (world_) {
        GoTo(Here().empty() ? Step::kCreate : Step::kCharacters);
      } else {
        LogOut();
      }
      break;
    case Step::kCharacters:
      LogOut();
      break;
    case Step::kCreate:
      if (Here().empty()) {
        LogOut();
      } else {
        GoTo(Step::kCharacters);
      }
      break;
  }
}

std::vector<const protocol::WorldListing*> LoginScreen::Open() const {
  std::vector<const protocol::WorldListing*> open;
  for (const protocol::WorldListing& world : worlds_) {
    if (world.content() == content_) {
      open.push_back(&world);
    }
  }
  return open;
}

void LoginScreen::Choose() {
  const std::vector<const protocol::WorldListing*> open = Open();
  std::vector<const protocol::WorldListing*> with;
  for (const protocol::WorldListing* world : open) {
    if (CountIn(world->name()) > 0) {
      with.push_back(world);
    }
  }
  const auto last =
      std::ranges::find(with, last_.world, &protocol::WorldListing::name);
  if (last != with.end()) {
    GoIn(**last);
  } else if (with.size() == 1) {
    GoIn(*with.front());
  } else if (characters_.empty() && !open.empty()) {
    GoIn(
        **std::ranges::max_element(open, {}, &protocol::WorldListing::players));
  } else {
    GoTo(Step::kWorlds);
  }
}

void LoginScreen::GoIn(const protocol::WorldListing& world) {
  world_ = world;
  const std::vector<const protocol::CharacterListing*> here = Here();
  if (here.empty()) {
    picked_ = 0;
    StartCreating();
    return;
  }
  const bool known = std::ranges::any_of(
      here, [&](const auto* c) { return c->id() == last_.character; });
  picked_ = known ? last_.character : here.front()->id();
  GoTo(Step::kCharacters);
}

void LoginScreen::Pick(uint32_t character) {
  if (picked_ == character) {
    return;
  }
  picked_ = character;
  deleting_ = false;
  turn_ = 0.0f;
  error_.clear();
}

void LoginScreen::ShowLost(std::string lost) {
  lost_ = std::move(lost);
  restarting_ = back_up_ = false;
  played_ = picked_;
  listed_at_ = -kRelist;
}

void LoginScreen::FindWorldAgain() {
  if (!world_) {
    return;
  }
  const auto listed =
      std::ranges::find(worlds_, world_->name(), &protocol::WorldListing::name);
  if (listed == worlds_.end()) {
    restarting_ = true;
  } else if (listed->content() != content_) {
    lost_.clear();
    GoTo(Step::kWorlds);
  } else {
    back_up_ = restarting_ && picked_ == played_;
  }
}

bool LoginScreen::outdated() const {
  return (!server_version_.empty() && !Compatible(kVersion, server_version_)) ||
         (!worlds_.empty() && Open().empty());
}

void LoginScreen::Show(const protocol::LoginReply& reply) {
  server_version_ = reply.version();
  // Login servers before 0.96.0 send no `why`, but English text in `error`.
  if (reply.ok()) {
    ShowError("");
  } else if (reply.has_why()) {
    ShowError(Translated(reply.why()), AboutOf(reply.why().text()));
  } else {
    ShowError(reply.error(), AboutOf(reply.error()));
  }
  if (reply.session().empty()) {
    lost_.clear();
    if (step_ != Step::kAccount) {
      const std::string error = std::exchange(error_, "");
      LogOut();
      ShowError(error);
    }
    session_.clear();
    return;
  }
  const bool first = session_.empty();
  const bool none = Open().empty();
  session_ = reply.session();
  const std::vector<Entry> were = Entries();
  const std::string selected = selected_world_ < static_cast<int>(were.size())
                                   ? were[selected_world_].name
                                   : "";
  if (reply.ok()) {
    worlds_ = {reply.worlds().begin(), reply.worlds().end()};
  }
  characters_ = {reply.characters().begin(), reply.characters().end()};
  const std::vector<Entry> entries = Entries();
  const auto same = std::ranges::find(entries, selected, &Entry::name);
  selected_world_ =
      same != entries.end()
          ? static_cast<int>(same - entries.begin())
          : std::clamp(selected_world_, 0,
                       std::max(static_cast<int>(entries.size()) - 1, 0));
  // The first list, or the first world to come up while none was.
  if (first || (step_ == Step::kWorlds && !world_ && none && !Open().empty())) {
    Choose();
    return;
  }
  if (world_) {
    const auto now = std::ranges::find_if(worlds_, [&](const auto& world) {
      return world.name() == world_->name();
    });
    if (now != worlds_.end()) {
      world_ = *now;
    }
  }
  const std::vector<const protocol::CharacterListing*> here = Here();
  const auto named = std::ranges::find_if(
      here, [&](const auto* c) { return c->name() == new_name_.data(); });
  if (reply.ok() && named != here.end() && new_name_[0] != '\0') {
    picked_ = (*named)->id();
    turn_ = 0.0f;
    new_name_.fill('\0');
    if (step_ == Step::kCreate) {
      GoTo(Step::kCharacters);
    }
  } else if (std::ranges::none_of(
                 here, [&](const auto* c) { return c->id() == picked_; })) {
    picked_ = here.empty() ? 0 : here.front()->id();
  }
  // The last character of the world was deleted.
  if (step_ == Step::kCharacters && here.empty()) {
    StartCreating();
  }
  if (!lost_.empty() && reply.ok()) {
    FindWorldAgain();
  }
}

void LoginScreen::set_server(const std::string& address, std::string hint) {
  const std::size_t length = std::min(address.size(), server_.size() - 1);
  std::copy_n(address.begin(), length, server_.begin());
  server_[length] = '\0';
  server_hint_ = std::move(hint);
}

void LoginScreen::AskTrust(const std::string& address,
                           const std::string& fingerprint) {
  question_ = Question{.address = address, .fingerprint = fingerprint};
  error_.clear();
}

void LoginScreen::ShowChanged(const std::string& address,
                              const std::string& day,
                              const std::string& trusted,
                              const std::string& fingerprint) {
  question_ = Question{.changed = true,
                       .address = address,
                       .fingerprint = fingerprint,
                       .day = day,
                       .trusted = trusted};
  error_.clear();
}

std::string LoginScreen::character_name() const {
  const auto found = std::ranges::find_if(
      characters_, [&](const auto& c) { return c.id() == picked_; });
  return found != characters_.end() ? found->name() : "";
}

protocol::LoginRequest LoginScreen::WithSession() const {
  protocol::LoginRequest request;
  request.set_session(session_);
  return request;
}

std::vector<const protocol::CharacterListing*> LoginScreen::Here() const {
  std::vector<const protocol::CharacterListing*> here;
  for (const protocol::CharacterListing& character : characters_) {
    if (world_ && character.world() == world_->name()) {
      here.push_back(&character);
    }
  }
  return here;
}

int LoginScreen::CountIn(const std::string& world) const {
  return static_cast<int>(std::ranges::count_if(
      characters_, [&](const auto& c) { return c.world() == world; }));
}

void LoginScreen::BuildError(About about, float room) {
  if (error_.empty() || about != about_) {
    Space(room);
    return;
  }
  const float from = ImGui::GetCursorPosY();
  ImGui::Dummy({1.0f, Ui(5.0f)});
  Line(GetFonts().text, kSmall, kWrong, error_);
  ImGui::Dummy({1.0f, Ui(7.0f)});
  // One line fits into the gap that's there without an error.
  const float left = Ui(room) - (ImGui::GetCursorPosY() - from);
  if (left > 0.0f) {
    ImGui::Dummy({1.0f, left});
  }
}

std::optional<protocol::LoginRequest> LoginScreen::BuildAccount() {
  const bool ready = !connecting_;
  // A phone's keyboard would cover the form.
  const bool refocus = refocus_ && ready && !TouchScreen();
  refocus_ = refocus_ && !ready;
  const auto wrong = [&](About about) {
    return !error_.empty() && about_ == about;
  };
  if (refocus && (username_[0] == '\0' || wrong(About::kUsername))) {
    ImGui::SetKeyboardFocusHere();
  }
  const bool named =
      Field("##name", Tr("Username"), username_, wrong(About::kUsername));
  BuildError(About::kUsername, 14.0f);
  if ((refocus && username_[0] != '\0' && !wrong(About::kUsername)) ||
      (named && password_[0] == '\0')) {
    ImGui::SetKeyboardFocusHere();
  }
  const bool entered =
      Field("##password", Tr("Password"), password_, wrong(About::kPassword),
            ImGuiInputTextFlags_Password);
  BuildError(About::kPassword, 28.0f);
  const bool pressed =
      MainButton("##submit",
                 Busy() ? Tr("Connecting…")
                        : (registering_ ? Tr("Create account") : Tr("Log in")),
                 ready);
  BuildError(About::kForm, 14.0f);
  Links links;
  if (links.Add("##account",
                registering_ ? Tr("Existing account") : Tr("New account"))) {
    registering_ = !registering_;
    refocus_ = true;
    error_.clear();
  }
  bool opened = false;
  if (server_hint_ && links.Add("##server-link", Tr("Server"))) {
    server_open_ = !server_open_;
    opened = server_open_;
  }
  if (links.Add("##offline", Tr("Play offline"))) {
    offline_ = true;
  }
  bool addressed = false;
  if (server_hint_ && server_open_) {
    Space(8.0f);
    if (opened) {
      ImGui::SetKeyboardFocusHere();
    }
    addressed = Field("##server", server_hint_->c_str(), server_,
                      wrong(About::kServer));
    if (!server_note_.empty()) {
      ImGui::Dummy({1.0f, Ui(5.0f)});
      Line(GetFonts().text, kSmall, kAsh, server_note_);
    }
  }
  BuildError(About::kServer, 0.0f);

  if (!pressed && !entered && !addressed && !(named && password_[0] != '\0')) {
    return std::nullopt;
  }
  if (username_[0] == '\0' || password_[0] == '\0') {
    refocus_ = true;
    return std::nullopt;
  }
  protocol::LoginRequest request;
  request.set_username(username_.data());
  request.set_password(password_.data());
  request.set_new_account(registering_);
  request.set_version(kVersion);
  // The session token replaces the password from here on.
  password_.fill('\0');
  error_.clear();
  return request;
}

void LoginScreen::BuildQuestion() {
  if (!question_) {
    return;
  }
  const Question question = *question_;
  const bool changed = question.changed;
  const auto say = [](ImU32 color, const std::string& text) {
    Line(GetFonts().text, kSmall, color, text);
  };
  Heading(changed ? Tr("Another authority") : Tr("A new server"));
  if (changed) {
    // A new CA and a man in the middle look the same to the client.
    say(kChalk,
        question.day.empty()
            ? absl::Substitute(Tr("The server at $0 sent a certificate from "
                                  "an authority other than the one trusted "
                                  "for it."),
                               question.address)
            : absl::Substitute(Tr("The server at $0 sent a certificate from "
                                  "an authority other than the one trusted "
                                  "for it on $1."),
                               question.address, question.day));
    Space(12.0f);
    say(kAsh, Tr("Trusted"));
    say(kChalk, question.trusted.empty()
                    ? std::string(Tr("Its file holds no certificate."))
                    : FourLines(question.trusted));
    Space(12.0f);
    say(kAsh, Tr("Sent now"));
    say(kChalk, FourLines(question.fingerprint));
    Space(12.0f);
    say(kAsh, Tr("New certificates on the server bring a new authority, and "
                 "so would someone between this client and the server. Trust "
                 "the new one if its fingerprint is the one the server's "
                 "owner gave you."));
  } else {
    say(kChalk,
        absl::Substitute(Tr("This client hasn't met the server at $0 before."),
                         question.address));
    Space(12.0f);
    say(kAsh, Tr("SHA-256 fingerprint"));
    say(kChalk, FourLines(question.fingerprint));
    Space(12.0f);
    say(kAsh, Tr("Trust it if the fingerprint is the one the "
                 "server's owner gave you."));
  }
  Space(20.0f);
  const float half = (WidthLeft() - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
  const bool cancel =
      GameButton("Cancel", half, false, true, ImGuiButtonFlags_EnableNav);
  ImGui::SameLine();
  const bool trust =
      GameButton("Trust", half, !changed, true, ImGuiButtonFlags_EnableNav);
  if (cancel || trust) {
    answer_ = cancel ? Answer::kCancel : Answer::kTrust;
    question_.reset();
  }
}

std::optional<protocol::LoginRequest> LoginScreen::BuildLost() {
  Line(GetFonts().text, kText, kChalk,
       absl::StrCat(ICON_FA_LINK_SLASH " ", lost_));
  if (restarting_ && world_) {
    Space(8.0f);
    // Translators: $0 is a world and $1 a character, both by name.
    Line(GetFonts().text, kText, kAsh,
         absl::Substitute(
             Tr("$0 is restarting. $1 goes back in as soon as it's up."),
             world_->name(), character_name()));
  }
  Space(24.0f);
  if (MainButton("##continue", Tr("Continue")) || EnterPressed()) {
    lost_.clear();
    return std::nullopt;
  }
  if (session_.empty() || !world_) {
    return std::nullopt;
  }
  if (back_up_ && !connecting_) {
    lost_.clear();
    error_.clear();
    protocol::LoginRequest request = WithSession();
    request.set_enter(true);
    request.set_character(played_);
    return request;
  }
  return Refresh(kLookAgain) ? std::optional(WithSession()) : std::nullopt;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildOutdated() {
  Heading(Tr("Out of step with the servers"));
  std::string apart = Tr("The servers have another version of the game.");
  if (!server_version_.empty() && server_version_ != kVersion) {
    // Translators: Both are versions, such as 0.119.0.
    apart = absl::Substitute(
        Tr("The servers have version $0, and this client is $1."),
        server_version_, kVersion);
  }
  Line(GetFonts().text, kText, kAsh, apart);
  Space(8.0f);
  Line(GetFonts().text, kText, kChalk,
       OnThePage() ? Tr("Reload the page to get the newest client.")
                   : Tr("Get the newest client to play here."));
  Space(24.0f);
  if (MainButton("##newest", OnThePage() ? Tr("Reload") : Tr("Download"))) {
    GetNewestClient();
  }
  Links links;
  if (links.Add("##log-out", Tr("Back"))) {
    LeaveServer();
    return std::nullopt;
  }
  return !session_.empty() && Refresh(kRelist) ? std::optional(WithSession())
                                               : std::nullopt;
}

std::vector<LoginScreen::Entry> LoginScreen::Entries() const {
  std::vector<Entry> entries;
  entries.reserve(worlds_.size());
  for (const protocol::WorldListing& world : worlds_) {
    entries.push_back({.name = world.name(),
                       .players = static_cast<int>(world.players()),
                       .listed = true,
                       .matches = world.content() == content_});
  }
  for (const protocol::CharacterListing& character : characters_) {
    if (std::ranges::find(entries, character.world(), &Entry::name) ==
        entries.end()) {
      entries.push_back({.name = character.world()});
    }
  }
  return entries;
}

bool LoginScreen::Refresh(double every) {
  const double now = ImGui::GetTime();
  const bool due = !connecting_ && now - listed_at_ >= every;
  if (!due && !ImGui::IsKeyPressed(ImGuiKey_F5)) {
    return false;
  }
  listed_at_ = now;
  return true;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildWorlds() {
  const std::vector<Entry> entries = Entries();
  const int count = static_cast<int>(entries.size());
  selected_world_ =
      std::clamp(selected_world_ + ArrowPressed(), 0, std::max(count - 1, 0));
  std::optional<int> pick;
  if (EnterPressed() && count > 0) {
    pick = selected_world_;
  }
  if (count == 0) {
    Heading(Tr("No worlds are up."));
    Line(GetFonts().text, kText, kAsh,
         Tr("Start nanommo_server, and it shows here."));
  } else {
    Heading(Tr("Choose a world"));
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (int i = 0; i < count; ++i) {
    const Entry& world = entries[i];
    const bool open = world.listed && world.matches;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 size{WidthLeft(), Ui(Tight() ? 48.0f : 62.0f)};
    const looks::PageRow row =
        looks::Row(absl::StrCat("##world-", world.name).c_str(), at, size,
                   i == selected_world_);
    if (row.clicked) {
      selected_world_ = i;
      pick = i;
    }
    const bool lit = row.hovered || i == selected_world_;
    const ImU32 color = open ? kLink : Faded(kAsh, 0.7f);
    looks::Say(draw, GetFonts().title, Ui(30.0f), {at.x, at.y + Ui(2.0f)},
               open && lit ? kChalk : color, world.name);
    std::string playing = Tr("Offline");
    if (world.listed) {
      // Translators: How many are playing in the world.
      playing = absl::Substitute(TrN("$0 playing", "$0 playing", world.players),
                                 world.players);
      if (!world.matches) {
        playing += absl::StrCat(", ", Tr("another version"));
      }
    }
    looks::SayRight(draw, GetFonts().text, Ui(kSmall),
                    {at.x + size.x, at.y + Ui(5.0f)}, color, playing);
    if (const int yours = CountIn(world.name); yours > 0) {
      looks::SayRight(draw, GetFonts().text, Ui(kSmall),
                      {at.x + size.x, at.y + Ui(25.0f)}, color,
                      absl::Substitute(Tr("$0 of your characters"), yours));
    }
    ImGui::SetCursorScreenPos(at);
    ImGui::Dummy(size);
  }
  BuildError(About::kForm, 18.0f);
  Links links;
  bool back = false;
  if (world_) {
    back = links.Add("##back", Tr("Back"));
  }
  if (links.Add("##log-out", Tr("Log out"))) {
    LogOut();
    return std::nullopt;
  }
  if (back) {
    GoTo(Here().empty() ? Step::kCreate : Step::kCharacters);
    return std::nullopt;
  }
  if (pick) {
    const Entry& picked = entries[*pick];
    const auto listed = std::ranges::find_if(
        worlds_, [&](const auto& w) { return w.name() == picked.name; });
    if (listed == worlds_.end()) {
      ShowError(absl::Substitute(Tr("$0 is offline."), picked.name));
    } else if (!picked.matches) {
      ShowError(absl::Substitute(
          Tr("$0 has another version of the game than this client."),
          picked.name));
    } else {
      GoIn(*listed);
      return std::nullopt;
    }
  }
  if (!Refresh(kRelist)) {
    return std::nullopt;
  }
  return WithSession();
}

bool LoginScreen::BuildStage(
    const std::vector<const protocol::CharacterListing*>& here) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const bool drafting = step_ == Step::kCreate;
  bool twice = false;
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(screen);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin(
      "##stage", nullptr,
      kBare | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
  const auto drag = [&] {
    if (ImGui::IsItemActive()) {
      turn_ += ImGui::GetIO().MouseDelta.x * kTurnPerPixel / UiScale();
    }
    if (ImGui::IsItemHovered()) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
  };
  if (drafting) {
    ImGui::InvisibleButton("##turn", screen);
    drag();
  }
  for (std::size_t i = 0; !drafting && i < here.size(); ++i) {
    const protocol::CharacterListing& character = *here[i];
    if (i >= spots_.size() || spots_[i].shown < 0.5f || spots_[i].half < 1.0f) {
      continue;
    }
    const LoginSpot& spot = spots_[i];
    ImGui::SetCursorScreenPos({spot.top.x - spot.half, spot.top.y});
    ImGui::InvisibleButton(
        absl::StrCat("##figure-", character.id()).c_str(),
        {2.0f * spot.half, std::max(spot.foot.y - spot.top.y, Ui(40.0f))});
    if (character.id() == picked_) {
      twice = twice || (ImGui::IsItemHovered() &&
                        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
      drag();
      continue;
    }
    if (ImGui::IsItemClicked()) {
      Pick(character.id());
    }
    if (ImGui::IsItemHovered()) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      const float size = Ui(20.0f);
      const float wide =
          GetFonts()
              .text
              ->CalcTextSizeA(size, FLT_MAX, 0.0f, character.name().c_str())
              .x;
      looks::WriteOver(ImGui::GetWindowDrawList(), GetFonts().text, size,
                       {spot.top.x - wide / 2.0f, spot.top.y - 1.5f * size},
                       kChalk, character.name());
    }
  }
  ImGui::End();
  ImGui::PopStyleVar();
  return twice;
}

bool LoginScreen::BuildDeletion(const protocol::CharacterListing& character) {
  Line(GetFonts().text, kText, kChalk,
       absl::Substitute(Tr("Delete $0 for good?"), character.name()));
  Space(14.0f);
  const float half = (WidthLeft() - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
  const bool deletes =
      GameButton("Delete", half, false, true, ImGuiButtonFlags_EnableNav);
  ImGui::SameLine();
  if (GameButton("Keep", half, true, true, ImGuiButtonFlags_EnableNav)) {
    deleting_ = false;
  }
  return deletes;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildCharacters() {
  if (!world_) {
    return std::nullopt;
  }
  const std::string world = world_->name();
  const std::vector<const protocol::CharacterListing*> here = Here();
  if (here.empty()) {
    StartCreating();
    return std::nullopt;
  }
  const auto found = std::ranges::find_if(
      here, [&](const auto* c) { return c->id() == picked_; });
  const auto at = found != here.end() ? found - here.begin() : 0;
  const auto last = static_cast<std::ptrdiff_t>(here.size()) - 1;
  Pick(here[static_cast<std::size_t>(
                std::clamp<std::ptrdiff_t>(at + ArrowPressed(), 0, last))]
           ->id());
  const bool twice = BuildStage(here);

  ImDrawList* draw = ImGui::GetWindowDrawList();
  const protocol::CharacterListing* character = here.front();
  for (const protocol::CharacterListing* each : here) {
    const bool picked = each->id() == picked_;
    const ImVec2 from = ImGui::GetCursorScreenPos();
    const ImVec2 size{WidthLeft(), Ui(picked ? (Tight() ? 66.0f : 90.0f)
                                             : (Tight() ? 36.0f : 42.0f))};
    const looks::PageRow row = looks::Row(
        absl::StrCat("##character-", each->id()).c_str(), from, size, picked);
    if (row.clicked) {
      Pick(each->id());
    }
    if (picked) {
      character = each;
      const float name = Ui(Tight() ? 34.0f : 46.0f);
      looks::Say(draw, GetFonts().title, name, from, kChalk, each->name());
      looks::Say(draw, GetFonts().text, Ui(kSmall),
                 {from.x, from.y + 1.18f * name}, kLink,
                 // Translators: $0 is their level, and $1 the land they're in.
                 absl::Substitute(Tr("Level $0, $1"), each->level(),
                                  LandName(each->land())));
    } else {
      looks::Say(draw, GetFonts().text, Ui(kText),
                 {from.x, from.y + 0.5f * size.y - Ui(0.62f * kText)},
                 row.hovered ? kChalk : kLink, each->name());
    }
    ImGui::SetCursorScreenPos(from);
    ImGui::Dummy(size);
  }
  Space(22.0f);
  bool enter = false;
  bool deletes = false;
  if (deleting_) {
    deletes = BuildDeletion(*character);
  } else {
    // Translators: $0 is a world.
    enter = MainButton("##enter",
                       Busy() ? Tr("Connecting…")
                              : absl::Substitute(Tr("Enter $0"), world),
                       !connecting_) ||
            twice || EnterPressed();
  }
  BuildError(About::kForm, 14.0f);
  Links links;
  const bool create = links.Add("##new", Tr("New character"));
  if (Entries().size() > 1 && links.Add("##worlds", Tr("Change world"))) {
    GoTo(Step::kWorlds);
    return std::nullopt;
  }
  if (links.Add("##delete", Tr("Delete"))) {
    deleting_ = !deleting_;
  }
  if (links.Add("##log-out", Tr("Log out"))) {
    LogOut();
    return std::nullopt;
  }
  if (create) {
    if (static_cast<int>(here.size()) < kCharactersPerWorld) {
      StartCreating();
      return std::nullopt;
    }
    ShowError(absl::Substitute(Tr("$0 is the most a world has room for."),
                               kCharactersPerWorld));
  }
  protocol::LoginRequest request = WithSession();
  if (enter) {
    request.set_enter(true);
    request.set_character(character->id());
  } else if (deletes) {
    request.set_delete_character(true);
    request.set_character(character->id());
    deleting_ = false;
  } else {
    // Back from the world, where the character went on.
    return ImGui::IsWindowAppearing() ? std::optional(request) : std::nullopt;
  }
  error_.clear();
  return request;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildCreate() {
  if (!world_) {
    return std::nullopt;
  }
  const std::string world = world_->name();
  BuildStage(Here());
  if (!Tight()) {
    Heading(Tr("New character"));
  }
  const bool refocus = refocus_ && !connecting_ && !TouchScreen();
  refocus_ = refocus_ && connecting_;
  if (refocus) {
    ImGui::SetKeyboardFocusHere();
  }
  const bool named = Field("##new-name", Tr("Their name"), new_name_,
                           !error_.empty() && about_ == About::kUsername);
  BuildError(About::kUsername, 18.0f);
  if (const figures::Preset* preset = Presets(figures_, looks_)) {
    Take(*preset);
  }
  Space(12.0f);
  uint32_t build = looks_.build();
  uint32_t skin = looks_.skin();
  uint32_t hair = looks_.hair();
  uint32_t hair_color = looks_.hair_color();
  uint32_t shirt = looks_.shirt();
  Stepper("Build", NamesOf(rig_.builds()), &build);
  Swatches("Skin", figures_.skins(), &skin, true);
  Stepper("Hair", NamesOf(figures_.hairs()), &hair);
  Swatches("Hair color", figures_.hair_colors(), &hair_color);
  Swatches("Shirt", Shirts(), &shirt);
  looks_.set_build(build);
  looks_.set_skin(skin);
  looks_.set_hair(hair);
  looks_.set_hair_color(hair_color);
  looks_.set_shirt(shirt);
  Space(18.0f);
  const bool create =
      MainButton("##create", Busy() ? Tr("Connecting…") : Tr("Create"),
                 !connecting_) ||
      named;
  BuildError(About::kForm, 14.0f);
  const bool alone = Here().empty();
  Links links;
  if (links.Add("##random", Tr("Random"))) {
    PickAnyLooks();
  }
  if (alone && Entries().size() > 1 &&
      links.Add("##worlds", Tr("Change world"))) {
    GoTo(Step::kWorlds);
    return std::nullopt;
  }
  if (links.Add("##back", alone ? Tr("Log out") : Tr("Back"))) {
    if (alone) {
      LogOut();
    } else {
      GoTo(Step::kCharacters);
    }
    return std::nullopt;
  }
  if (!create) {
    return std::nullopt;
  }
  if (new_name_[0] == '\0') {
    refocus_ = true;
    return std::nullopt;
  }
  protocol::LoginRequest request = WithSession();
  request.set_create_character(true);
  request.set_world(world);
  request.set_name(new_name_.data());
  *request.mutable_looks() = looks_;
  error_.clear();
  return request;
}

void LoginScreen::StartCreating() {
  GoTo(Step::kCreate);
  new_name_.fill('\0');
  if (figures_.presets().empty()) {
    PickAnyLooks();
    return;
  }
  Take(figures_.presets(GetRandomValue(0, figures_.presets_size() - 1)));
}

void LoginScreen::Take(const figures::Preset& preset) {
  looks_.set_build(preset.build());
  looks_.set_skin(preset.skin());
  looks_.set_hair_color(preset.hair_color());
  looks_.set_hair(preset.hair());
  looks_.set_shirt(preset.shirt());
}

void LoginScreen::PickAnyLooks() {
  const auto any = [](int count) {
    return count > 0 ? static_cast<uint32_t>(GetRandomValue(0, count - 1)) : 0u;
  };
  looks_.set_build(any(rig_.builds_size()));
  looks_.set_skin(any(figures_.skins_size()));
  looks_.set_hair_color(any(figures_.hair_colors_size()));
  looks_.set_hair(any(figures_.hairs_size()));
  looks_.set_shirt(any(kShirtColors));
}

protocol::CharacterListing LoginScreen::Draft() const {
  protocol::CharacterListing draft;
  draft.set_name(new_name_.data());
  draft.set_level(1);
  draft.set_fresh(true);
  *draft.mutable_looks() = looks_;
  return draft;
}

LoginView LoginScreen::View() const {
  LoginView view;
  view.close =
      lost_.empty() && (step_ == Step::kCharacters || step_ == Step::kCreate);
  for (const protocol::CharacterListing* character : Here()) {
    view.characters.push_back(FigureOf(*character, items_, figures_));
  }
  view.picked = picked_;
  if (step_ == Step::kCreate) {
    view.draft = FigureOf(Draft(), items_, figures_);
  }
  view.turn = turn_;
  return view;
}

}  // namespace nanommo
