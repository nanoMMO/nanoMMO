#include "client/ui/looks/woodcut.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/view.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr ImU32 kInk = IM_COL32(22, 17, 14, 255);
constexpr ImU32 kUncut = IM_COL32(78, 64, 54, 255);
constexpr ImU32 kWaiting = IM_COL32(150, 128, 106, 255);
constexpr ImU32 kBone = IM_COL32(236, 224, 198, 255);
constexpr ImU32 kSheet = IM_COL32(229, 214, 181, 255);
constexpr ImU32 kUnder = IM_COL32(176, 156, 120, 255);
constexpr ImU32 kRed = IM_COL32(196, 58, 34, 255);
constexpr ImU32 kOchre = IM_COL32(219, 164, 66, 255);

constexpr float kDown = std::numbers::pi_v<float> / 2.0f;

// Ridges the gouge left standing round a block, which print with it.
void Chatter(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed) {
  const float width = max.x - min.x;
  for (uint32_t i = 0; i < 4; ++i) {
    const bool over = i % 2 == 0;
    const float from = min.x + width * (0.05f + 0.7f * Chance(seed + i * 11u));
    const float length = Ui(12.0f + 30.0f * Chance(seed + i * 17u));
    const float y = over ? min.y - Ui(3.5f + 2.0f * Chance(seed + i))
                         : max.y + Ui(3.5f + 2.0f * Chance(seed + i));
    Stroke(draw,
           Between({from, y}, {std::min(from + length, max.x), y + Ui(0.8f)}),
           Swelling(Ui(1.9f)), kInk);
  }
}

Path Cut(ImVec2 min, ImVec2 max, uint32_t seed, float lean = 0.0f) {
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  return Turned(Knifed(Rect(min, max), seed, Ui(15.0f), Ui(1.5f)), middle,
                lean);
}

void Block(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
           float lean = 0.0f) {
  Fill(draw, Cut(min, max, seed, lean), kInk);
}

// Full color to the share, whose end runs out into the ink in wedges.
void Meter(ImDrawList* draw, ImVec2 min, ImVec2 max, float share, uint32_t seed,
           ImU32 color) {
  Block(draw, min, max, seed);
  const float inset = std::max(Ui(2.5f), (max.y - min.y) * 0.14f);
  const ImVec2 from{min.x + inset, min.y + inset};
  const ImVec2 to{max.x - inset, max.y - inset};
  const float end = from.x + (to.x - from.x) * std::clamp(share, 0.0f, 1.0f);
  if (end - from.x < 1.0f) {
    return;
  }
  Fill(draw, Knifed(Rect(from, {end, to.y}), seed + 5u, Ui(18.0f), Ui(0.7f)),
       color);
  const float tall = to.y - from.y;
  const int rows = std::max(2, static_cast<int>(tall / Ui(4.2f)));
  const float row = tall / static_cast<float>(rows);
  for (int i = 0; i < rows; ++i) {
    const uint32_t k = seed * 3u + static_cast<uint32_t>(i);
    const float y = from.y + (static_cast<float>(i) + 0.5f) * row;
    const float out = std::min(tall * (0.5f + 1.1f * Chance(k)), to.x - end);
    const float in =
        std::min(tall * (0.4f + 0.9f * Chance(k + 40u)), (end - from.x) * 0.7f);
    if (out > 1.0f) {
      Stroke(
          draw, Between({end - 1.0f, y}, {end + out, y}, 4),
          [row](float s) { return 0.42f * row * (1.0f - s); }, color);
    }
    Stroke(
        draw, Between({end + 0.5f, y + row / 2}, {end - in, y + row / 2}, 4),
        [row](float s) { return 0.3f * row * (1.0f - s); }, kInk);
  }
}

// A strip of ink no longer than its words.
ImVec2 Ribbon(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              const std::string& text, uint32_t seed, ImU32 color = kBone,
              ImU32 block = kInk) {
  const ImVec2 extent = Extent(font, size, text);
  const ImVec2 pad{Ui(8.0f), Ui(2.0f)};
  const ImVec2 max{at.x + extent.x + 2.0f * pad.x,
                   at.y + extent.y + 2.0f * pad.y};
  Fill(draw, Knifed(Rect(at, max), seed, Ui(20.0f), Ui(1.2f)), block);
  Write(draw, font, size, {at.x + pad.x, at.y + pad.y}, color, text);
  return max;
}

IconInks OnInk(float hatched) {
  return {.body = kBone, .other = kRed, .cut = kInk, .hatched = hatched};
}

// Colored by hand, a little off the ink's lines.
void Colored(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
             ImU32 tint) {
  DrawSilhouette(draw, icon, {centre.x + Ui(1.8f), centre.y + Ui(1.4f)}, size,
                 tint, 0.0f);
  const float scale = size / 100.0f;
  uint32_t seed = 0;
  for (const Mark& mark : icon.marks) {
    const Path path = Placed(mark.path, centre, size);
    switch (mark.kind) {
      case Mark::Kind::kBody:
      case Mark::Kind::kOther:
      case Mark::Kind::kOver:
      case Mark::Kind::kOtherOver:
        Hatch(draw, path, 0.62f + 2.0f * kDown, 6.5f * scale, 26.0f * scale,
              3.4f * scale, ++seed, kInk);
        Stroke(draw, path, Even(4.2f * scale), kInk, true);
        break;
      case Mark::Kind::kHole:
        Fill(draw, path, kSheet);
        Stroke(draw, path, Even(3.6f * scale), kInk, true);
        break;
      case Mark::Kind::kLine:
        Stroke(draw, path, Even(mark.width * scale), kInk);
        break;
      case Mark::Kind::kFlick:
      case Mark::Kind::kNick:
        Stroke(draw, path, Tapering(mark.width * scale), kInk);
        break;
      case Mark::Kind::kScore:
        Stroke(draw, path, Swelling(mark.width * scale), kInk);
        break;
      case Mark::Kind::kRing:
        Stroke(draw, path, Even(mark.width * scale), kInk, true);
        break;
    }
  }
}

