#include "client/ui/looks/modern_fight.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/modern.h"
#include "client/ui/theme.h"

namespace nanommo::looks::modern {

namespace {

constexpr float kLow = 0.3f;
// How much of the skills is left once it's quiet.
constexpr float kQuiet = 0.5f;

float Share(int value, int most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
}

// In steps, which the kept drawings are few enough for.
float Lit(float least) {
  return std::round((least + (1.0f - least) * Stirred()) * 16.0f) / 16.0f;
}

void DrawFigure(ImDrawList* draw, uint32_t code, ImVec2 middle, float side,
                ImU32 body, ImU32 other) {
  if (const std::string_view icon = SkillIcon(code); !icon.empty()) {
    CutOver(draw, icon, middle, side, body, other);
    return;
  }
  const std::string glyph = nanommo::Icon(code);
  ImFont* font = GetFonts().text;
  const float size = side * 0.62f;
  const ImVec2 extent = Extent(font, size, glyph);
  WriteOver(draw, font, size,
            {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, body,
            glyph);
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

void DrawSkill(ImDrawList* draw, ImVec2 min, ImVec2 max, const SkillFace& face,
               ImU32 edge) {
  const float side = max.x - min.x;
  const bool lit = (edge & IM_COL32_A_MASK) != 0;
  const bool cooling = face.cooling > 0.0f && !face.waits;
  const float shown = lit || cooling ? 1.0f : Lit(kQuiet);
  const ImVec2 middle{(min.x + max.x) / 2.0f, min.y + side * 0.47f};
  const float foot = std::round(max.y - Ui(3.0f));
  const float inset = side * 0.06f;
  if (face.icon == 0) {
    Level(draw, {min.x + inset, foot}, {max.x - inset, foot + Ui(2.0f)}, 0.0f,
          Faded(lit ? kVermilion : kChalk, lit ? 1.0f : 0.8f * shown), true);
  } else {
    const ImU32 body = face.waits || cooling ? kDust : kChalk;
    DrawFigure(draw, face.icon, middle, side * 0.82f, Faded(body, shown),
               Faded(face.waits || cooling ? kDust : kAsh, shown));
    const float ready = cooling ? 1.0f - face.cooling : 1.0f;
    const float thick = Ui(lit ? 4.0f : 2.0f);
    Level(draw, {min.x + inset, foot}, {max.x - inset, foot + thick},
          face.waits ? 0.0f : ready,
          Faded(lit ? kVermilion : kChalk, lit ? 1.0f : shown), true);
    if (cooling) {
      DrawSeconds(draw, middle, side * 0.46f, face.seconds);
    }
  }
  if (!face.key.empty()) {
    ImFont* font = GetFonts().bold;
    const float size = Ui(14.0f);
    const ImVec2 extent = Extent(font, size, face.key);
    WriteOver(draw, font, size, {middle.x - extent.x / 2.0f, foot + Ui(5.0f)},
              Faded(face.icon == 0 ? kAsh : kChalk, shown), face.key);
  }
}

void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held) {
  Ring(draw, centre, radius, 0.5f, held);
  if (face.icon == 0) {
    return;
  }
  const bool cooling = face.cooling > 0.0f && !face.waits;
  const ImU32 body = face.waits || cooling ? kDust : kChalk;
  DrawFigure(draw, face.icon, centre, radius * 1.4f, body,
             body == kDust ? kDust : kAsh);
  if (cooling) {
    constexpr float kTop = -1.5707963f;
    draw->PathArcTo(centre, radius, kTop,
                    kTop + 6.2831853f * (1.0f - face.cooling), 40);
    draw->PathStroke(kChalk, 0, Ui(3.0f));
    DrawSeconds(draw, centre, radius * 0.8f, face.seconds);
  }
}

void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                const HealthFace& face) {
  const Fonts& fonts = GetFonts();
  const float share = Share(face.health, face.most);
  const float behind = Trailing("health", share);
  const bool hurt = behind > share + 0.001f;
  const float shown = share < 1.0f || hurt ? 1.0f : Lit(0.0f);
  const float thick = Ui(5.0f);
  const ImVec2 min{health.min.x, health.max.y - thick};
  const ImVec2 max{health.max.x, health.max.y};
  const ImU32 color = share < kLow ? kVermilion : kChalk;
  Level(draw, min, max, behind, Faded(kVermilion, Lit(0.55f)), true);
  if (share > 0.0f) {
    draw->AddRectFilled(
        {std::round(min.x), std::round(min.y)},
        {std::round(min.x) + std::round((max.x - min.x) * share),
         std::round(max.y)},
        Faded(color, share < 1.0f ? 1.0f : Lit(0.55f)));
  }
  if (shown > 0.0f) {
    const std::string number = absl::StrCat(face.health);
    const float big = Ui(38.0f);
    const ImVec2 wide = Extent(fonts.title, big, number);
    const float base = min.y - Ui(4.0f);
    WriteOver(draw, fonts.title, big, {min.x, base - wide.y},
              Faded(hurt || share < kLow ? kVermilion : kChalk, shown), number);
    const std::string most = absl::Substitute(Tr("of $0"), face.most);
    const ImVec2 small = Extent(fonts.text, Ui(15.0f), most);
    WriteOver(draw, fonts.text, Ui(15.0f),
              {min.x + wide.x + Ui(8.0f), base - small.y - Ui(5.0f)},
              Faded(kChalk, 0.86f * shown), most);
    const std::string level = absl::Substitute(Tr("Level $0"), face.level);
    const ImVec2 last = Extent(fonts.text, Ui(15.0f), level);
    WriteOver(draw, fonts.text, Ui(15.0f),
              {max.x - last.x, base - last.y - Ui(5.0f)},
              Faded(kChalk, 0.86f * shown), level);
  }
  if (experience.max.x > experience.min.x) {
    Level(draw, {experience.min.x, experience.min.y},
          {experience.max.x, experience.max.y}, face.experience,
          Faded(kChalk, 0.6f), true);
  }
}

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face) {
  const Fonts& fonts = GetFonts();
  const bool small = max.y - min.y < Ui(90.0f);
  const float middle = (min.x + max.x) / 2.0f;
  const float half = (max.x - min.x) * 0.5f;
  const std::string level = absl::Substitute(Tr("Level $0"), face.level);
  const float little = Ui(small ? 14.0f : 15.0f);
  const ImVec2 aside = Extent(fonts.text, little, level);
  float size = Ui(small ? 26.0f : 34.0f);
  const float room = 2.0f * half - aside.x - Ui(12.0f);
  if (const float wide = Extent(fonts.title, size, face.name).x; wide > room) {
    size = std::floor(size * room / wide);
  }
  const ImVec2 name = Extent(fonts.title, size, face.name);
  const float base = min.y + Ui(small ? 32.0f : 42.0f);
  const float left = middle - (name.x + Ui(10.0f) + aside.x) / 2.0f;
  WriteOver(draw, fonts.title, size, {left, base - name.y}, kChalk, face.name);
  WriteOver(draw, fonts.text, little,
            {left + name.x + Ui(10.0f), base - aside.y - size * 0.13f}, kChalk,
            level);
  const float share = Share(face.health, face.most);
  const ImVec2 from{middle - half, base + Ui(5.0f)};
  const ImVec2 to{middle + half, from.y + Ui(5.0f)};
  const float behind = Trailing(face.name.c_str(), share);
  Level(draw, from, to, behind, kChalk, true);
  if (share > 0.0f) {
    draw->AddRectFilled(
        {std::round(from.x), std::round(from.y)},
        {std::round(from.x) + std::round((to.x - from.x) * share),
         std::round(to.y)},
        kVermilion);
  }
  for (const float phase : face.phases) {
    const float x = std::round(from.x + (to.x - from.x) * phase);
    draw->AddRectFilled({x - Ui(1.5f), from.y - Ui(4.0f)},
                        {x + Ui(1.5f), to.y + Ui(4.0f)}, kSoot);
    draw->AddRectFilled({x - Ui(0.6f), from.y - Ui(3.0f)},
                        {x + Ui(0.6f), to.y + Ui(3.0f)}, kChalk);
  }
  const float under = to.y + Ui(5.0f);
  const std::string health = absl::StrCat(face.health, " / ", face.most);
  const ImVec2 counted = Extent(fonts.text, little, health);
  WriteOver(draw, fonts.text, little, {to.x - counted.x, under}, kChalk,
            health);
  if (face.cast.empty()) {
    if (!face.phases.empty()) {
      WriteOver(draw, fonts.text, little, {from.x, under}, kChalk,
                absl::Substitute(Tr("Phase $0 of $1"), face.phase,
                                 face.phases.size() + 1));
    }
    return;
  }
  const float tall = Ui(small ? 17.0f : 20.0f);
  const ImVec2 blow = Extent(fonts.bold, tall, face.cast);
  WriteOver(draw, fonts.bold, tall, {from.x, under - Ui(1.0f)}, kChalk,
            face.cast);
  const float y = under + blow.y * 0.55f;
  const float start = from.x + blow.x + Ui(12.0f);
  const float end = to.x - counted.x - Ui(14.0f);
  if (end > start) {
    Level(draw, {start, y - Ui(1.5f)}, {end, y + Ui(1.5f)}, face.wound, kChalk,
          true);
  }
}

void DrawMember(ImDrawList* draw, ImVec2 at, bool small,
                const MemberFace& face) {
  constexpr float kHurt = 0.4f;
  const bool dead = face.share <= 0.0f;
  const ImU32 tone = dead ? kDust : face.share < kHurt ? kVermilion : kChalk;
  float x = at.x;
  if (!small) {
    const float cloak = Ui(32.0f);
    const ImU32 cloth = dead ? kDust : face.cloth;
    CutOver(draw, "cloak", {x + cloak / 2.0f, at.y + Ui(17.0f)}, cloak, cloth,
            cloth);
    x += cloak + Ui(8.0f);
  }
  ImFont* font = GetFonts().bold;
  const float size = Ui(small ? 15.0f : 17.0f);
  const std::string name =
      face.leader ? absl::StrCat(face.name, "  " ICON_FA_CROWN) : face.name;
  WriteOver(draw, font, size, {x, at.y + Ui(3.0f)}, tone, name);
  if (face.share < 1.0f && !dead) {
    const float y = at.y + Ui(3.0f) + Extent(font, size, name).y + Ui(3.0f);
    Level(draw, {x, y}, {at.x + Ui(kMemberWide) - Ui(24.0f), y + Ui(3.0f)},
          face.share, tone, true);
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

void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, bool open, bool hovered) {
  const ImU32 color = open || hovered ? kVermilion : kChalk;
  CutOver(draw, icon, {min.x + side / 2.0f, min.y + side / 2.0f}, side * 0.84f,
          color, color == kChalk ? kAsh : color);
}

}  // namespace nanommo::looks::modern
