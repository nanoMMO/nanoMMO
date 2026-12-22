#include "client/ui/looks/woodcut.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"

#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

std::vector<Ground>& Grounds() {
  static absl::NoDestructor<std::vector<Ground>> grounds;
  return *grounds;
}

// The same for each frame, and another for each size of block.
uint32_t SeedOf(ImVec2 min, ImVec2 max) {
  return static_cast<uint32_t>(std::lround(max.x - min.x)) * 31u +
         static_cast<uint32_t>(std::lround(max.y - min.y));
}

ImU32 Shown(ImU32 color) { return InkFor(color, GroundNow()); }

bool Clear(ImU32 color) { return (color & IM_COL32_A_MASK) == 0; }

// The name's large, over a dark that's flat to its edges.
void DrawPane(ImDrawList* draw, const PanelFace& face, Ground ground) {
  if (face.alpha > 0.5f) {
    draw->AddRectFilled(face.min, face.max,
                        Faded(kSoot, std::min(1.02f * face.alpha, 1.0f)));
  }
  if (!face.title.empty()) {
    const Fonts& fonts = GetFonts();
    if (ground == Ground::kPaper) {
      const float inset = ImGui::GetStyle().WindowPadding.x;
      Write(draw, fonts.title, Ui(32.0f),
            {face.min.x + inset, face.min.y + Ui(16.0f)}, kChalk, face.title);
    } else if (face.alpha > 0.5f || face.alpha <= 0.0f) {
      WriteOver(draw, fonts.bold, Ui(15.0f),
                {face.min.x + ImGui::GetStyle().WindowPadding.x,
                 face.min.y + Ui(8.0f)},
                kAsh, face.title);
    }
  }
  if (face.resizes && face.alpha > 0.5f) {
    const float reach = Ui(12.0f);
    const float inset = Ui(5.0f);
    draw->AddLine({face.max.x - inset - reach, face.max.y - inset},
                  {face.max.x - inset, face.max.y - inset - reach}, kDust,
                  std::max(1.0f, Ui(1.4f)));
  }
}

ButtonFace DrawPlainButton(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                           bool hovered, bool held, bool enabled) {
  const ButtonFace face{.min = min,
                        .max = max,
                        .ink = !enabled ? kDust
                               : lit    ? kSoot
                                        : kChalk};
  if (lit && enabled) {
    draw->AddRectFilled(min, max,
                        held      ? kAsh
                        : hovered ? IM_COL32(255, 255, 255, 255)
                                  : kChalk);
    return face;
  }
  if (enabled && (hovered || held)) {
    draw->AddRectFilled(min, max, Faded(kDust, held ? 0.6f : 0.35f));
  }
  Hairline(draw, {min.x, max.y - Ui(1.0f)}, {max.x, max.y - Ui(1.0f)},
           enabled ? kAsh : Faded(kDust, 0.6f));
  return face;
}

void DrawPlainBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                  ImU32 color, const char* text) {
  const bool said = text != nullptr && text[0] != '\0';
  const float thick =
      said ? std::max(Ui(2.5f), 1.0f) : std::min(max.y - min.y, Ui(4.0f));
  Level(draw, {min.x, max.y - thick}, max, share, color);
  if (said) {
    ImFont* font = GetFonts().bold;
    const float size =
        std::floor(std::min(Ui(15.0f), max.y - min.y - thick - 1.0f));
    const float up = Extent(font, size, text).y;
    Write(draw, font, size, {min.x, max.y - thick - up - Ui(1.0f)}, kChalk,
          text);
  }
}

// Its name's block goes over the sheet's corner, and runs out in cuts.
void DrawName(ImDrawList* draw, ImVec2 corner, const std::string& title) {
  ImFont* font = GetFonts().title;
  const float size = Ui(30.0f);
  const ImVec2 extent = Extent(font, size, title);
  const ImVec2 min{corner.x - Ui(12.0f), corner.y - Ui(12.0f)};
  const ImVec2 max{min.x + extent.x + Ui(34.0f), min.y + Ui(44.0f)};
  Block(draw, min, max, 804, kInk, -0.012f);
  const float row = Ui(6.3f);
  uint32_t k = 805;
  for (float y = min.y + row; y < max.y - row * 0.5f; y += row, ++k) {
    const float reach = Ui(8.0f + 26.0f * Chance(k));
    Stamped(draw, {max.x, y}, StampKey("name's cut", k, kInk, reach),
            [&](ImVec2 at) {
              Wedge(draw, {at.x - Ui(3.0f), at.y},
                    {at.x + reach, at.y - Ui(1.0f)}, 0.9f * row, kInk);
            });
  }
  Write(draw, font, size,
        {min.x + Ui(17.0f), (min.y + max.y - extent.y) / 2.0f}, kBone, title);
}

}  // namespace

