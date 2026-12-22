#include "client/ui/looks/fight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/modern_fight.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

// Below it, health's number is red.
constexpr float kLow = 0.3f;

constexpr std::array<std::pair<uint32_t, std::string_view>, 18> kDrawn = {{
    {0xE4DC, "strike"},
    {0xF140, "thrust"},
    {0xF54B, "kick"},
    {0xF21E, "second wind"},
    {0xF76F, "whirlwind"},
    {0xF6FC, "earthsplitter"},
    {0xF2DC, "frost nova"},
    {0xF06D, "searing arc"},
    {0xF0E7, "stormcaller"},
    {0xF753, "skyrend"},
    {0xF050, "phantom rush"},
    {0xF66D, "tempest flurry"},
    {0xF751, "cyclone"},
    {0xF186, "severing moon"},
    {0xF578, "rod"},
    {0xF5B7, "sigma cut"},
    {0xF55B, "omega cut"},
    {0xF5AD, "psi cut"},
}};

float Share(int value, int most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
}

void Disc(ImDrawList* draw, ImVec2 centre, float radius, uint32_t seed,
          ImU32 color) {
  Stamped(draw, centre, StampKey("disc", seed, color, radius), [&](ImVec2 at) {
    Fill(draw, Knifed(Round(at, radius, 26), seed, Ui(13.0f), Ui(1.6f)), color);
  });
}

void DrawFigure(ImDrawList* draw, uint32_t code, ImVec2 middle, float side,
                float lean, const IconInks& inks) {
  if (const std::string_view icon = SkillIcon(code); !icon.empty()) {
    Stamped(draw, {std::round(middle.x), std::round(middle.y)},
            StampKey(icon, inks.other, inks.body, side, lean, inks.hatched),
            [&](ImVec2 at) {
              DrawIcon(draw, IconNamed(icon), at, side * 0.84f, inks, lean);
            });
  } else {
    Glyph(draw, nanommo::Icon(code).c_str(), middle, side * 0.56f, inks.body);
  }
}

// The figure, and how long until it's back.
void DrawFace(ImDrawList* draw, const SkillFace& face, ImVec2 middle,
              float side, float lean) {
  if (face.waits) {
    DrawFigure(draw, face.icon, middle, side, lean,
               {.body = kUncut, .other = kUncut, .cut = kInk});
    return;
  }
  if (face.cooling <= 0.0f) {
    DrawFigure(draw, face.icon, middle, side, lean,
               OnInk(side > Ui(70.0f) ? 9.0f : 12.0f));
    return;
  }
  DrawFigure(draw, face.icon, middle, side, lean,
             {.body = kUncut, .other = kUncut, .cut = kInk});
  const float half = side / 2.0f;
  draw->PushClipRect({middle.x - half, middle.y - half + side * face.cooling},
                     {middle.x + half, middle.y + half}, true);
  DrawFigure(draw, face.icon, middle, side, lean,
             {.body = kWaiting, .other = kWaiting, .cut = kInk});
  draw->PopClipRect();
  const std::string left =
      absl::StrCat(static_cast<int>(std::ceil(face.seconds)));
  ImFont* font = GetFonts().bold;
  const float big = std::round(side * (left.size() > 2 ? 0.46f : 0.64f));
  const ImVec2 extent = Extent(font, big, left);
  WriteCut(draw, font, big,
           {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, kOchre,
           kInk, Ui(4.0f), left);
}

// The portrait leaves room round the head for the round frame it was made for.
constexpr float kCrop = 0.07f;

}  // namespace

std::string_view SkillIcon(uint32_t icon) {
  const auto found = std::ranges::find(
      kDrawn, icon, &std::pair<uint32_t, std::string_view>::first);
  return found != kDrawn.end() ? found->second : std::string_view();
}

void DrawSkillBlock(ImDrawList* draw, ImVec2 min, ImVec2 max,
                    const SkillFace& face, ImU32 edge) {
  const int drawn = draw->VtxBuffer.Size;
  const float side = max.x - min.x;
  const uint32_t seed =
      400u + face.icon % 97u + (face.key.empty() ? 0u : face.key.back() * 7u);
  const float lean = 0.022f * (2.0f * Chance(seed + 3u) - 1.0f);
  if ((edge & IM_COL32_A_MASK) != 0) {
    const float out = Ui(3.5f);
    Block(draw, {min.x - out, min.y - out}, {max.x + out, max.y + out},
          seed + 1u, edge, lean);
  }
  Block(draw, min, max, seed, kInk, lean);
  if (face.icon != 0) {
    DrawFace(draw, face, {min.x + side / 2.0f, min.y + side / 2.0f}, side,
             lean);
  }
  if (!face.key.empty()) {
    DrawKeyCap(draw, {min.x - Ui(4.0f), min.y - Ui(6.0f)}, face.key, seed + 9u);
  }
  const bool cooling = face.cooling > 0.0f && !face.waits;
  if (!cooling && (edge & IM_COL32_A_MASK) == 0) {
    constexpr float kQuiet = 0.6f;
    constexpr float kEmpty = 0.55f;
    FadeSince(draw, drawn,
              (face.icon == 0 ? kEmpty : 1.0f) *
                  (kQuiet + (1.0f - kQuiet) * Stirred()));
  }
}

