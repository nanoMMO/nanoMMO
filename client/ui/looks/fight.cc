#include "client/ui/looks/fight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/plates.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr float kLow = 0.3f;

constexpr std::array<std::pair<uint32_t, std::string_view>, 20> kDrawn = {{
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
    {0xE4E9, "scorched earth"},
    {0xF3A5, "heart of stone"},
    {0xF578, "rod"},
    {0xF5B7, "sigma cut"},
    {0xF55B, "omega cut"},
    {0xF5AD, "psi cut"},
}};

float Share(int value, int most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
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

// Quantized, to limit the number of cached drawings.
float Lit(float least) {
  return std::round((least + (1.0f - least) * Stirred()) * 16.0f) / 16.0f;
}

void DrawFigureOver(ImDrawList* draw, uint32_t code, ImVec2 middle, float side,
                    ImU32 body, ImU32 other) {
  if (const std::string_view icon = SkillIcon(code); !icon.empty()) {
    CutOver(draw, icon, middle, side, body, other);
    return;
  }
  GlyphOver(draw, code, middle, side * 0.86f, body);
}

void DrawSeconds(ImDrawList* draw, ImVec2 middle, float size, float seconds) {
  const std::string left = absl::StrCat(static_cast<int>(std::ceil(seconds)));
  ImFont* font = GetFonts().bold;
  const ImVec2 extent = Extent(font, size, left);
  WriteOver(draw, font, size,
            {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, kChalk,
            left);
}

void Ring(ImDrawList* draw, ImVec2 centre, float radius, float strong,
          bool held) {
  draw->AddCircleFilled(centre, radius, Faded(kSoot, held ? 0.6f : 0.34f));
  draw->AddCircle(centre, radius, Faded(kChalk, held ? 1.0f : strong), 0,
                  Ui(held ? 2.6f : 1.4f));
}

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

void DrawBadge(ImDrawList* draw, ImVec2 corner, const std::string& count) {
  ImFont* font = GetFonts().bold;
  const ImVec2 size = RibbonSize(font, Ui(15.0f), count);
  const ImVec2 at{corner.x - size.x * 0.6f, corner.y - size.y * 0.4f};
  Block(draw, at, {at.x + size.x, at.y + size.y}, 520, kOchre);
  Write(draw, font, Ui(15.0f), {at.x + Ui(8.0f), at.y + Ui(2.0f)}, kInk, count);
}

void DrawKeyCap(ImDrawList* draw, ImVec2 at, const std::string& key,
                uint32_t seed) {
  ImFont* font = GetFonts().bold;
  const ImVec2 extent = Extent(font, Ui(15.0f), key);
  const AsDrawn drawn(draw);
  Block(draw, at, {at.x + extent.x + Ui(9.0f), at.y + extent.y}, seed, kBone);
  Write(draw, font, Ui(15.0f), {at.x + Ui(4.5f), at.y}, kInk, key);
}

void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held) {
  Ring(draw, centre, radius, 0.5f, held);
  if (face.icon == 0) {
    return;
  }
  const bool cooling = face.cooling > 0.0f && !face.waits;
  const ImU32 body = face.waits || cooling ? kDust : kChalk;
  DrawFigureOver(draw, face.icon, centre, radius * 1.4f, body,
                 body == kDust ? kDust : kAsh);
  if (cooling) {
    constexpr float kTop = -1.5707963f;
    draw->PathArcTo(centre, radius, kTop,
                    kTop + 6.2831853f * (1.0f - face.cooling), 40);
    draw->PathStroke(kChalk, 0, Ui(3.0f));
    DrawSeconds(draw, centre, radius * 0.8f, face.seconds);
  }
}

namespace {

// Fills up under the health bar, and goes over kFades seconds once it's full.
void DrawDash(ImDrawList* draw, ImVec2 left, float wide, float share) {
  constexpr float kFades = 0.25f;
  float* const seen =
      ImGui::GetStateStorage()->GetFloatRef(ImGui::GetID("dash"), 0.0f);
  *seen = share < 1.0f
              ? 1.0f
              : std::max(*seen - ImGui::GetIO().DeltaTime / kFades, 0.0f);
  if (*seen <= 0.0f) {
    return;
  }
  const float thick = std::max(2.0f, std::round(Ui(2.5f)));
  draw->AddRectFilled(left, {left.x + wide, left.y + thick},
                      Faded(kSoot, 0.5f * *seen));
  draw->AddRectFilled(left, {left.x + wide * share, left.y + thick},
                      Faded(kChalk, 0.85f * *seen));
}

}  // namespace

void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                ImVec2 number_at, const HealthFace& face) {
  const Fonts& fonts = GetFonts();
  const float share = Share(face.health, face.most);
  const float behind = Trailing("health", share);
  const bool hurt = behind > share + 0.001f;
  const float calm = share < 1.0f || hurt ? 1.0f : Lit(0.0f);
  const ImVec2 min{health.min.x, health.max.y - Ui(17.0f)};
  const ImVec2 max{health.max.x, health.max.y};
  const int first = draw->VtxBuffer.Size;
  Meter(draw, min, max, share, 77, kRed, behind);
  FadeSince(draw, first, 0.55f + 0.45f * calm);
  DrawDash(draw, {min.x, std::round(max.y + Ui(3.5f))}, max.x - min.x,
           std::clamp(face.dash, 0.0f, 1.0f));
  if (calm > 0.0f) {
    const std::string number = absl::StrCat(face.health);
    const float big = Ui(38.0f);
    const ImVec2 wide = Extent(fonts.number, big, number);
    const float base = min.y - Ui(2.0f);
    WriteOver(draw, fonts.number, big, {number_at.x, number_at.y - wide.y},
              Faded(hurt || share < kLow ? kVermilion : kChalk, calm), number);
    const float small = Ui(17.0f);
    const auto aside = [&](const std::string& text, bool right) {
      const ImVec2 extent = Extent(fonts.text, small, text);
      WriteOver(draw, fonts.text, small,
                {right ? max.x - extent.x
                       : std::max(min.x, number_at.x + wide.x + Ui(8.0f)),
                 base - extent.y - Ui(5.0f)},
                Faded(kChalk, 0.94f * calm), text);
    };
    aside(absl::Substitute(Tr("of $0"), face.most), false);
    aside(absl::Substitute(Tr("Level $0"), face.level), true);
  }
  if (experience.max.x > experience.min.x) {
    draw->AddRectFilled({experience.min.x, experience.min.y},
                        {experience.max.x, experience.max.y},
                        Faded(kSoot, 0.6f));
    draw->AddRectFilled(
        {experience.min.x, experience.min.y},
        {experience.min.x +
             (experience.max.x - experience.min.x) * face.experience,
         experience.max.y},
        Faded(kOchre, 0.85f));
  }
}

