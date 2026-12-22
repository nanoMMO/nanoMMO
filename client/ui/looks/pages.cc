#include "client/ui/looks/pages.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/ui/looks/carve.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/press.h"
#include "client/ui/looks/woodcut.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr uint32_t kMostCuts = 12;

ImVec2 Middle(ImVec2 min, ImVec2 max) {
  return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
}

// Rays from behind the skull, over a hill.
void CutHeadpiece(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const float wide = max.x - min.x;
  const float tall = max.y - min.y;
  Fill(draw, Knifed(Rect(min, max), 940, Ui(14.0f), Ui(1.6f)), kInk);
  const float edge = Ui(6.0f);
  const auto at = [&](float x, float y) {
    return ImVec2{min.x + x * wide, min.y + y * tall};
  };
  const ImVec2 sun = at(0.74f, 0.62f);
  constexpr int kRays = 34;
  for (int i = 0; i < kRays; ++i) {
    const auto k = static_cast<uint32_t>(950 + i * 3);
    const float turn = -3.25f + 3.36f *
                                    (static_cast<float>(i) + 0.4f * Chance(k)) /
                                    static_cast<float>(kRays);
    const ImVec2 way{std::cos(turn), std::sin(turn)};
    // As far as the picture's edge.
    float reach = tall * (0.9f + 3.4f * Chance(k + 2u));
    reach = std::min(reach, (sun.y - min.y - edge) / std::max(-way.y, 0.001f));
    reach = std::min(reach, way.x > 0.0f ? (max.x - edge - sun.x) / way.x
                                         : (sun.x - min.x - edge) /
                                               std::max(-way.x, 0.001f));
    const float from = tall * (0.5f + 0.12f * Chance(k + 1u));
    if (reach > from + Ui(6.0f)) {
      Stroke(draw,
             Between({sun.x + way.x * from, sun.y + way.y * from},
                     {sun.x + way.x * reach, sun.y + way.y * reach}),
             Swelling(Ui(3.6f)), i % 5 == 2 ? kOchre : kBone);
    }
  }
  const float low = max.y - edge;
  const Path hill = {{min.x + edge, at(0.0f, 0.86f).y},
                     at(0.12f, 0.79f),
                     at(0.3f, 0.86f),
                     at(0.5f, 0.9f),
                     at(0.68f, 0.84f),
                     at(0.86f, 0.87f),
                     {max.x - edge, at(0.0f, 0.8f).y},
                     {max.x - edge, low},
                     {min.x + edge, low}};
  Fill(draw, hill, kInk);
  Stroke(draw, {hill[0], hill[1], hill[2], hill[3], hill[4], hill[5], hill[6]},
         Swelling(Ui(2.6f)), kBone);
  Hatch(draw, hill, 1.35f, Ui(8.0f), Ui(14.0f), Ui(3.0f), 962, kBone);
  DrawSilhouette(draw, IconNamed("skull"), {sun.x, sun.y - tall * 0.06f},
                 tall * 0.74f, kInk, Ui(4.0f), 0.1f);
  DrawIcon(draw, IconNamed("skull"), {sun.x, sun.y - tall * 0.06f},
           tall * 0.74f, OnInk(8.0f), 0.1f);
}

}  // namespace

void DrawPlace(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge,
               bool empty) {
  if (Dark()) {
    draw->AddRectFilled(min, max, Faded(kPeat, empty ? 0.5f : 0.8f));
    if (edge != 0) {
      Hairline(draw, {min.x, max.y - Ui(3.0f)}, {max.x, max.y - Ui(3.0f)},
               edge == colors::kHealth ? kVermilion : kChalk, 3.0f);
    }
    return;
  }
  if (edge != 0) {
    const ImU32 color = edge == colors::kGood     ? kGreen
                        : edge == colors::kHealth ? kRed
                                                  : kOchre;
    Block(draw, {min.x + Ui(1.0f), min.y + Ui(1.0f)},
          {max.x - Ui(1.0f), max.y - Ui(1.0f)}, SeedAt(min),
          Mixed(kSheet, color, 0.75f));
  }
  if (empty) {
    const ImVec2 middle = Middle(min, max);
    Stroke(draw,
           Between({middle.x - Ui(5.0f), middle.y + Ui(1.0f)},
                   {middle.x + Ui(5.0f), middle.y - Ui(1.0f)}, 4),
           Swelling(Ui(2.4f)), Faded(kInk, 0.45f));
  }
}

ImTextureID PrintItem(const Texture2D& preview, bool moves) {
  if (Dark()) {
    return static_cast<ImTextureID>(preview.id);
  }
  return Printed(preview,
                 {.tint = 1.0f, .line = 0.016f, .gap = 0.07f, .margin = 0.045f},
                 moves ? 1 : kKeptPrint);
}

void DrawItem(ImDrawList* draw, ImVec2 min, ImVec2 max,
              const Texture2D& preview, float alpha) {
  draw->AddImage(PrintItem(preview), min, max, {0.0f, 1.0f}, {1.0f, 0.0f},
                 Faded(IM_COL32_WHITE, alpha));
}