void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held) {
  if (Modern()) {
    modern::DrawSkillDisc(draw, centre, radius, face, held);
    return;
  }
  if (held) {
    Disc(draw, centre, radius + Ui(4.0f), 409, kOchre);
  }
  Disc(draw, centre, radius, 400u + static_cast<uint32_t>(radius) % 13u, kInk);
  if (face.icon != 0) {
    DrawFace(draw, face, centre, radius * 1.72f, 0.0f);
  }
}

void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                ImVec2 number_right, const HealthFace& face) {
  if (Modern()) {
    modern::DrawHealth(draw, health, experience, number_right, face);
    return;
  }
  const ImVec2 min{health.min.x, health.min.y};
  const ImVec2 max{health.max.x, health.max.y};
  const Fonts& fonts = GetFonts();
  const float share = Share(face.health, face.most);
  Meter(draw, min, max, share, 77, kRed);
  Chatter(draw, min, max, 78);
  const std::string most = absl::Substitute(Tr("of $0"), face.most);
  const ImVec2 extent = Extent(fonts.bold, Ui(17.0f), most);
  WriteCut(draw, fonts.bold, Ui(17.0f),
           {max.x - extent.x - Ui(10.0f), (min.y + max.y - extent.y) / 2.0f},
           kBone, kInk, Ui(1.8f), most);
  const std::string number = absl::StrCat(face.health);
  const float huge = Ui(number.size() > 4 ? 46.0f : 58.0f);
  const ImVec2 wide = Extent(fonts.title, huge, number);
  WriteCut(draw, fonts.title, huge,
           {number_right.x - wide.x, number_right.y - wide.y},
           share < kLow ? kRed : kBone, kInk, Ui(5.0f), number);
  Meter(draw, {experience.min.x, experience.min.y},
        {experience.max.x, experience.max.y}, face.experience, 91, kOchre);
}

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face) {
  if (Modern()) {
    modern::DrawTarget(draw, min, max, face);
    return;
  }
  const Fonts& fonts = GetFonts();
  const float picture = max.y - min.y;
  if (face.portrait) {
    draw->AddImage(*face.portrait, min, {min.x + picture, min.y + picture},
                   {kCrop, 1.0f - kCrop}, {1.0f - kCrop, kCrop});
  }
  const float left = face.pictured ? min.x + picture + Ui(4.0f) : min.x;
  const bool small = picture < Ui(90.0f);
  float size = Ui(small ? 32.0f : 44.0f);
  const std::string level = absl::Substitute(Tr("Level $0"), face.level);
  const float level_wide = Extent(fonts.bold, Ui(16.0f), level).x + Ui(16.0f);
  // A long name gives way to the level.
  const float room = max.x - left - level_wide - Ui(16.0f);
  if (const float wide = Extent(fonts.title, size, face.name).x; wide > room) {
    size = std::floor(size * room / wide);
  }
  const float deep = Ui(small ? 31.0f : 43.0f);
  const ImVec2 bar_min{left + Ui(2.0f), min.y + deep};
  const ImVec2 bar_max{max.x, bar_min.y + Ui(small ? 17.0f : 21.0f)};
  Meter(draw, bar_min, bar_max, Share(face.health, face.most), 131, kRed);
  Chatter(draw, bar_min, bar_max, 133);
  for (const float phase : face.phases) {
    const float x = std::round(bar_min.x + (bar_max.x - bar_min.x) * phase);
    Stamped(
        draw, {x, bar_min.y}, StampKey("phase", 137, kBone), [&](ImVec2 at) {
          const float down = bar_max.y - bar_min.y;
          const auto notch = [&](float grown, ImU32 color) {
            Fill(draw,
                 Clockwise({{at.x - Ui(5.0f) - grown, at.y - Ui(5.0f) - grown},
                            {at.x + Ui(5.0f) + grown, at.y - Ui(5.0f) - grown},
                            {at.x + Ui(1.0f) + grown, at.y + down + grown},
                            {at.x - Ui(1.0f) - grown, at.y + down + grown}}),
                 color);
          };
          notch(Ui(1.5f), kInk);
          notch(0.0f, kBone);
        });
  }
  const std::string health = absl::StrCat(face.health, " / ", face.most);
  const float digits = Ui(small ? 14.0f : 16.0f);
  const ImVec2 counted = Extent(fonts.bold, digits, health);
  WriteCut(draw, fonts.bold, digits,
           {(bar_min.x + bar_max.x - counted.x) / 2.0f,
            (bar_min.y + bar_max.y - counted.y) / 2.0f},
           kBone, kInk, Ui(1.8f), health);
  const ImVec2 name = Extent(fonts.title, size, face.name);
  WriteCut(draw, fonts.title, size,
           {left + Ui(8.0f), bar_min.y - name.y + Ui(1.0f)}, kBone, kInk,
           Ui(5.0f), face.name);
  Ribbon(draw, fonts.bold, Ui(16.0f),
         {bar_max.x - level_wide, bar_min.y - Ui(24.0f)}, level, 134);
  const float y = bar_max.y + Ui(7.0f);
  if (face.cast.empty()) {
    if (!face.phases.empty()) {
      const std::string phase = absl::Substitute(
          Tr("Phase $0 of $1"), face.phase, face.phases.size() + 1);
      Ribbon(draw, fonts.bold, Ui(15.0f), {left + Ui(6.0f), y}, phase, 136,
             kOchre);
    }
    return;
  }
  const ImVec2 end = Ribbon(draw, fonts.bold, Ui(18.0f), {left + Ui(6.0f), y},
                            face.cast, 135, kInk, kOchre);
  // A wick that burns down to the word.
  const float middle = (y + end.y) / 2.0f;
  const float reach = (bar_max.x - end.x) * (1.0f - face.wound);
  if (reach > Ui(12.0f)) {
    Stroke(
        draw, Between({end.x + Ui(6.0f), middle}, {end.x + reach, middle}),
        [](float s) { return Ui(9.0f) * (1.0f - s); }, kInk);
    Stroke(
        draw,
        Between({end.x + Ui(6.0f), middle}, {end.x + reach - Ui(8.0f), middle}),
        [](float s) { return Ui(6.0f) * (1.0f - s); }, kOchre);
  }
}