namespace {

void DrawPhase(ImDrawList* draw, ImVec2 top, float down) {
  Stamped(draw, top, StampKey("phase", 137, kBone, down), [&](ImVec2 at) {
    const auto notch = [&](float grown, ImU32 color) {
      Fill(draw,
           Clockwise({{at.x - Ui(4.5f) - grown, at.y - Ui(5.0f) - grown},
                      {at.x + Ui(4.5f) + grown, at.y - Ui(5.0f) - grown},
                      {at.x + Ui(1.0f) + grown, at.y + down + grown},
                      {at.x - Ui(1.0f) - grown, at.y + down + grown}}),
           color);
    };
    notch(Ui(1.5f), kInk);
    notch(0.0f, kBone);
  });
}

}  // namespace

namespace {

// The skull of a boss is beside its row, or before the name in a stack, where
// the bars have to line up.
void DrawRow(ImDrawList* draw, ImVec2 min, ImVec2 max, const TargetFace& face,
             bool stacked) {
  const Fonts& fonts = GetFonts();
  const bool small = max.y - min.y < Ui(90.0f);
  const bool boss = !face.phases.empty();
  const float skull = Ui(stacked ? 32.0f : small ? 62.0f : 92.0f);
  const float left = min.x + (boss && !stacked ? skull + Ui(6.0f) : 0.0f);
  const float flag = small ? 0.62f : 0.86f;
  float mark = 0.0f;
  if (face.faction != nullptr) {
    mark = Ui(kPennantWide) * flag + Ui(10.0f);
  } else if (boss && stacked) {
    mark = skull + Ui(6.0f);
  }
  const float little = Ui(small ? 14.0f : 16.0f);
  const std::string level = absl::Substitute(Tr("Level $0"), face.level);
  const ImVec2 aside = Extent(fonts.text, little, level);
  float size = Ui(small ? 30.0f : 42.0f);
  const float room = max.x - left - mark - aside.x - Ui(16.0f);
  if (const float wide = Extent(fonts.title, size, face.name).x; wide > room) {
    size = std::floor(size * room / wide);
  }
  const ImVec2 name = Extent(fonts.title, size, face.name);
  const ImVec2 from{left, min.y + Ui(small ? 32.0f : 44.0f)};
  const ImVec2 to{max.x, from.y + Ui(small ? 14.0f : 18.0f)};
  const float share = Share(face.health, face.most);
  Meter(draw, from, to, share, 131, kRed, Trailing(face.name.c_str(), share));
  Chatter(draw, from, to, 133);
  for (const float phase : face.phases) {
    DrawPhase(draw, {std::round(from.x + (to.x - from.x) * phase), from.y},
              to.y - from.y);
  }
  WriteCut(draw, fonts.title, size, {from.x + mark + Ui(2.0f), from.y - name.y},
           kBone, kInk, Ui(3.4f), face.name);
  if (face.faction != nullptr) {
    DrawPennant(
        draw,
        {from.x + Ui(0.5f * kPennantWide + 2.0f) * flag, from.y - Ui(4.0f)},
        *face.faction, flag, 1.0f);
  }
  WriteOver(draw, fonts.text, little,
            {to.x - aside.x, from.y - aside.y - Ui(5.0f)}, kChalk, level);
  if (boss) {
    CarvedOver(
        draw, "skull",
        {min.x + skull / 2.0f,
         stacked ? from.y - skull / 2.0f : min.y + skull / 2.0f - Ui(4.0f)},
        skull, {.body = kBone, .other = kBone, .cut = kInk, .hatched = 9.0f},
        Ui(4.0f), -0.05f);
  }
  const float under = to.y + Ui(6.0f);
  const std::string health = absl::StrCat(face.health, " / ", face.most);
  const ImVec2 counted = Extent(fonts.text, little, health);
  WriteOver(draw, fonts.text, little, {to.x - counted.x, under}, kChalk,
            health);
  if (face.cast.empty()) {
    if (boss) {
      WriteOver(draw, fonts.text, little, {from.x, under}, kChalk,
                absl::Substitute(Tr("Phase $0 of $1"), face.phase,
                                 face.phases.size() + 1));
    }
    return;
  }
  const float tall = Ui(small ? 15.0f : 17.0f);
  const ImVec2 blow = Extent(fonts.bold, tall, face.cast);
  const ImVec2 end{from.x + blow.x + Ui(16.0f), under + blow.y + Ui(3.0f)};
  Block(draw, {from.x, under}, end, 135, kOchre);
  Write(draw, fonts.bold, tall, {from.x + Ui(8.0f), under + Ui(1.5f)}, kInk,
        face.cast);
  const float middle = (under + end.y) / 2.0f;
  const float reach =
      (to.x - counted.x - Ui(14.0f) - end.x) * (1.0f - face.wound);
  if (reach > Ui(12.0f)) {
    for (const auto& [color, wide, over] :
         {std::tuple{kInk, 8.0f, 0.0f}, std::tuple{kOchre, 5.0f, 7.0f}}) {
      Stroke(
          draw,
          Between({end.x + Ui(5.0f), middle},
                  {end.x + reach - Ui(over), middle}),
          [wide](float s) { return Ui(wide) * (1.0f - s); }, color);
    }
  }
}

}  // namespace

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face) {
  Dusk(min, max, 0.7f);
  DrawRow(draw, min, max, face, false);
}

