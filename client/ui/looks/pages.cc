#include "client/ui/looks/pages.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/ui/control.h"
#include "client/ui/item_previews.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/palette.h"
#include "client/ui/looks/parts.h"
#include "client/ui/looks/slab.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"

namespace nanommo::looks {

namespace {

// Of the name of an option, and of the mark before it.
constexpr float kOption = 19.0f;
constexpr float kOptionNick = 16.0f;

void CutCoin(ImDrawList* draw, ImVec2 centre, float side) {
  const OnSheet drawn(draw);
  Stamped(draw, centre, StampKey("gold", 942, kOchre, side), [&](ImVec2 to) {
    DrawSilhouette(draw, IconNamed("coin"), to, side, kInk, Ui(1.0f));
    DrawIcon(draw, IconNamed("coin"), to, side,
             {.body = kOchre, .other = kSheet, .cut = kInk});
  });
}

float StoryLine() { return std::round(Ui(29.0f)); }
float StorySide() { return 2.0f * StoryLine() - Ui(2.0f); }
float StorySize() { return std::round(Ui(24.0f)); }

/// Bytes of the first letter.
size_t FirstLetter(const std::string& text) {
  unsigned int code = 0;
  return static_cast<size_t>(
      ImTextCharFromUtf8(&code, text.c_str(), text.c_str() + text.size()));
}

/// Calls line(offset, text) for each line beside and under the drop cap.
/// Returns the height.
template <typename Line>
float LayStory(float width, const std::string& text, Line line) {
  if (text.empty()) {
    return 0.0f;
  }
  const float tall = StoryLine();
  const float side = StorySide();
  const char* words = text.c_str() + FirstLetter(text);
  const char* end = text.c_str() + text.size();
  float y = -Ui(1.0f);
  while (words < end) {
    const float x = y + tall * 0.4f < side ? side + Ui(8.0f) : 0.0f;
    const char* stop = GetFonts().speech->CalcWordWrapPosition(
        StorySize(), words, end, width - x);
    stop = std::max(stop, words + 1);
    line(ImVec2{x, y}, std::string(words, stop));
    words = stop;
    while (words < end && (*words == ' ' || *words == '\n')) {
      ++words;
    }
    y += tall;
  }
  return std::max(y, side);
}

}  // namespace

void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty) {
  const uint32_t seed = SeedAt(min);
  if (edge != 0) {
    const AsDrawn drawn(draw);
    const float out = Ui(2.0f);
    Block(draw, {min.x - out, min.y - out}, {max.x + out, max.y + out},
          seed + 1u,
          edge == colors::kGood     ? kGreen
          : edge == colors::kHealth ? kVermilion
                                    : kOchre);
  }
  // Light where something lies.
  Hollow(draw, min, max, seed, empty ? kEmptyLight : 1.0f);
}

void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
              float alpha, uint32_t count) {
  const std::optional<Texture2D> print = ItemPreviews::Of(item);
  if (!print) {
    return;
  }
  const float share = count > 1 ? 0.84f : 1.0f;
  const ImVec2 far{min.x + share * (max.x - min.x),
                   min.y + share * (max.y - min.y)};
  draw->AddImage(static_cast<ImTextureID>(print->id), min, far, {0.0f, 1.0f},
                 {1.0f, 0.0f}, Faded(IM_COL32_WHITE, alpha));
  if (count > 1) {
    ImFont* font = GetFonts().bold;
    const float size = std::max(Ui(15.0f), (max.y - min.y) * 0.24f);
    const std::string text = absl::StrCat(count);
    const ImVec2 extent = Extent(font, size, text);
    WriteOver(draw, font, size, {max.x - extent.x - Ui(4.0f), max.y - extent.y},
              Faded(kChalk, alpha), text);
  }
}

void DrawItemTile(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
                  uint32_t count) {
  DrawPlace(draw, min, max, 0, false);
  DrawItem(draw, min, max, item, 1.0f, count);
}

void DrawBetter(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const float side = 0.26f * (max.x - min.x);
  const ImVec2 at{max.x - 0.75f * side, min.y + 0.85f * side};
  const auto arrow = [&](float half, ImU32 color) {
    draw->AddTriangleFilled({at.x, at.y - half}, {at.x + half, at.y + half},
                            {at.x - half, at.y + 0.9f * half}, color);
  };
  arrow(0.5f * side + Ui(2.5f), kSoot);
  arrow(0.5f * side, Readable(kHealed));
}

void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max, items::Slot slot) {
  if (const std::optional<Texture2D> print = ItemPreviews::Of(slot)) {
    draw->AddImage(static_cast<ImTextureID>(print->id), min, max, {0.0f, 1.0f},
                   {1.0f, 0.0f}, Faded(IM_COL32_WHITE, 0.2f));
  }
}

void DrawCoin() {
  const float side = Ui(24.0f);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::Dummy({side, ImGui::GetTextLineHeight()});
  CutCoin(ImGui::GetWindowDrawList(),
          {std::round(at.x + side / 2.0f),
           std::round(at.y + ImGui::GetTextLineHeight() / 2.0f)},
          side);
  ImGui::SameLine(0.0f, Ui(7.0f));
}

void DrawGold(ImDrawList* draw, ImVec2 at, float wide, float tall,
              uint64_t gold) {
  ImFont* font = GetFonts().bold;
  const float size = Ui(20.0f);
  const float coin = Ui(26.0f);
  const float gap = Ui(6.0f);
  const std::string text = absl::StrCat(gold);
  const ImVec2 extent = Extent(font, size, text);
  const float left = at.x + (wide - coin - gap - extent.x) / 2.0f;
  const float middle = at.y + tall / 2.0f;
  const ImVec2 centre{std::round(left + coin / 2.0f), std::round(middle)};
  CutCoin(draw, centre, coin);
  Write(draw, font, size, {left + coin + gap, middle - extent.y / 2.0f}, kChalk,
        text);
}

float StoryHeight(float width, const std::string& text) {
  return LayStory(width, text, [](ImVec2, const std::string&) {});
}

float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text) {
  if (text.empty()) {
    return 0.0f;
  }
  TellTalk(text);
  const Fonts& fonts = GetFonts();
  const float side = StorySide();
  const std::string first(text, 0, FirstLetter(text));
  DrawMainBlock(draw, at, {at.x + side, at.y + side}, 910, false);
  const float tall = Ui(60.0f);
  const ImVec2 letter = Extent(fonts.title, tall, first);
  Write(draw, fonts.title, tall,
        {at.x + (side - letter.x) / 2.0f, at.y + (side - letter.y) / 2.0f},
        kChalk, first);
  return LayStory(width, text, [&](ImVec2 by, const std::string& line) {
    Write(draw, fonts.speech, StorySize(), {at.x + by.x, at.y + by.y}, kChalk,
          line);
  });
}

float OptionWidth(const char* name) {
  const float size = Ui(kOption);
  return Ui(kOptionNick + 4.0f) +
         std::max(Extent(GetFonts().bold, size, name).x,
                  Extent(GetFonts().text, size, name).x);
}

bool DrawOption(const char* name, bool picked) {
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float tall = Ui(28.0f);
  const bool clicked = Control(name, {OptionWidth(name), tall});
  const bool lit = ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (picked) {
    DrawNick(draw, {at.x + Ui(2.0f), at.y + tall / 2.0f}, tall * 0.7f);
  }
  Say(draw, picked ? GetFonts().bold : GetFonts().text, Ui(kOption),
      {at.x + Ui(kOptionNick), at.y + Ui(3.0f)}, picked || lit ? kChalk : kAsh,
      name);
  return clicked;
}

}  // namespace nanommo::looks