void DrawMember(ImDrawList* draw, ImVec2 at, bool small,
                const MemberFace& face) {
  if (Modern()) {
    modern::DrawMember(draw, at, small, face);
    return;
  }
  constexpr float kHurt = 0.4f;
  const bool dead = face.share <= 0.0f;
  float x = at.x;
  if (!small) {
    const float hood = Ui(46.0f);
    const ImVec2 middle{x + hood / 2.0f, at.y + hood / 2.0f};
    const ImU32 cloth = dead ? kUncut : face.cloth;
    CarvedOver(draw, "cloak", middle, hood,
               {.body = cloth, .other = cloth, .cut = kInk}, Ui(3.0f));
    x += hood + Ui(8.0f);
  }
  ImFont* font = GetFonts().bold;
  const std::string name =
      face.leader ? absl::StrCat(ICON_FA_CROWN " ", face.name) : face.name;
  const ImVec2 end =
      Ribbon(draw, font, Ui(small ? 16.0f : 18.0f), {x, at.y + Ui(2.0f)}, name,
             face.seed, dead ? kWaiting : kBone,
             face.share < kHurt && !dead ? kRed : kInk);
  const float right = at.x + Ui(kMemberWide) - Ui(2.0f);
  Meter(draw, {x, end.y + Ui(small ? 0.0f : 3.0f)},
        {right, end.y + Ui(small ? 9.0f : 15.0f)}, face.share, face.seed + 1u,
        kRed);
}

void DrawHood(ImDrawList* draw, ImVec2 at, const MemberFace& face) {
  const float hood = Ui(36.0f);
  const bool dead = face.share <= 0.0f;
  const ImU32 cloth = dead ? kUncut : face.cloth;
  const ImVec2 middle{at.x + Ui(kHood.x) / 2.0f, at.y + hood / 2.0f};
  CarvedOver(draw, "cloak", middle, hood,
             {.body = cloth, .other = cloth, .cut = kInk}, Ui(3.0f));
  const float y = at.y + hood + Ui(4.0f);
  Meter(draw, {at.x + Ui(3.0f), y},
        {at.x + Ui(kHood.x) - Ui(3.0f), y + Ui(10.0f)}, face.share,
        face.seed + 1u, kRed);
}