Ground GroundNow() {
  return Grounds().empty() ? Ground::kInk : Grounds().back();
}

void EnterGround(Ground ground) {
  Grounds().push_back(ground);
  Dress(ImGui::GetStyle(), ground);
}

void LeaveGround() {
  if (!Grounds().empty()) {
    Grounds().pop_back();
  }
  Dress(ImGui::GetStyle(), GroundNow());
}

void DrawGround(ImDrawList* draw, const PanelFace& face, Ground ground) {
  if (Modern()) {
    DrawPane(draw, face, ground);
    return;
  }
  const ImVec2 min = face.min;
  const ImVec2 max = face.max;
  if (ground == Ground::kPaper) {
    Paper(draw, min, max, 800);
    if (!face.title.empty()) {
      DrawName(draw, min, face.title);
    }
  } else {
    if (face.alpha > 0.5f) {
      Block(draw, min, max, 810, Faded(kInk, face.alpha));
    }
    if (!face.title.empty() && (face.alpha > 0.5f || face.alpha <= 0.0f)) {
      Ribbon(draw, GetFonts().bold, Ui(18.0f),
             {min.x + Ui(6.0f), min.y + Ui(5.0f)}, face.title, 811, kOchre);
    }
  }
  if (face.resizes && (ground == Ground::kPaper || face.alpha > 0.5f)) {
    const ImU32 color = ground == Ground::kPaper ? kInk : kWaiting;
    Stamped(draw, max, StampKey("grip", 812, color), [&](ImVec2 at) {
      for (int cut = 1; cut <= 3; ++cut) {
        const float reach = Ui(5.0f) * static_cast<float>(cut) + Ui(2.0f);
        const float inset = Ui(6.0f);
        Stroke(draw,
               Between({at.x - inset - reach, at.y - inset},
                       {at.x - inset, at.y - inset - reach}),
               Swelling(Ui(2.4f)), color);
      }
    });
  }
}

void DrawCross(ImDrawList* draw, ImVec2 middle, float arm, bool hovered,
               bool shown) {
  if (Modern()) {
    if (shown) {
      const float out = arm * 1.35f;
      const ImU32 ink = hovered ? kVermilion : kAsh;
      const float wide = std::max(1.0f, Ui(1.6f));
      draw->AddLine({middle.x - out, middle.y - out},
                    {middle.x + out, middle.y + out}, ink, wide);
      draw->AddLine({middle.x + out, middle.y - out},
                    {middle.x - out, middle.y + out}, ink, wide);
    }
    return;
  }
  if (!shown) {
    return;
  }
  const ImU32 color = hovered                         ? kRed
                      : GroundNow() == Ground::kPaper ? kInk
                                                      : kWaiting;
  const float reach = arm * 1.5f;
  Stamped(draw, middle, StampKey("cross", 813, color, reach), [&](ImVec2 at) {
    Stroke(draw,
           Between({at.x - reach, at.y - reach}, {at.x + reach, at.y + reach}),
           Swelling(Ui(5.0f)), color);
    Stroke(draw,
           Between({at.x + reach, at.y - reach * 0.9f},
                   {at.x - reach, at.y + reach}),
           Swelling(Ui(4.2f)), color);
  });
}

ButtonFace DrawCutButton(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                         bool hovered, bool held, bool enabled) {
  if (Modern()) {
    return DrawPlainButton(draw, min, max, lit, hovered, held, enabled);
  }
  const float depth = Ui(3.0f);
  const float sunk = held ? depth * 0.7f : 0.0f;
  const ButtonFace face{.min = {min.x, min.y + sunk},
                        .max = {max.x, max.y - depth + sunk},
                        .ink = enabled ? (hovered && !lit ? kOchre : kBone)
                                       : IM_COL32(126, 106, 84, 255)};
  ImU32 block = lit ? (hovered ? Mixed(kRed, kOchre, 0.25f) : kRed) : kInk;
  if (!enabled) {
    block = GroundNow() == Ground::kPaper ? IM_COL32(206, 188, 150, 255)
                                          : IM_COL32(46, 37, 31, 255);
  }
  Block(draw, face.min, face.max, SeedOf(min, max), block);
  return face;
}

void DrawCutBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                ImU32 color, const char* text) {
  if (Modern()) {
    DrawPlainBar(draw, min, max, share, InkFor(color, Ground::kInk), text);
    return;
  }
  ImU32 full = InkFor(color, Ground::kInk);
  if (full == color && color != kRed && color != kOchre) {
    full = kRed;
  }
  Meter(draw, min, max, share, SeedOf(min, max), full);
  if (text == nullptr || text[0] == '\0') {
    return;
  }
  ImFont* font = GetFonts().bold;
  const float size = std::floor(std::min(Ui(17.0f), (max.y - min.y) * 0.95f));
  const ImVec2 extent = Extent(font, size, text);
  WriteCut(
      draw, font, size,
      {(min.x + max.x - extent.x) / 2.0f, (min.y + max.y - extent.y) / 2.0f},
      kBone, kInk, Ui(1.8f), text);
}

void DrawCutSlot(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 edge) {
  if (Modern()) {
    const bool lit = !Clear(edge);
    draw->AddRectFilled(min, max, Faded(kPeat, 0.85f));
    Hairline(draw, {min.x, max.y - Ui(lit ? 2.0f : 1.0f)},
             {max.x, max.y - Ui(lit ? 2.0f : 1.0f)},
             lit ? InkFor(edge, Ground::kInk) : Faded(kChalk, 0.24f),
             lit ? 2.0f : 1.0f);
    return;
  }
  const uint32_t seed = SeedOf(min, max);
  if (GroundNow() == Ground::kInk) {
    if (!Clear(edge)) {
      const float out = Ui(3.0f);
      Block(draw, {min.x - out, min.y - out}, {max.x + out, max.y + out},
            seed + 1u, InkFor(edge, Ground::kInk));
    }
    Block(draw, min, max, seed);
    return;
  }
  ImU32 patch = IM_COL32(206, 188, 150, 150);
  if (edge == colors::kGood) {
    patch = kGreen;
  } else if (edge == colors::kHealth) {
    patch = Mixed(kSheet, kRed, 0.6f);
  } else if (!Clear(edge)) {
    patch = Mixed(kSheet, kOchre, 0.75f);
  }
  Block(draw, min, max, seed, patch);
}

void DrawCutGlyph(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                  ImU32 color, float alpha) {
  if (Modern()) {
    if (icon[0] != '\0') {
      Glyph(draw, icon, {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f},
            (max.y - min.y) * 0.5f, Faded(InkFor(color, Ground::kInk), alpha));
    }
    return;
  }
  if (icon[0] == '\0') {
    return;
  }
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const float size = (max.y - min.y) * 0.56f;
  if (GroundNow() == Ground::kInk) {
    Glyph(draw, icon, middle, size, Faded(Shown(color), alpha));
    return;
  }
  ImFont* font = GetFonts().text;
  const ImVec2 extent = Extent(font, size, icon);
  const ImU32 tint =
      color == colors::kPaper || color == colors::kMuted ? kSheet : color;
  WriteCut(draw, font, size,
           {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f},
           Faded(tint, alpha), Faded(kInk, alpha), Ui(1.7f), icon);
}

void DrawCutWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit) {
  if (Modern()) {
    draw->AddRectFilled(min, max, Faded(kPeat, 0.9f));
    Hairline(draw, {min.x, max.y - Ui(1.5f)}, {max.x, max.y - Ui(1.5f)},
             Mixed(kDust, kChalk, lit), 1.5f);
    return;
  }
  const bool paper = GroundNow() == Ground::kPaper;
  const ImU32 field =
      paper ? IM_COL32(206, 188, 150, 255) : IM_COL32(46, 37, 31, 255);
  Block(draw, min, max, SeedOf(min, max), field);
  Rule(draw, min.x + Ui(2.0f), max.x - Ui(2.0f), max.y - Ui(1.5f), 820,
       Mixed(paper ? Shown(colors::kPaper) : kUncut, kRed, lit));
}

