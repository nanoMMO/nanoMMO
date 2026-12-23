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

#include "client/figures/item_previews.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/parts.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr uint32_t kMostCuts = 12;

ImVec2 Middle(ImVec2 min, ImVec2 max) {
  return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
}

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
float StorySize() { return std::round(Ui(20.0f)); }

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
    const char* stop = GetFonts().text->CalcWordWrapPosition(StorySize(), words,
                                                             end, width - x);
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
  const ImU32 color = edge == colors::kGood     ? kGreen
                      : edge == colors::kHealth ? kRed
                                                : kOchre;
  if (!Dark()) {
    if (edge != 0) {
      Block(draw, {min.x + Ui(1.0f), min.y + Ui(1.0f)},
            {max.x - Ui(1.0f), max.y - Ui(1.0f)}, seed,
            Mixed(kSheet, color, 0.75f));
    }
    return;
  }
  const OnSheet sheet(draw);
  if (edge != 0) {
    const float out = Ui(3.0f);
    Block(draw, {min.x - out, min.y - out}, {max.x + out, max.y + out},
          seed + 1u, color);
  }
  Block(draw, min, max, seed, empty ? kPeat : kSheet);
}

void DrawNothing(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const ImVec2 middle = Middle(min, max);
  Stroke(draw,
         Between({middle.x - Ui(5.0f), middle.y + Ui(1.0f)},
                 {middle.x + Ui(5.0f), middle.y - Ui(1.0f)}, 4),
         Swelling(Ui(2.4f)), Faded(kInk, 0.45f));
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
  const OnSheet sheet(draw);
  draw->AddImage(static_cast<ImTextureID>(print->id), min, far, {0.0f, 1.0f},
                 {1.0f, 0.0f}, Faded(IM_COL32_WHITE, alpha));
  if (count > 1) {
    ImFont* font = GetFonts().bold;
    const float size = std::max(Ui(15.0f), (max.y - min.y) * 0.24f);
    const std::string text = absl::StrCat(count);
    const ImVec2 extent = Extent(font, size, text);
    WriteCut(draw, font, size,
             {max.x - extent.x - Ui(3.0f), max.y - extent.y + Ui(1.0f)},
             Faded(kInk, alpha), Faded(kSheet, alpha), Ui(2.4f), text);
  }
}

void DrawItemTile(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t item,
                  uint32_t count) {
  DrawPlace(draw, min, max, 0, false);
  DrawItem(draw, min, max, item, 1.0f, count);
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
  Write(draw, font, size, {left + coin + gap, middle - extent.y / 2.0f}, kInk,
        text);
}

float DrawTally(ImDrawList* draw, ImVec2 at, uint32_t done, uint32_t wanted) {
  if (wanted > kMostCuts) {
    return 0.0f;
  }
  const float step = Ui(15.0f);
  Stamped(draw, at,
          StampKey("tally", 941, kInk, static_cast<float>(done),
                   static_cast<float>(wanted)),
          [&](ImVec2 to) {
            for (uint32_t i = 0; i < wanted; ++i) {
              const float x = to.x + Ui(6.0f) + step * static_cast<float>(i);
              const ImVec2 up{x + Ui(3.0f), to.y};
              const ImVec2 down{x, to.y + Ui(26.0f)};
              Stroke(draw, Between(up, down), Swelling(Ui(8.0f)), kInk);
              if (i >= done) {
                Stroke(draw,
                       Between({up.x, up.y + Ui(3.0f)},
                               {down.x, down.y - Ui(3.0f)}),
                       Swelling(Ui(4.4f)), kSheet);
              }
            }
          });
  return step * static_cast<float>(wanted) + Ui(8.0f);
}

float StoryHeight(float width, const std::string& text) {
  return LayStory(width, text, [](ImVec2, const std::string&) {});
}

float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text) {
  if (text.empty()) {
    return 0.0f;
  }
  const Fonts& fonts = GetFonts();
  const float side = StorySide();
  const bool dark = Dark();
  const ImU32 words_ink = dark ? kChalk : kInk;
  {
    const std::string first(text, 0, FirstLetter(text));
    const OnSheet sheet(draw);
    const ImU32 block = dark ? kBone : kInk;
    const ImU32 other = dark ? kInk : kSheet;
    Stamped(draw, at, StampKey("letter", 910, block, side), [&](ImVec2 to) {
      const Path cut = Knifed(Rect(to, {to.x + side, to.y + side}), 910,
                              Ui(14.0f), Ui(1.6f));
      Fill(draw, cut, block);
      Hatch(draw, cut, 0.8f, Ui(6.0f), Ui(15.0f), Ui(2.4f), 911, other);
    });
    const float tall = Ui(60.0f);
    const ImVec2 letter = Extent(fonts.title, tall, first);
    WriteCut(draw, fonts.title, tall,
             {at.x + (side - letter.x) / 2.0f, at.y + (side - letter.y) / 2.0f},
             dark ? kInk : kBone, block, Ui(3.4f), first);
  }
  return LayStory(width, text, [&](ImVec2 by, const std::string& line) {
    Write(draw, fonts.text, StorySize(), {at.x + by.x, at.y + by.y}, words_ink,
          line);
  });
}

bool DrawOption(const char* name, bool picked) {
  const float size = Ui(19.0f);
  const float nick = Ui(16.0f);
  const float wide = std::max(Extent(GetFonts().bold, size, name).x,
                              Extent(GetFonts().text, size, name).x);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float tall = Ui(28.0f);
  const bool clicked =
      ImGui::InvisibleButton(name, {wide + nick + Ui(4.0f), tall});
  const bool lit = ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (picked) {
    DrawNick(draw, {at.x + Ui(2.0f), at.y + tall / 2.0f}, tall * 0.7f);
  }
  Say(draw, picked ? GetFonts().bold : GetFonts().text, size,
      {at.x + nick, at.y + Ui(3.0f)}, picked || lit ? kChalk : kAsh, name);
  return clicked;
}

}  // namespace nanommo::looks