void DrawStick(ImDrawList* draw, const StickFace& face) {
  if (Modern()) {
    modern::DrawStick(draw, face);
    return;
  }
  const float strong = face.knob ? 0.82f : 0.4f;
  const ImU32 ring = Faded(kInk, strong);
  const ImU32 way = Faded(kBone, face.knob ? 1.0f : 0.6f);
  const float reach = face.reach;
  Stamped(draw, face.rest, StampKey("stick", 490, ring, reach), [&](ImVec2 at) {
    Stroke(draw, Knifed(Round(at, reach, 40), 490, Ui(14.0f), Ui(1.4f)),
           Even(Ui(12.0f)), ring, true);
    for (int i = 0; i < 4; ++i) {
      const float turn = std::numbers::pi_v<float> / 2.0f * i;
      const ImVec2 along{std::cos(turn), std::sin(turn)};
      const auto on = [&](float far, float over) {
        return ImVec2{at.x + along.x * far - along.y * over,
                      at.y + along.y * far + along.x * over};
      };
      Fill(draw,
           Clockwise({on(reach + Ui(12.0f), 0.0f),
                      on(reach - Ui(4.0f), Ui(9.0f)),
                      on(reach - Ui(4.0f), -Ui(9.0f))}),
           way);
    }
  });
  if (!face.knob) {
    return;
  }
  const float knob = reach * 0.4f;
  const ImU32 top = face.running ? kOchre : kBone;
  Stamped(draw, *face.knob, StampKey("knob", 491, top, knob), [&](ImVec2 at) {
    Fill(draw, Knifed(Round(at, knob + Ui(4.0f), 24), 491, Ui(12.0f), Ui(1.4f)),
         kInk);
    const Path cut = Knifed(Round(at, knob, 24), 492, Ui(12.0f), Ui(1.2f));
    Fill(draw, cut, top);
    Hatch(draw, cut, 0.62f, Ui(6.0f), knob * 0.8f, Ui(3.0f), 493, kInk);
  });
}

void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held) {
  if (Modern()) {
    modern::DrawPageDisc(draw, centre, radius, page, held);
    return;
  }
  if (held) {
    Disc(draw, centre, radius + Ui(4.0f), 409, kOchre);
  }
  Disc(draw, centre, radius, 480, kInk);
  const float y = centre.y - radius * 0.16f;
  for (const float side : {-1.0f, 1.0f}) {
    Fill(draw,
         Clockwise({{centre.x + side * radius * 0.6f, y},
                    {centre.x + side * radius * 0.12f, y - radius * 0.38f},
                    {centre.x + side * radius * 0.18f, y + radius * 0.38f}}),
         side > 0.0f ? kBone : kWaiting);
  }
  WriteMiddle(draw, GetFonts().bold, radius * 0.44f,
              {centre.x, centre.y + radius * 0.55f}, kBone, page);
}

void DrawBadge(ImDrawList* draw, ImVec2 corner, const std::string& count) {
  ImFont* font = GetFonts().bold;
  const ImVec2 size = RibbonSize(font, Ui(15.0f), count);
  Ribbon(draw, font, Ui(15.0f),
         {corner.x - size.x * 0.6f, corner.y - size.y * 0.4f}, count, 520, kInk,
         kOchre);
}

void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, const std::string& key, bool open,
                      bool hovered) {
  if (Modern()) {
    modern::DrawCornerButton(draw, min, side, icon, open, hovered);
    return;
  }
  const float size = side * (hovered ? 0.9f : 0.82f);
  const ImVec2 middle{min.x + side / 2.0f, min.y + side / 2.0f};
  const ImU32 color = open || hovered ? kOchre : kBone;
  CarvedOver(draw, icon, middle, size,
             {.body = color, .other = kRed, .cut = kInk}, Ui(3.5f));
  if (key.empty()) {
    return;
  }
  ImFont* font = GetFonts().bold;
  const float wide = Extent(font, Ui(14.0f), key).x;
  WriteCut(draw, font, Ui(14.0f),
           {middle.x - wide / 2.0f, min.y + side - Ui(1.0f)}, kBone, kInk,
           Ui(3.4f), key);
}

void DrawKeyCap(ImDrawList* draw, ImVec2 at, const std::string& key,
                uint32_t seed) {
  ImFont* font = GetFonts().bold;
  const ImVec2 extent = Extent(font, Ui(15.0f), key);
  const AsDrawn drawn(draw);
  Block(draw, at, {at.x + extent.x + Ui(9.0f), at.y + extent.y}, seed, kBone);
  Write(draw, font, Ui(15.0f), {at.x + Ui(4.5f), at.y}, kInk, key);
}

}  // namespace nanommo::looks