void DrawWanting(ImDrawList* draw, ImVec2 min, ImVec2 max,
                 std::string_view icon) {
  if (Dark()) {
    constexpr ImU32 kFaintest = IM_COL32(82, 76, 70, 255);
    Carved(draw, icon, Middle(min, max), (max.x - min.x) * 0.6f,
           {.body = kFaintest, .other = kFaintest, .cut = kPeat});
    return;
  }
  const ImU32 faint = Mixed(kSheet, kInk, 0.2f);
  Carved(draw, icon, Middle(min, max), (max.x - min.x) * 0.66f,
         {.body = faint, .other = faint, .cut = kSheet});
}

void DrawCount(ImDrawList* draw, ImVec2 max, uint32_t count) {
  if (Dark()) {
    ImFont* bold = GetFonts().bold;
    const std::string many = absl::StrCat(count);
    const ImVec2 wide = Extent(bold, Ui(14.0f), many);
    WriteOver(draw, bold, Ui(14.0f),
              {max.x - wide.x - Ui(4.0f), max.y - wide.y - Ui(2.0f)}, kChalk,
              many);
    return;
  }
  ImFont* font = GetFonts().bold;
  const float size = Ui(16.0f);
  const std::string text = absl::StrCat(count);
  const ImVec2 extent = Extent(font, size, text);
  WriteCut(draw, font, size, {max.x - extent.x - Ui(3.0f), max.y - extent.y},
           kInk, kSheet, Ui(2.4f), text);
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
  Stamped(draw, centre, StampKey("gold", 942, kOchre, coin), [&](ImVec2 to) {
    DrawSilhouette(draw, IconNamed("coin"), to, coin, kInk, Ui(1.0f));
    DrawIcon(draw, IconNamed("coin"), to, coin,
             Dark() ? IconInks{.body = kInk, .other = kSheet, .cut = kSheet}
                    : IconInks{.body = kOchre, .other = kSheet, .cut = kInk});
  });
  Write(draw, font, size, {left + coin + gap, middle - extent.y / 2.0f}, kInk,
        text);
}

void DrawHeadpiece(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  if (Dark()) {
    return;
  }
  const ImVec2 size{max.x - min.x, max.y - min.y};
  Stamped(draw, min, StampKey("headpiece", 940, kInk, size.x, size.y),
          [&](ImVec2 at) {
            CutHeadpiece(draw, at, {at.x + size.x, at.y + size.y});
          });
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

float DrawStory(ImDrawList* draw, ImVec2 at, float width,
                const std::string& text) {
  if (text.empty()) {
    return 0.0f;
  }
  const Fonts& fonts = GetFonts();
  unsigned int code = 0;
  const char* words = text.c_str();
  const char* end = words + text.size();
  words += ImTextCharFromUtf8(&code, words, end);
  const std::string first(text.c_str(), words);
  const float line = std::round(Ui(29.0f));
  // Two lines are beside it.
  const float side = 2.0f * line - Ui(2.0f);
  const ImVec2 far{at.x + side, at.y + side};
  const bool dark = Dark();
  const ImU32 words_ink = dark ? kChalk : kInk;
  {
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
    WriteCut(
        draw, fonts.title, tall,
        {(at.x + far.x - letter.x) / 2.0f, (at.y + far.y - letter.y) / 2.0f},
        dark ? kInk : kBone, block, Ui(3.4f), first);
  }
  ImFont* font = fonts.read;
  const float size = std::round(Ui(20.0f));
  float y = at.y - Ui(1.0f);
  while (words < end) {
    const float x = y + line * 0.4f < far.y ? far.x + Ui(8.0f) : at.x;
    const char* stop =
        font->CalcWordWrapPosition(size, words, end, at.x + width - x);
    stop = std::max(stop, words + 1);
    Write(draw, font, size, {x, y}, words_ink, std::string(words, stop));
    words = stop;
    while (words < end && (*words == ' ' || *words == '\n')) {
      ++words;
    }
    y += line;
  }
  return std::max(y, far.y) - at.y;
}

void DrawRowKey(ImDrawList* draw, ImVec2 right_middle, const std::string& key) {
  if (Dark()) {
    ImFont* bold = GetFonts().bold;
    const ImVec2 wide = Extent(bold, Ui(17.0f), key);
    Write(draw, bold, Ui(17.0f),
          {right_middle.x - wide.x, right_middle.y - wide.y / 2.0f}, kAsh, key);
    return;
  }
  ImFont* font = GetFonts().bold;
  const float size = Ui(17.0f);
  const ImVec2 extent = Extent(font, size, key);
  const float wide = std::max(extent.x + Ui(12.0f), extent.y);
  const ImVec2 min{right_middle.x - wide, right_middle.y - extent.y / 2.0f};
  Block(draw, min, {right_middle.x, min.y + extent.y}, SeedAt(min));
  Write(draw, font, size, {min.x + (wide - extent.x) / 2.0f, min.y}, kBone,
        key);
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