// The figure on its block, and how long until it's back.
void DrawFigure(ImDrawList* draw, const SkillSlot& slot, ImVec2 middle,
                float side, float lean, const Type& type) {
  if (slot.icon.empty()) {
    return;
  }
  const Icon& icon = IconNamed(slot.icon);
  const float size = side * 0.84f;
  if (slot.cooling <= 0.0f) {
    DrawIcon(draw, icon, middle, size, OnInk(side > Ui(70.0f) ? 9.0f : 12.0f),
             lean);
    return;
  }
  DrawIcon(draw, icon, middle, size,
           {.body = kUncut, .other = kUncut, .cut = kInk}, lean);
  const float half = side / 2.0f;
  draw->PushClipRect({middle.x - half, middle.y - half + side * slot.cooling},
                     {middle.x + half, middle.y + half}, true);
  DrawIcon(draw, icon, middle, size,
           {.body = kWaiting, .other = kWaiting, .cut = kInk}, lean);
  draw->PopClipRect();
  const std::string left =
      absl::StrCat(static_cast<int>(std::ceil(slot.seconds)));
  const float big = side * 0.64f;
  const ImVec2 extent = Extent(type.bold, big, left);
  WriteCut(draw, type.bold, big,
           {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, kOchre,
           kInk, Ui(4.0f), left);
}

void DrawSkill(ImDrawList* draw, const SkillSlot& slot, ImVec2 min, float side,
               uint32_t seed, const Type& type) {
  const float lean = 0.022f * (2.0f * Chance(seed + 3u) - 1.0f);
  Block(draw, min, {min.x + side, min.y + side}, seed, lean);
  DrawFigure(draw, slot, {min.x + side / 2.0f, min.y + side / 2.0f}, side, lean,
             type);
  const ImVec2 key = Extent(type.bold, Ui(15.0f), slot.key);
  const ImVec2 tag{min.x - Ui(4.0f), min.y - Ui(6.0f)};
  Fill(draw,
       Knifed(Rect(tag, {tag.x + key.x + Ui(9.0f), tag.y + key.y}), seed + 9u,
              Ui(8.0f), Ui(1.0f)),
       kBone);
  Write(draw, type.bold, Ui(15.0f), {tag.x + Ui(4.5f), tag.y}, kInk, slot.key);
}

void DrawFight(ImDrawList* draw, const View& view, const Type& type) {
  const float slot = Ui(62.0f);
  const float gap = Ui(8.0f);
  const float big = Ui(88.0f);
  const float row = 9.0f * slot + 8.0f * gap;
  const float left = (view.screen.x - big - Ui(12.0f) - row) / 2.0f;
  const float bottom = view.screen.y - Ui(34.0f);
  const float bar = left + big + Ui(12.0f);
  for (std::size_t i = 0; i < view.skills.size(); ++i) {
    const auto seed = static_cast<uint32_t>(400 + i * 37);
    if (i == 0) {
      DrawSkill(draw, view.skills[i], {left, bottom - big}, big, seed, type);
      continue;
    }
    DrawSkill(draw, view.skills[i],
              {bar + static_cast<float>(i - 1) * (slot + gap), bottom - slot},
              slot, seed, type);
  }
  const ImVec2 min{bar, bottom - slot - Ui(46.0f)};
  const ImVec2 max{bar + row, min.y + Ui(30.0f)};
  Meter(draw, min, max, view.you.share(), 77, kRed);
  Chatter(draw, min, max, 78);
  const std::string most = absl::StrCat("of ", view.you.most);
  const ImVec2 extent = Extent(type.bold, Ui(17.0f), most);
  Write(draw, type.bold, Ui(17.0f),
        {max.x - extent.x - Ui(10.0f), (min.y + max.y - extent.y) / 2.0f},
        kBone, most);
  const std::string health = absl::StrCat(view.you.health);
  const float huge = Ui(58.0f);
  const ImVec2 number = Extent(type.title, huge, health);
  WriteCut(draw, type.title, huge,
           {left + big - number.x + Ui(2.0f), max.y - number.y + Ui(8.0f)},
           kBone, kInk, Ui(5.0f), health);
  const ImVec2 under{bar, bottom + Ui(9.0f)};
  Meter(draw, under, {bar + row, under.y + Ui(9.0f)}, view.experience, 91,
        kOchre);
  Ribbon(draw, type.bold, Ui(16.0f), {left, bottom + Ui(3.0f)},
         absl::StrCat("Level ", view.you.level), 92);
}

void DrawTarget(ImDrawList* draw, const View& view, const Type& type) {
  const Target& target = view.target;
  const float wide = Ui(view.touch ? 300.0f : 440.0f);
  const float left =
      (view.screen.x - wide) / 2.0f + Ui(view.touch ? -4.0f : 38.0f);
  const float top = Ui(view.touch ? 10.0f : 26.0f);
  const float face = Ui(view.touch ? 74.0f : 104.0f);
  const ImVec2 middle{left - face * 0.52f, top + face * 0.52f};
  const Icon& icon = IconNamed(target.icon);
  DrawSilhouette(draw, icon, middle, face, kInk, Ui(6.0f), -0.06f);
  DrawIcon(draw, icon, middle, face, OnInk(5.5f), -0.06f);
  const float size = Ui(view.touch ? 32.0f : 44.0f);
  const ImVec2 name = Extent(type.title, size, target.who.name);
  const ImVec2 min{left + Ui(2.0f), top + name.y - Ui(1.0f)};
  const ImVec2 max{min.x + wide, min.y + Ui(21.0f)};
  Meter(draw, min, max, target.who.share(), 131, kRed);
  Chatter(draw, min, max, 133);
  WriteCut(draw, type.title, size, {left + Ui(8.0f), top}, kBone, kInk,
           Ui(5.0f), target.who.name);
  const std::string level = absl::StrCat("Level ", target.who.level);
  Ribbon(draw, type.bold, Ui(16.0f),
         {max.x - Extent(type.bold, Ui(16.0f), level).x - Ui(16.0f),
          min.y - Ui(23.0f)},
         level, 134);
  if (target.cast.empty()) {
    return;
  }
  const float y = max.y + Ui(8.0f);
  const ImVec2 end = Ribbon(draw, type.bold, Ui(18.0f), {left + Ui(6.0f), y},
                            target.cast, 135, kInk, kOchre);
  const float middle_y = (y + end.y) / 2.0f;
  const float reach = (max.x - end.x) * (1.0f - target.wound);
  Stroke(
      draw, Between({end.x + Ui(6.0f), middle_y}, {end.x + reach, middle_y}),
      [](float s) { return Ui(9.0f) * (1.0f - s); }, kInk);
  Stroke(
      draw,
      Between({end.x + Ui(6.0f), middle_y},
              {end.x + reach - Ui(8.0f), middle_y}),
      [](float s) { return Ui(6.0f) * (1.0f - s); }, kOchre);
}

void DrawParty(ImDrawList* draw, const View& view, const Type& type) {
  constexpr float kLow = 0.4f;
  float y = Ui(150.0f);
  uint32_t seed = 210;
  for (const Person& person : view.party) {
    const float x = Ui(26.0f);
    const float hood = Ui(46.0f);
    const bool low = person.share() < kLow;
    const Icon& icon = IconNamed("cloak");
    const ImVec2 middle{x + hood / 2.0f, y + hood / 2.0f};
    DrawSilhouette(draw, icon, middle, hood, kInk, Ui(3.0f));
    DrawIcon(draw, icon, middle, hood,
             {.body = person.cloth, .other = person.cloth, .cut = kInk});
    const float text = x + hood + Ui(8.0f);
    const ImVec2 end = Ribbon(draw, type.bold, Ui(18.0f), {text, y + Ui(2.0f)},
                              person.name, seed, kBone, low ? kRed : kInk);
    Meter(draw, {text, end.y + Ui(3.0f)},
          {text + Ui(158.0f), end.y + Ui(15.0f)}, person.share(), seed + 1u,
          kRed);
    y += Ui(62.0f);
    seed += 13;
  }
}

void DrawMap(ImDrawList* draw, const View& view, const Type& type) {
  const float side = Ui(view.touch ? 126.0f : 236.0f);
  const ImVec2 min{view.screen.x - side - Ui(26.0f) - view.notch,
                   Ui(view.touch ? 18.0f : 24.0f)};
  const ImVec2 max{min.x + side, min.y + side};
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  const auto sheet = [&](uint32_t seed, float lean) {
    return Turned(Knifed(Rect({min.x - Ui(9.0f), min.y - Ui(9.0f)},
                              {max.x + Ui(9.0f), max.y + Ui(9.0f)}),
                         seed, Ui(11.0f), Ui(2.2f)),
                  middle, lean);
  };
  Fill(draw, Moved(sheet(301, 0.03f), Ui(ImVec2{4.0f, 5.0f})),
       Faded(kInk, 0.75f));
  Fill(draw, sheet(302, -0.012f), kSheet);
  draw->PushClipRect(min, max, true);
  const Ground& ground = view.ground;
  const auto on = [&](float x, float z) {
    return OnMap(ground, min, max, x, z);
  };
  const Shore shore = ShoreOf(ground, min, max, 44);
  // Water is lines across it, thin where they end.
  const float row = Ui(5.0f);
  for (float y = min.y + row; y < max.y; y += row) {
    const auto wet = [&](float x) {
      return ground.height(
                 ground.x + (x - middle.x) / (side / 2.0f) * ground.around,
                 ground.z + (y - middle.y) / (side / 2.0f) * ground.around) <
             0.0f;
    };
    float from = -1.0f;
    for (float x = min.x; x <= max.x + 2.0f; x += Ui(3.0f)) {
      const bool here = x < max.x && wet(x);
      if (here && from < 0.0f) {
        from = x;
      } else if (!here && from >= 0.0f) {
        if (x - from > Ui(4.0f)) {
          Stroke(draw, Between({from, y}, {x - Ui(2.0f), y}, 5),
                 Swelling(Ui(2.2f)), kInk);
        }
        from = -1.0f;
      }
    }
  }
  for (const auto& [a, b] : shore.lines) {
    Stroke(draw, {a, b}, Even(Ui(2.4f)), kInk);
  }
  std::vector<ImVec2> planted;
  const float apart = Ui(view.touch ? 15.0f : 11.0f);
  for (const ImVec2 tree : ground.trees) {
    const ImVec2 at = on(tree.x, tree.y);
    if (at.x < min.x || at.x > max.x || at.y < min.y || at.y > max.y ||
        std::ranges::any_of(planted, [&](ImVec2 other) {
          return std::hypot(other.x - at.x, other.y - at.y) < apart;
        })) {
      continue;
    }
    planted.push_back(at);
  }
  std::ranges::sort(planted, {}, &ImVec2::y);
  for (const ImVec2 at : planted) {
    const float r = Ui(4.6f);
    const Path crown = {{at.x, at.y - 2.0f * r},
                        {at.x + r, at.y - 0.3f * r},
                        {at.x + 0.3f * r, at.y},
                        {at.x - r, at.y - 0.2f * r}};
    Fill(draw, crown, kInk);
    Stroke(
        draw,
        Between({at.x - 0.6f * r, at.y - 0.5f * r}, {at.x, at.y - 1.3f * r}, 3),
        Swelling(Ui(1.4f)), kSheet);
    Stroke(draw, {at, {at.x, at.y + 0.6f * r}}, Even(Ui(1.4f)), kInk);
  }
  for (const ImVec2 stake : ground.wall) {
    const ImVec2 at = on(stake.x, stake.y);
    Stroke(
        draw, Between({at.x, at.y + Ui(3.0f)}, {at.x, at.y - Ui(4.5f)}, 3),
        [](float s) { return Ui(1.5f) * (s < 0.6f ? 1.0f : 1.2f - s); }, kInk);
  }
  for (const Ground::House& house : ground.houses) {
    const ImVec2 at = on(house.x, house.z);
    const float r = Ui(house.tower ? 5.0f : 8.0f);
    const float tall = Ui(house.tower ? 13.0f : 6.0f);
    const ImVec2 low{at.x - r, at.y - tall / 2.0f};
    const ImVec2 high{at.x + r, at.y + tall / 2.0f};
    Fill(draw, Rect(low, high), kSheet);
    Stroke(draw, Rect(low, high), Even(Ui(1.6f)), kInk, true);
    Fill(draw,
         {{at.x, low.y - Ui(8.0f)},
          {high.x + Ui(2.5f), low.y},
          {low.x - Ui(2.5f), low.y}},
         house.tower ? kInk : kRed);
  }
  for (const Ground::Spot& spot : ground.spots) {
    const ImVec2 at = on(spot.x, spot.z);
    if (spot.what == "you") {
      const float c = std::sin(ground.heading);
      const float s = -std::cos(ground.heading);
      const float r = Ui(view.touch ? 9.0f : 11.0f);
      const Path arrow = Clockwise({{at.x + c * r, at.y + s * r},
                                    {at.x - c * r * 0.7f - s * r * 0.6f,
                                     at.y - s * r * 0.7f + c * r * 0.6f},
                                    {at.x - c * r * 0.3f, at.y - s * r * 0.3f},
                                    {at.x - c * r * 0.7f + s * r * 0.6f,
                                     at.y - s * r * 0.7f - c * r * 0.6f}});
      Stroke(draw, arrow, Even(Ui(5.0f)), kSheet, true);
      Fill(draw, arrow, kRed);
      Stroke(draw, arrow, Even(Ui(1.6f)), kInk, true);
    } else if (spot.what == "ally") {
      Fill(draw, Round(at, Ui(4.6f), 9), kInk);
      Fill(draw, Round(at, Ui(3.0f), 9), kOchre);
    } else if (spot.what == "player") {
      Fill(draw, Round(at, Ui(1.9f), 6), kInk);
    } else if (spot.what == "foe") {
      Fill(draw, Round(at, Ui(3.2f), 5), kRed);
    } else {
      const std::string name = spot.what == "target" ? "skull" : spot.what;
      DrawSilhouette(draw, IconNamed(name), at, Ui(20.0f), kSheet, Ui(2.0f));
      DrawIcon(draw, IconNamed(name), at, Ui(20.0f),
               {.body = kInk, .other = kRed, .cut = kSheet});
    }
  }
  draw->PopClipRect();
  if (view.touch) {
    return;
  }
  const ImVec2 north = Extent(type.bold, Ui(24.0f), "N");
  WriteCut(draw, type.bold, Ui(24.0f),
           {middle.x - north.x / 2.0f, min.y - Ui(7.0f)}, kInk, kSheet,
           Ui(4.0f), "N");
  const ImVec2 place = Extent(type.title, Ui(30.0f), ground.name);
  WriteCut(draw, type.title, Ui(30.0f),
           {max.x - place.x - Ui(4.0f), max.y - place.y * 0.45f}, kBone, kInk,
           Ui(4.5f), ground.name);
  float y = max.y + place.y * 0.5f + Ui(8.0f);
  const auto right = [&](ImFont* font, float size, const std::string& text,
                         uint32_t seed, ImU32 color) {
    const float wide = Extent(font, size, text).x + Ui(16.0f);
    y = Ribbon(draw, font, size, {max.x + Ui(8.0f) - wide, y}, text, seed,
               color)
            .y +
        Ui(2.0f);
  };
  if (const std::string crowd = CrowdLine(view.plates); !crowd.empty()) {
    right(type.text, Ui(17.0f), crowd, 320, kBone);
  }
  y += Ui(12.0f);
  uint32_t seed = 330;
  for (const Quest& quest : view.quests) {
    right(type.bold, Ui(19.0f), quest.name, seed, kOchre);
    right(type.text, Ui(17.0f),
          absl::StrCat(quest.done, " of ", quest.of, " ", quest.wanted),
          seed + 1u, kBone);
    y += Ui(6.0f);
    seed += 7;
  }
}

void DrawTalk(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  float y = view.screen.y - Ui(34.0f);
  uint32_t seed = 500;
  for (std::size_t i = view.chat.size(); i-- > 0;) {
    const Said& said = view.chat[i];
    const std::string who = absl::StrCat(said.who, "  ");
    const float name = Extent(type.bold, size, who).x;
    const ImVec2 words = Extent(type.text, size, said.text);
    const ImVec2 min{Ui(26.0f), y - words.y - Ui(4.0f)};
    Fill(draw,
         Knifed(Rect(min, {min.x + name + words.x + Ui(16.0f), y}), seed++,
                Ui(22.0f), Ui(1.2f)),
         Faded(kInk, 0.88f));
    const ImU32 color = said.how == Said::How::kParty     ? kOchre
                        : said.how == Said::How::kWhisper ? kRed
                                                          : kBone;
    Write(draw, type.bold, size, {min.x + Ui(8.0f), min.y + Ui(2.0f)}, color,
          who);
    Write(draw, type.text, size, {min.x + Ui(8.0f) + name, min.y + Ui(2.0f)},
          kBone, said.text);
    y = min.y - Ui(2.0f);
  }
}

void DrawCorner(ImDrawList* draw, const View& view, const Type& type) {
  const float side = Ui(38.0f);
  float x = view.screen.x - Ui(26.0f) - side;
  const float top = view.screen.y - Ui(34.0f) - side - Ui(18.0f);
  for (std::size_t i = view.menu.size(); i-- > 0;) {
    const MenuEntry& entry = view.menu[i];
    const ImVec2 middle{x + side / 2.0f, top + side / 2.0f};
    const Icon& icon = IconNamed(entry.icon);
    DrawSilhouette(draw, icon, middle, side, kInk, Ui(3.5f));
    DrawIcon(draw, icon, middle, side,
             {.body = entry.open ? kOchre : kBone, .other = kRed, .cut = kInk});
    const float key = Extent(type.bold, Ui(14.0f), entry.key).x;
    WriteCut(draw, type.bold, Ui(14.0f),
             {middle.x - key / 2.0f, top + side + Ui(2.0f)}, kBone, kInk,
             Ui(3.4f), entry.key);
    x -= side + Ui(16.0f);
  }
  float y = top - Ui(16.0f);
  uint32_t seed = 600;
  for (std::size_t i = view.events.size(); i-- > 0;) {
    const Event& event = view.events[i];
    const float size = Ui(18.0f);
    const ImVec2 words = Extent(type.text, size, event.text);
    const float right = view.screen.x - Ui(26.0f);
    const float picture = Ui(24.0f);
    const ImVec2 min{right - words.x - picture - Ui(22.0f),
                     y - words.y - Ui(4.0f)};
    Fill(draw, Knifed(Rect(min, {right, y}), seed++, Ui(22.0f), Ui(1.2f)),
         Faded(kInk, 0.88f));
    DrawIcon(draw, IconNamed(event.icon),
             {min.x + Ui(6.0f) + picture / 2.0f, (min.y + y) / 2.0f}, picture,
             {.body = event.tint, .other = kRed, .cut = kInk});
    Write(draw, type.text, size,
          {min.x + picture + Ui(13.0f), min.y + Ui(2.0f)}, kBone, event.text);
    y = min.y - Ui(2.0f);
  }
}

// Where a name would be under the rest of what's drawn.
std::vector<ImVec4> Taken(const View& view) {
  const ImVec2 screen = view.screen;
  const float in = view.notch;
  if (!view.touch) {
    return {{0.0f, Ui(140.0f), Ui(260.0f), Ui(400.0f)},
            {0.0f, screen.y - Ui(200.0f), Ui(300.0f), screen.y},
            {screen.x - Ui(290.0f), 0.0f, screen.x, Ui(420.0f)},
            {screen.x - Ui(340.0f), screen.y - Ui(200.0f), screen.x, screen.y},
            {screen.x / 2.0f - Ui(370.0f), screen.y - Ui(160.0f),
             screen.x / 2.0f + Ui(370.0f), screen.y},
            {screen.x / 2.0f - Ui(300.0f), 0.0f, screen.x / 2.0f + Ui(270.0f),
             Ui(130.0f)}};
  }
  std::vector<ImVec4> taken = {
      {0.0f, 0.0f, in + Ui(250.0f), Ui(170.0f)},
      {screen.x - in - Ui(270.0f), 0.0f, screen.x, Ui(160.0f)},
      {screen.x / 2.0f - Ui(240.0f), 0.0f, screen.x / 2.0f + Ui(170.0f),
       Ui(100.0f)}};
  const auto add = [&](const Thumbs::Disc& disc, float room) {
    taken.push_back({disc.centre.x - disc.radius - room,
                     disc.centre.y - disc.radius - room,
                     disc.centre.x + disc.radius + room,
                     disc.centre.y + disc.radius + room});
  };
  add(view.thumbs.attack, 0.0f);
  add(view.thumbs.page, 0.0f);
  add(view.thumbs.stick, Ui(20.0f));
  for (const Thumbs::Disc& disc : view.thumbs.skills) {
    add(disc, 0.0f);
  }
  return taken;
}

void DrawPlates(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  for (const ShownPlate& one :
       Settle(view.plates, type.bold, size, Taken(view))) {
    const Plate& plate = *one.plate;
    const ImVec2 at = plate.at;
    if (plate.kind == Plate::Kind::kTarget) {
      const Path wedge = Knifed({{at.x - Ui(13.0f), at.y - Ui(26.0f)},
                                 {at.x + Ui(13.0f), at.y - Ui(26.0f)},
                                 {at.x, at.y}},
                                700, Ui(8.0f), Ui(1.2f));
      Stroke(draw, wedge, Even(Ui(6.0f)), kInk, true);
      Fill(draw, wedge, kRed);
    } else if (plate.kind == Plate::Kind::kFoe) {
      Meter(draw, {at.x - Ui(30.0f), at.y - Ui(9.0f)}, {at.x + Ui(30.0f), at.y},
            plate.health, 710, kRed);
    } else if (one.named) {
      const float wide = Extent(type.bold, size, plate.name).x;
      WriteCut(draw, type.bold, size, {at.x - wide / 2.0f, at.y - size * 1.2f},
               plate.kind == Plate::Kind::kAlly ? kOchre : kBone, kInk,
               Ui(2.6f), plate.name);
    } else if (plate.kind == Plate::Kind::kPlayer) {
      Stroke(
          draw, Between({at.x, at.y - Ui(11.0f)}, at, 4),
          [](float s) { return Ui(4.4f) * (1.0f - s); }, kInk);
      Stroke(
          draw, Between({at.x, at.y - Ui(9.0f)}, {at.x, at.y - Ui(2.5f)}, 4),
          [](float s) { return Ui(2.2f) * (1.0f - s); }, kBone);
    }
  }
  for (const Hit& hit : view.hits) {
    const float tall = Ui(hit.heavy ? 46.0f : 28.0f);
    WriteCut(draw, type.title, tall, hit.at,
             hit.yours ? (hit.heavy ? kOchre : kBone) : kRed, kInk,
             Ui(hit.heavy ? 5.0f : 3.2f), hit.text);
  }
}

void Sheet(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed) {
  const ImVec2 middle{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  Fill(draw,
       Moved(Turned(Knifed(Rect(min, max), seed, Ui(16.0f), Ui(2.4f)), middle,
                    0.012f),
             Ui(ImVec2{6.0f, 8.0f})),
       Faded(kInk, 0.7f));
  Fill(draw,
       Turned(Knifed(Rect(min, max), seed + 1u, Ui(16.0f), Ui(2.4f)), middle,
              -0.007f),
       kUnder);
  Fill(draw, Knifed(Rect(min, max), seed + 2u, Ui(14.0f), Ui(2.0f)), kSheet);
}

// Held sideways, with a thumb at each side and less to read.
void DrawTouch(ImDrawList* draw, const View& view, const Type& type) {
  const float left = view.notch + Ui(20.0f);
  const float top = Ui(18.0f);
  const std::string health = absl::StrCat(view.you.health);
  const float size = Ui(46.0f);
  const ImVec2 number = Extent(type.title, size, health);
  const ImVec2 min{left + number.x + Ui(8.0f), top + Ui(8.0f)};
  const ImVec2 max{min.x + Ui(172.0f), min.y + Ui(24.0f)};
  Meter(draw, min, max, view.you.share(), 77, kRed);
  Chatter(draw, min, max, 78);
  WriteCut(draw, type.title, size, {left, (min.y + max.y - number.y) / 2.0f},
           kBone, kInk, Ui(4.5f), health);
  Meter(draw, {min.x, max.y + Ui(5.0f)}, {max.x, max.y + Ui(13.0f)},
        view.experience, 91, kOchre);
  float x = left;
  const float row = max.y + Ui(24.0f);
  const float hood = Ui(38.0f);
  uint32_t seed = 210;
  for (const Person& person : view.party) {
    const Icon& icon = IconNamed("cloak");
    const ImVec2 middle{x + hood / 2.0f, row + hood / 2.0f};
    DrawSilhouette(draw, icon, middle, hood,
                   person.share() < 0.4f ? kRed : kInk, Ui(3.0f));
    DrawIcon(draw, icon, middle, hood,
             {.body = person.cloth, .other = person.cloth, .cut = kInk});
    const float y = row + hood + Ui(3.0f);
    Meter(draw, {x - Ui(4.0f), y}, {x + hood + Ui(6.0f), y + Ui(10.0f)},
          person.share(), seed, kRed);
    x += hood + Ui(17.0f);
    seed += 13;
  }
  // What was said last, and what was picked up last.
  const float words = Ui(18.0f);
  if (!view.chat.empty()) {
    const Said& said = view.chat.back();
    const ImVec2 at{left, row + hood + Ui(24.0f)};
    const ImVec2 end =
        Ribbon(draw, type.bold, words, at, said.who, 501, kInk, kOchre);
    Ribbon(draw, type.text, words, {end.x, at.y}, said.text, 502);
  }
  const float disc = Ui(38.0f);
  x = view.screen.x - view.notch - Ui(26.0f + 126.0f + 28.0f) - disc;
  for (const std::string_view name : {"settings", "bag"}) {
    const ImVec2 middle{x + disc / 2.0f, top + Ui(18.0f)};
    DrawSilhouette(draw, IconNamed(name), middle, disc, kInk, Ui(4.0f));
    DrawIcon(draw, IconNamed(name), middle, disc,
             {.body = kBone, .other = kRed, .cut = kInk});
    x -= disc + Ui(20.0f);
  }
  const Thumbs& thumbs = view.thumbs;
  const auto disc_at = [&](const Thumbs::Disc& where, uint32_t k) {
    Fill(draw,
         Knifed(Round(where.centre, where.radius, 26), k, Ui(13.0f), Ui(1.6f)),
         kInk);
  };
  disc_at(thumbs.attack, 400);
  if (!view.skills.empty()) {
    DrawFigure(draw, view.skills.front(), thumbs.attack.centre,
               thumbs.attack.radius * 1.7f, 0.0f, type);
  }
  for (std::size_t i = 0;
       i < thumbs.skills.size() && i + 1 < view.skills.size(); ++i) {
    const Thumbs::Disc& where = thumbs.skills[i];
    disc_at(where, static_cast<uint32_t>(410 + i * 9));
    DrawFigure(draw, view.skills[i + 1], where.centre, where.radius * 1.72f,
               0.0f, type);
  }
  // The other skills are a page away.
  const ImVec2 page = thumbs.page.centre;
  disc_at(thumbs.page, 480);
  const float r = thumbs.page.radius;
  for (const float way : {-1.0f, 1.0f}) {
    Fill(draw,
         Clockwise({{page.x + way * r * 0.62f, page.y},
                    {page.x + way * r * 0.14f, page.y - r * 0.4f},
                    {page.x + way * r * 0.2f, page.y + r * 0.4f}}),
         way > 0.0f ? kBone : kUncut);
  }
  // A ring cut in four, whose cuts point the ways it goes.
  const ImVec2 rest = thumbs.stick.centre;
  const float reach = thumbs.stick.radius;
  Stroke(draw, Knifed(Round(rest, reach, 40), 490, Ui(14.0f), Ui(1.4f)),
         Even(Ui(13.0f)), Faded(kInk, 0.82f), true);
  for (int i = 0; i < 4; ++i) {
    const float a = kDown * static_cast<float>(i);
    const ImVec2 way{std::cos(a), std::sin(a)};
    const auto on = [&](float along, float over) {
      return ImVec2{rest.x + way.x * along - way.y * over,
                    rest.y + way.y * along + way.x * over};
    };
    Fill(draw,
         Clockwise({on(reach + Ui(13.0f), 0.0f), on(reach - Ui(4.0f), Ui(9.0f)),
                    on(reach - Ui(4.0f), -Ui(9.0f))}),
         kBone);
  }
  const Thumbs::Disc knob{
      {rest.x + thumbs.pushed.x * reach, rest.y + thumbs.pushed.y * reach},
      reach * 0.38f};
  Fill(draw,
       Knifed(Round(knob.centre, knob.radius + Ui(4.0f), 24), 491, Ui(12.0f),
              Ui(1.4f)),
       kInk);
  const Path top_of =
      Knifed(Round(knob.centre, knob.radius, 24), 492, Ui(12.0f), Ui(1.2f));
  Fill(draw, top_of, kBone);
  Hatch(draw, top_of, 0.62f, Ui(6.0f), knob.radius * 0.8f, Ui(3.0f), 493, kInk);
}

// The land the quests are in, as a broadsheet has a picture over its story.
void Headpiece(ImDrawList* draw, ImVec2 min, ImVec2 max) {
  const float wide = max.x - min.x;
  const float tall = max.y - min.y;
  Fill(draw, Knifed(Rect(min, max), 940, Ui(14.0f), Ui(1.6f)), kInk);
  draw->PushClipRect({min.x + Ui(5.0f), min.y + Ui(5.0f)},
                     {max.x - Ui(5.0f), max.y - Ui(5.0f)}, true);
  const auto at = [&](float x, float y) {
    return ImVec2{min.x + x * wide, min.y + y * tall};
  };
  const ImVec2 crater = at(0.6f, 0.3f);
  // The sky's cut away in rays, from the fire outwards.
  constexpr int kRays = 46;
  for (int i = 0; i < kRays; ++i) {
    const auto k = static_cast<uint32_t>(950 + i * 3);
    const float a = -3.3f + 3.5f * (static_cast<float>(i) + 0.4f * Chance(k)) /
                                static_cast<float>(kRays);
    const float from = tall * (0.16f + 0.16f * Chance(k + 1u));
    const float to = tall * (0.75f + 1.6f * Chance(k + 2u));
    const ImVec2 way{std::cos(a), std::sin(a)};
    Stroke(draw,
           Between({crater.x + way.x * from, crater.y + way.y * from},
                   {crater.x + way.x * to, crater.y + way.y * to}),
           Swelling(Ui(4.4f)), i % 5 == 2 ? kOchre : kBone);
  }
  const Path mountain = {at(0.3f, 1.02f),  at(0.43f, 0.72f),  at(0.5f, 0.5f),
                         at(0.555f, 0.3f), at(0.58f, 0.35f),  at(0.61f, 0.31f),
                         at(0.64f, 0.34f), at(0.655f, 0.29f), at(0.71f, 0.52f),
                         at(0.79f, 0.7f),  at(0.95f, 1.02f)};
  Stroke(draw, mountain, Even(Ui(7.0f)), kInk, true);
  Fill(draw, mountain, kBone);
  const Path shaded = {at(0.61f, 0.31f), at(0.64f, 0.34f), at(0.655f, 0.29f),
                       at(0.71f, 0.52f), at(0.79f, 0.7f),  at(0.95f, 1.02f),
                       at(0.66f, 1.02f), at(0.64f, 0.7f)};
  Fill(draw, shaded, kInk);
  Hatch(draw, shaded, 1.25f, Ui(7.0f), Ui(64.0f), Ui(3.4f), 960, kBone);
  Hatch(draw, mountain, 1.9f, Ui(9.0f), Ui(58.0f), Ui(4.0f), 961, kInk);
  for (const Path& run :
       {Path{at(0.6f, 0.32f), at(0.605f, 0.5f), at(0.58f, 0.64f),
             at(0.6f, 0.8f), at(0.585f, 0.95f)},
        Path{at(0.635f, 0.34f), at(0.65f, 0.48f), at(0.69f, 0.62f),
             at(0.685f, 0.78f)}}) {
    Stroke(draw, run, Swelling(Ui(13.0f)), kInk);
    Stroke(draw, run, Swelling(Ui(8.5f)), kRed);
  }
  const Path hill = {at(-0.02f, 0.86f), at(0.12f, 0.78f), at(0.3f, 0.85f),
                     at(0.5f, 0.9f),    at(0.72f, 0.82f), at(0.88f, 0.86f),
                     at(1.02f, 0.78f),  at(1.02f, 1.1f),  at(-0.02f, 1.1f)};
  Fill(draw, hill, kInk);
  Stroke(draw, {hill[0], hill[1], hill[2], hill[3], hill[4], hill[5], hill[6]},
         Swelling(Ui(3.0f)), kBone);
  Hatch(draw, hill, 1.35f, Ui(9.0f), Ui(20.0f), Ui(3.6f), 962, kBone);
  // One of them has got as far as the hill.
  const ImVec2 head = at(0.865f, 0.6f);
  DrawSilhouette(draw, IconNamed("skull"), head, tall * 0.52f, kInk, Ui(5.0f),
                 0.12f);
  DrawIcon(draw, IconNamed("skull"), head, tall * 0.52f, OnInk(8.0f), 0.12f);
  draw->PopClipRect();
}

void Rule(ImDrawList* draw, float left, float right, float y, uint32_t seed) {
  Path line;
  constexpr int kPoints = 14;
  for (int i = 0; i <= kPoints; ++i) {
    const float s = static_cast<float>(i) / kPoints;
    line.push_back(
        {left + (right - left) * s, y + Ui(0.9f) * Drift(s * 6.0f, seed)});
  }
  Stroke(draw, line, Swelling(Ui(2.6f)), kInk);
}

}  // namespace

void DrawWoodcutHud(ImDrawList* draw, const View& view, const Type& type) {
  DrawPlates(draw, view, type);
  if (view.touch) {
    DrawMap(draw, view, type);
    DrawTarget(draw, view, type);
    DrawTouch(draw, view, type);
    return;
  }
  DrawParty(draw, view, type);
  DrawMap(draw, view, type);
  DrawTalk(draw, view, type);
  DrawCorner(draw, view, type);
  DrawTarget(draw, view, type);
  DrawFight(draw, view, type);
}

void DrawWoodcutBag(ImDrawList* draw, const View& view, const Type& type,
                    ImVec2 at) {
  constexpr int kColumns = 6;
  const float cell = Ui(80.0f);
  const int rows = (view.places + kColumns - 1) / kColumns;
  const float foot = Ui(136.0f);
  const ImVec2 max{
      at.x + kColumns * cell + Ui(44.0f),
      at.y + Ui(70.0f) + static_cast<float>(rows) * cell + Ui(28.0f) + foot};
  Sheet(draw, at, max, 800);
  const float left = at.x + Ui(22.0f);
  const float right = max.x - Ui(22.0f);
  // Its name's block goes over the sheet's edge, and runs out in cuts.
  const float size = Ui(54.0f);
  const ImVec2 name = Extent(type.title, size, "Bag");
  const ImVec2 min{at.x - Ui(16.0f), at.y - Ui(20.0f)};
  const ImVec2 to{min.x + name.x + Ui(52.0f), min.y + Ui(72.0f)};
  Fill(draw, Cut(min, to, 804, -0.02f), kInk);
  const float row = Ui(8.0f);
  uint32_t k = 805;
  for (float y = min.y + row; y < to.y - row * 0.5f; y += row, ++k) {
    Stroke(
        draw,
        Between({to.x - Ui(3.0f), y},
                {to.x + Ui(14.0f + 40.0f * Chance(k)), y - Ui(1.0f)}, 4),
        [row](float s) { return 0.44f * row * (1.0f - s); }, kInk);
  }
  Write(draw, type.title, size,
        {min.x + Ui(26.0f), (min.y + to.y - name.y) / 2.0f}, kBone, "Bag");
  const std::string gold = absl::StrCat(view.gold);
  const float coins = Extent(type.bold, Ui(26.0f), gold).x;
  Write(draw, type.bold, Ui(26.0f), {right - coins, at.y + Ui(18.0f)}, kInk,
        gold);
  Colored(draw, IconNamed("coin"),
          {right - coins - Ui(24.0f), at.y + Ui(33.0f)}, Ui(32.0f), kOchre);
  const float top = at.y + Ui(68.0f);
  for (int i = 0; i < view.places; ++i) {
    const float x = left + static_cast<float>(i % kColumns) * cell;
    const float y = top + static_cast<float>(i / kColumns) * cell;
    const ImVec2 middle{x + cell / 2.0f, y + cell / 2.0f};
    if (static_cast<std::size_t>(i) >= view.bag.size()) {
      Stroke(draw,
             Between({middle.x - Ui(6.0f), middle.y + Ui(1.0f)},
                     {middle.x + Ui(6.0f), middle.y - Ui(1.0f)}, 4),
             Swelling(Ui(2.6f)), Faded(kInk, 0.4f));
      continue;
    }
    const Stack& stack = view.bag[static_cast<std::size_t>(i)];
    if (i == view.pointed) {
      Fill(draw,
           Cut({x + Ui(3.0f), y + Ui(3.0f)},
               {x + cell - Ui(3.0f), y + cell - Ui(3.0f)}, 820),
           Mixed(kSheet, kOchre, 0.7f));
    }
    Colored(draw, IconNamed(stack.icon), middle, Ui(60.0f), stack.tint);
    if (stack.count > 1) {
      const std::string count = absl::StrCat(stack.count);
      const ImVec2 extent = Extent(type.bold, Ui(20.0f), count);
      WriteCut(draw, type.bold, Ui(20.0f),
               {x + cell - extent.x - Ui(5.0f), y + cell - extent.y}, kInk,
               kSheet, Ui(2.6f), count);
    }
  }
  const float low = max.y - foot - Ui(14.0f);
  Fill(draw,
       Knifed(Rect({at.x + Ui(14.0f), low},
                   {max.x - Ui(14.0f), max.y - Ui(14.0f)}),
              830, Ui(14.0f), Ui(1.6f)),
       kInk);
  if (view.pointed < 0 ||
      static_cast<std::size_t>(view.pointed) >= view.bag.size()) {
    return;
  }
  const Stack& stack = view.bag[static_cast<std::size_t>(view.pointed)];
  const float big = Ui(116.0f);
  DrawIcon(draw, IconNamed(stack.icon),
           {left + Ui(6.0f) + big / 2.0f, low + foot / 2.0f}, big,
           {.body = stack.tint,
            .other = Mixed(stack.tint, kBone, 0.55f),
            .cut = kInk,
            .hatched = 6.0f});
  const float text = left + big + Ui(26.0f);
  float y = low + Ui(20.0f);
  Write(draw, type.title, Ui(38.0f), {text, y}, kBone, stack.name);
  y += Ui(50.0f);
  for (const std::string& line : stack.lines) {
    Write(draw, type.text, Ui(22.0f), {text, y}, kBone, line);
    y += Ui(26.0f);
  }
}

void DrawWoodcutQuests(ImDrawList* draw, const View& view, const Type& type,
                       ImVec2 at) {
  if (view.quests.empty()) {
    return;
  }
  const ImVec2 max{at.x + Ui(560.0f), at.y + Ui(642.0f)};
  Sheet(draw, at, max, 900);
  const float left = at.x + Ui(26.0f);
  const float right = max.x - Ui(26.0f);
  const ImVec2 picture{at.x + Ui(14.0f), at.y + Ui(14.0f)};
  const ImVec2 under{max.x - Ui(14.0f), at.y + Ui(204.0f)};
  Headpiece(draw, picture, under);
  WriteCut(draw, type.title, Ui(62.0f),
           {picture.x + Ui(16.0f), picture.y + Ui(4.0f)}, kBone, kInk, Ui(9.0f),
           "Quests");
  float y = under.y + Ui(12.0f);
  const auto tally = [&](const Quest& quest, float from) {
    float x = from + Ui(5.0f);
    for (int i = 0; i < quest.of; ++i) {
      const ImVec2 up{x + Ui(3.0f), y};
      const ImVec2 down{x, y + Ui(32.0f)};
      Stroke(draw, Between(up, down), Swelling(Ui(9.0f)), kInk);
      if (i >= quest.done) {
        Stroke(draw,
               Between({up.x, up.y + Ui(3.0f)}, {down.x, down.y - Ui(3.0f)}),
               Swelling(Ui(5.0f)), kSheet);
      }
      x += Ui(17.0f);
    }
    Write(draw, type.read, Ui(22.0f), {x + Ui(8.0f), y + Ui(3.0f)}, kInk,
          absl::StrCat(quest.done, " of ", quest.of, " ", quest.wanted));
  };
  const Quest& quest = view.quests.front();
  Write(draw, type.title, Ui(40.0f), {left, y}, kInk, quest.name);
  y += Ui(48.0f);
  Write(draw, type.read, Ui(19.0f), {left, y}, kRed,
        absl::StrCat("asked by the ", quest.giver));
  y += Ui(36.0f);
  const std::string first = quest.text.substr(0, 1);
  const ImVec2 letter = Extent(type.bold, Ui(70.0f), first);
  const ImVec2 block{left, y + Ui(3.0f)};
  const ImVec2 edge{block.x + Ui(66.0f), block.y + Ui(66.0f)};
  const Path cut = Cut(block, edge, 910);
  Fill(draw, cut, kInk);
  Hatch(draw, cut, 0.8f, Ui(6.0f), Ui(20.0f), Ui(2.6f), 911, kSheet);
  WriteCut(draw, type.bold, Ui(70.0f),
           {(block.x + edge.x - letter.x) / 2.0f,
            (block.y + edge.y - letter.y) / 2.0f},
           kBone, kInk, Ui(4.0f), first);
  const float size = std::round(Ui(22.0f));
  const float line = Ui(27.0f);
  const char* words = quest.text.c_str() + 1;
  const char* end = quest.text.c_str() + quest.text.size();
  while (words < end) {
    const float x = y + line * 0.5f < edge.y ? edge.x + Ui(8.0f) : left;
    const char* stop =
        type.read->CalcWordWrapPosition(size, words, end, right - x);
    if (stop == words) {
      ++stop;
    }
    Write(draw, type.read, size, {x, y}, kInk, std::string(words, stop));
    words = stop;
    while (words < end && *words == ' ') {
      ++words;
    }
    y += line;
  }
  y = std::max(y, edge.y) + Ui(18.0f);
  tally(quest, left);
  y += Ui(48.0f);
  float x = left;
  for (const Stack& prize : quest.prizes) {
    Colored(draw, IconNamed(prize.icon), {x + Ui(26.0f), y + Ui(26.0f)},
            Ui(52.0f), prize.tint);
    const std::string name = prize.count > 1
                                 ? absl::StrCat(prize.count, " ", prize.name)
                                 : prize.name;
    Write(draw, type.read, Ui(21.0f), {x + Ui(62.0f), y + Ui(13.0f)}, kInk,
          name);
    x += Ui(84.0f) + Extent(type.read, Ui(21.0f), name).x;
  }
  Write(draw, type.read, Ui(21.0f), {x, y + Ui(13.0f)}, kInk,
        absl::StrCat(quest.experience, " experience"));
  y += Ui(70.0f);
  for (std::size_t i = 1; i < view.quests.size(); ++i) {
    Rule(draw, left, right, y, static_cast<uint32_t>(920 + i));
    y += Ui(14.0f);
    const Quest& other = view.quests[i];
    Write(draw, type.title, Ui(30.0f), {left, y}, kInk, other.name);
    y += Ui(44.0f);
    tally(other, left);
    y += Ui(52.0f);
  }
}

}  // namespace nanommo::looks
