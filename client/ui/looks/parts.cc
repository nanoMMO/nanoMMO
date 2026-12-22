#include "client/ui/looks/parts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"

#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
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

// What's written in or slides, on paper.
constexpr ImU32 kField = IM_COL32(206, 188, 150, 255);

ImU32 Shown(ImU32 color) { return InkFor(color, GroundNow()); }

// A block of ink, with the name cut large in it.
void DrawSlab(ImDrawList* draw, const PanelFace& face, Ground ground) {
  if (face.alpha > 0.5f) {
    Block(draw, face.min, face.max, SeedOf(face.min, face.max),
          Faded(kSoot, std::min(1.02f * face.alpha, 1.0f)));
  }
  if (!face.title.empty()) {
    const Fonts& fonts = GetFonts();
    const float left = face.min.x + ImGui::GetStyle().WindowPadding.x;
    if (ground == Ground::kSlab) {
      Write(draw, fonts.title, Ui(38.0f), {left, face.min.y + Ui(12.0f)},
            kChalk, face.title);
    } else if (face.alpha > 0.5f || face.alpha <= 0.0f) {
      WriteOver(draw, fonts.bold, Ui(15.0f), {left, face.min.y + Ui(8.0f)},
                kAsh, face.title);
    }
  }
}

// One to press is cut out in bone, and the others have a cut under them.
ButtonFace DrawSlabButton(ImDrawList* draw, ImVec2 min, ImVec2 max, bool lit,
                          bool hovered, bool held, bool enabled) {
  const ButtonFace face{.min = min,
                        .max = max,
                        .ink = !enabled ? kDust
                               : lit    ? kSoot
                                        : kChalk};
  const uint32_t seed = SeedOf(min, max);
  if (lit && enabled) {
    const AsDrawn drawn(draw);
    Block(draw, min, max, seed, held || hovered ? kOchre : kBone);
    return face;
  }
  if (enabled && (hovered || held)) {
    Block(draw, min, max, seed, kPeat);
  }
  Rule(draw, min.x, max.x, max.y - Ui(2.0f), seed,
       enabled ? kAsh : Faded(kDust, 0.6f));
  return face;
}

void DrawSlabBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                 ImU32 color, const char* text) {
  const bool said = text != nullptr && text[0] != '\0';
  const float thick =
      said ? std::max(Ui(8.0f), 3.0f) : std::min(max.y - min.y, Ui(12.0f));
  Meter(draw, {min.x, max.y - thick}, max, share, SeedOf(min, max), color);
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

// Three cuts in the corner of a window whose size changes.
void DrawGrip(ImDrawList* draw, const PanelFace& face, ImU32 color) {
  if (!face.resizes || face.alpha <= 0.5f) {
    return;
  }
  Stamped(draw, face.max, StampKey("grip", 812, color), [&](ImVec2 at) {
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

OnSheet::OnSheet(const ImDrawList* draw) : drawn_(draw) {
  Grounds().push_back(Ground::kPaper);
}

OnSheet::~OnSheet() { Grounds().pop_back(); }

void DrawGround(ImDrawList* draw, const PanelFace& face, Ground ground) {
  if (ground != Ground::kPaper) {
    DrawSlab(draw, face, ground);
    DrawGrip(draw, face, kDust);
    return;
  }
  Paper(draw, face.min, face.max, 800);
  if (!face.title.empty()) {
    DrawName(draw, face.min, face.title);
  }
  DrawGrip(draw, face, kInk);
}

void DrawCross(ImDrawList* draw, ImVec2 middle, float arm, bool hovered,
               bool shown) {
  if (!shown) {
    return;
  }
  const ImU32 color = hovered ? kRed : Dark() ? kAsh : kInk;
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
  if (Dark()) {
    return DrawSlabButton(draw, min, max, lit, hovered, held, enabled);
  }
  const float depth = Ui(3.0f);
  const float sunk = held ? depth * 0.7f : 0.0f;
  const ButtonFace face{.min = {min.x, min.y + sunk},
                        .max = {max.x, max.y - depth + sunk},
                        .ink = enabled ? (hovered && !lit ? kOchre : kBone)
                                       : IM_COL32(126, 106, 84, 255)};
  ImU32 block = lit ? (hovered ? Mixed(kRed, kOchre, 0.25f) : kRed) : kInk;
  if (!enabled) {
    block = kField;
  }
  Block(draw, face.min, face.max, SeedOf(min, max), block);
  return face;
}

void DrawCutBar(ImDrawList* draw, ImVec2 min, ImVec2 max, float share,
                ImU32 color, const char* text) {
  ImU32 full = InkFor(color, Ground::kInk);
  if (full == kVermilion || (full == color && color != kOchre)) {
    full = kRed;
  }
  if (Dark()) {
    DrawSlabBar(draw, min, max, share, full, text);
    return;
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

void DrawCutWell(ImDrawList* draw, ImVec2 min, ImVec2 max, float lit) {
  if (Dark()) {
    Rule(draw, min.x, max.x, max.y - Ui(2.0f), 820, Mixed(kDust, kOchre, lit));
    return;
  }
  Block(draw, min, max, SeedOf(min, max), kField);
  Rule(draw, min.x + Ui(2.0f), max.x - Ui(2.0f), max.y - Ui(1.5f), 820,
       Mixed(kInk, kRed, lit));
}

void DrawCutTitle(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
                  ImU32 color, const char* text) {
  if (Dark()) {
    WriteCut(draw, font, size, at, InkFor(color, Ground::kInk), kInk, 1.0f,
             text);
    return;
  }
  Write(draw, font, size, at, Shown(color), text);
}

}  // namespace nanommo::looks