void DrawTargetOverBoss(ImDrawList* draw, const Box& target, const Box& boss,
                        const TargetFace& target_face,
                        const TargetFace& boss_face) {
  const ImVec2 min{std::min(target.min.x, boss.min.x), target.min.y};
  const ImVec2 max{std::max(target.max.x, boss.max.x),
                   boss.min.y + Ui(kTargetRow)};
  Dusk(min, max, 0.7f);
  DrawRow(draw, {target.min.x, target.min.y},
          {target.max.x, target.min.y + Ui(kTargetRow)}, target_face, true);
  DrawRow(draw, {boss.min.x, boss.min.y},
          {boss.max.x, boss.min.y + Ui(kTargetRow)}, boss_face, true);
}

void DrawMember(ImDrawList* draw, ImVec2 at, const MemberFace& face) {
  constexpr float kHurt = 0.4f;
  const bool dead = face.share <= 0.0f;
  ImFont* font = GetFonts().bold;
  const float size = Ui(16.0f);
  const std::string name =
      face.leader ? absl::StrCat(face.name, "  " ICON_FA_CROWN) : face.name;
  Write(draw, font, size, {at.x, at.y + Ui(3.0f)},
        dead                 ? kDust
        : face.share < kHurt ? kVermilion
                             : kChalk,
        name);
  if (face.share < 1.0f && !dead) {
    const float y = at.y + Ui(3.0f) + Extent(font, size, name).y + Ui(2.0f);
    Meter(draw, {at.x, y}, {at.x + Ui(kMemberWide) - Ui(24.0f), y + Ui(9.0f)},
          face.share, face.seed + 1u, kRed);
  }
}

void DrawStick(ImDrawList* draw, const StickFace& face) {
  Ring(draw, face.rest, face.reach, face.knob ? 0.7f : 0.3f, false);
  if (face.knob) {
    draw->AddCircleFilled(*face.knob, face.reach * 0.38f,
                          face.running ? kVermilion : kChalk);
  }
}

void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held) {
  Ring(draw, centre, radius, 0.5f, held);
  ImFont* font = GetFonts().bold;
  const float size = radius * 0.7f;
  const ImVec2 extent = Extent(font, size, page);
  WriteOver(draw, font, size,
            {centre.x - extent.x / 2.0f, centre.y - extent.y / 2.0f}, kChalk,
            page);
}

void DrawGlyphDisc(ImDrawList* draw, ImVec2 centre, float radius, uint32_t code,
                   bool held) {
  Ring(draw, centre, radius, 0.5f, held);
  GlyphOver(draw, code, centre, radius * 0.8f, held ? kVermilion : kChalk);
}

void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, bool open, bool hovered) {
  const ImU32 color = open || hovered ? kVermilion : kChalk;
  CutOver(draw, icon, {min.x + side / 2.0f, min.y + side / 2.0f}, side * 0.84f,
          color, color == kChalk ? kAsh : color);
}

}  // namespace nanommo::looks