void DrawCutTab(ImDrawList* draw, ImVec2 min, ImVec2 max, const char* icon,
                const char* text, bool picked, bool hovered, bool carved,
                ImU32 ink) {
  if (Modern()) {
    const float across = (min.y + max.y) / 2.0f;
    if (picked) {
      DrawNick(draw, {min.x, across}, Ui(18.0f));
    }
    ImFont* face = picked ? GetFonts().bold : GetFonts().text;
    const float tall = Ui(carved ? 20.0f : 19.0f);
    const ImU32 tone = picked        ? kChalk
                       : hovered     ? Mixed(kAsh, kChalk, 0.6f)
                       : !Clear(ink) ? InkFor(ink, Ground::kInk)
                                     : kAsh;
    Write(draw, face, tall,
          {min.x + Ui(18.0f), across - Extent(face, tall, text).y / 2.0f}, tone,
          text);
    return;
  }
  const bool paper = GroundNow() == Ground::kPaper;
  const ImVec2 far{max.x - Ui(3.0f), max.y - Ui(1.0f)};
  if (picked) {
    Block(draw, {min.x + Ui(2.0f), min.y + Ui(1.0f)}, far, SeedOf(min, max),
          paper ? kInk : kRed);
  } else if (hovered) {
    Block(draw, {min.x + Ui(2.0f), min.y + Ui(1.0f)}, far, SeedOf(min, max),
          paper ? IM_COL32(214, 186, 136, 255) : kUncut);
  }
  const float middle = (min.y + max.y) / 2.0f;
  const ImU32 color = picked        ? kBone
                      : !Clear(ink) ? Shown(ink)
                                    : Shown(colors::kPaper);
  float x = min.x + Ui(14.0f);
  if (icon != nullptr) {
    Glyph(draw, icon, {x + Ui(9.0f), middle}, Ui(15.0f), color);
    x += Ui(28.0f);
  }
  ImFont* font = GetFonts().bold;
  const float size = Ui(carved ? 19.0f : 18.0f);
  Write(draw, font, size, {x, middle - Extent(font, size, text).y / 2.0f},
        color, text);
}

void DrawCutSlider(ImDrawList* draw, ImVec2 from, ImVec2 to, float share,
                   bool held) {
  if (Modern()) {
    const float half = Ui(1.5f);
    Level(draw, {from.x, from.y - half}, {to.x, from.y + half}, share, kChalk);
    const float x = std::round(from.x + (to.x - from.x) * share);
    const float tall = Ui(held ? 10.0f : 8.0f);
    draw->AddRectFilled({x - Ui(2.5f), from.y - tall},
                        {x + Ui(2.5f), from.y + tall},
                        held ? kVermilion : kChalk);
    return;
  }
  const ImU32 ink = Shown(colors::kPaper);
  Rule(draw, from.x, to.x, from.y, 821, ink);
  const float at = std::round(from.x + (to.x - from.x) * share);
  const float half = Ui(5.0f);
  const float tall = Ui(9.0f);
  Block(draw, {at - half, from.y - tall}, {at + half, from.y + tall}, 822,
        held ? kRed : ink);
}

void DrawCutIconButton(ImDrawList* draw, ImVec2 centre, float radius,
                       const char* icon, bool hovered, bool on) {
  if (Modern()) {
    if (on || hovered) {
      draw->AddRectFilled({centre.x - radius, centre.y - radius},
                          {centre.x + radius, centre.y + radius},
                          on ? kChalk : Faded(kDust, 0.5f));
    }
    Glyph(draw, icon, centre, radius * 0.95f, on ? kSoot : kChalk);
    return;
  }
  const ImVec2 min{centre.x - radius, centre.y - radius};
  const ImVec2 max{centre.x + radius, centre.y + radius};
  Block(draw, min, max, SeedOf(min, max), on ? kRed : kInk);
  Glyph(draw, icon, centre, radius * 0.95f, hovered && !on ? kOchre : kBone);
}

void DrawCutTitle(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                  ImU32 color, const char* text) {
  if (Modern()) {
    WriteCut(draw, font, size, at, InkFor(color, Ground::kInk), kInk, 1.0f,
             text);
    return;
  }
  if (GroundNow() == Ground::kPaper) {
    Write(draw, font, size, at, Shown(color), text);
    return;
  }
  WriteCut(draw, font, size, at, Shown(color), Faded(kInk, 1.0f),
           std::max(Ui(1.8f), size * 0.1f), text);
}

}  // namespace nanommo::looks
