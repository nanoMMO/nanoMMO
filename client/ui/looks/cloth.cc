#include "client/ui/looks/cloth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"

#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/view.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr ImU32 kCharcoal = IM_COL32(45, 39, 36, 255);
constexpr ImU32 kPitch = IM_COL32(24, 20, 19, 255);
constexpr ImU32 kThread = IM_COL32(239, 227, 200, 255);
constexpr ImU32 kUndyed = IM_COL32(217, 203, 174, 255);
constexpr ImU32 kBrick = IM_COL32(158, 56, 42, 255);
constexpr ImU32 kMustard = IM_COL32(198, 148, 48, 255);
constexpr ImU32 kNavy = IM_COL32(44, 60, 88, 255);
constexpr ImU32 kForest = IM_COL32(48, 78, 56, 255);
constexpr ImU32 kOlive = IM_COL32(112, 110, 58, 255);
constexpr ImU32 kTeal = IM_COL32(44, 98, 102, 255);
constexpr ImU32 kRust = IM_COL32(170, 86, 44, 255);
constexpr ImU32 kCanvas = IM_COL32(116, 94, 66, 255);
constexpr ImU32 kCanvasDark = IM_COL32(70, 56, 41, 255);
constexpr float kPi = std::numbers::pi_v<float>;

ImU32 Darker(ImU32 color, float by) {
  return Mixed(color, IM_COL32(12, 9, 8, 255), by);
}

ImU32 Dye(std::size_t which) {
  constexpr std::array<ImU32, 7> dyes = {kBrick, kNavy,  kRust, kForest,
                                         kTeal,  kOlive, kNavy};
  return dyes[which % dyes.size()];
}

float Light(ImU32 color) {
  return 0.3f * static_cast<float>(color & 0xFF) +
         0.6f * static_cast<float>((color >> 8) & 0xFF) +
         0.1f * static_cast<float>((color >> 16) & 0xFF);
}

ImU32 ThreadOn(ImU32 cloth) { return Light(cloth) > 150.0f ? kPitch : kThread; }

// A piece with its thickness under it, and what it shades below that.
void Felt(ImDrawList* draw, const Path& path, ImU32 color, float thick = 3.0f) {
  Fill(draw, Moved(path, Ui(ImVec2{2.0f, thick + 3.0f})),
       IM_COL32(0, 0, 0, 80));
  Fill(draw, Moved(path, {0.0f, Ui(thick)}), Darker(color, 0.5f));
  Fill(draw, path, color);
}

// Loose threads along a cut end.
void Fray(ImDrawList* draw, ImVec2 from, ImVec2 to, float out, uint32_t seed,
          ImU32 color) {
  const float length = std::hypot(to.x - from.x, to.y - from.y);
  const ImVec2 along{(to.x - from.x) / length, (to.y - from.y) / length};
  const ImVec2 away{along.y, -along.x};
  const auto at = [&](float down, float over) {
    return ImVec2{from.x + along.x * down + away.x * over,
                  from.y + along.y * down + away.y * over};
  };
  uint32_t k = seed;
  for (float down = Ui(1.2f); down < length;
       down += Ui(2.0f + 1.0f * Chance(k))) {
    ++k;
    const float reach = out * (0.3f + 0.7f * Chance(k + 500u));
    const float lean = Ui(3.0f) * (2.0f * Chance(k + 900u) - 1.0f);
    Stroke(draw,
           {at(down, -Ui(1.0f)), at(down + 0.05f * lean, reach * 0.35f),
            at(down + 0.3f * lean, reach * 0.7f), at(down + lean, reach)},
           Tapering(Ui(2.6f)), Mixed(color, kPitch, 0.3f * Chance(k + 70u)));
  }
}

// The cloth face's own space is too thin for small words.
std::string Spaced(const std::string& text) {
  return absl::StrReplaceAll(text, {{" ", "  "}});
}

// Two edges that hang, from left to right.
Path Band(float left, float right, const std::function<float(float)>& top,
          const std::function<float(float)>& bottom, int steps = 26) {
  Path path;
  for (int i = 0; i <= steps; ++i) {
    const float x = left + (right - left) * static_cast<float>(i) /
                               static_cast<float>(steps);
    path.push_back({x, top(x)});
  }
  for (int i = steps; i >= 0; --i) {
    const float x = left + (right - left) * static_cast<float>(i) /
                               static_cast<float>(steps);
    path.push_back({x, bottom(x)});
  }
  return path;
}

void Sewn(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
          ImU32 body, ImU32 other, ImU32 ground, float turn = 0.0f) {
  DrawSilhouette(draw, icon, {centre.x, centre.y + Ui(2.0f)}, size,
                 Darker(ground, 0.55f), Ui(0.4f), turn);
  DrawIcon(draw, icon, centre, size,
           {.body = body, .other = other, .cut = Darker(ground, 0.2f)}, turn);
}

void Loose(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
           const std::string& text) {
  WriteCut(draw, font, size, at, color, Faded(kPitch, 0.55f), Ui(1.8f), text);
}

// Its hem is sewn round as it cools, a stitch at a time.
void Patch(ImDrawList* draw, const SkillSlot& slot, ImVec2 middle, float side,
           float lean, ImU32 dye, uint32_t seed, const Type& type) {
  const float half = side / 2.0f;
  const auto uneven = [&](uint32_t k) {
    return Ui(3.0f) * (2.0f * Chance(seed + k) - 1.0f);
  };
  const Path corners = {
      {middle.x - half + uneven(1), middle.y - half + uneven(2)},
      {middle.x + half + uneven(3), middle.y - half + uneven(4)},
      {middle.x + half + uneven(5), middle.y + half + uneven(6)},
      {middle.x - half + uneven(7), middle.y + half + uneven(8)}};
  const Path shape =
      Turned(Sheared(corners, seed, Ui(34.0f), Ui(1.3f)), middle, lean);
  const bool cooling = slot.cooling > 0.0f;
  const ImU32 cloth = cooling ? Mixed(dye, kCharcoal, 0.72f) : dye;
  Felt(draw, shape, cloth);
  const Path hem = Turned(Grown(corners, -Ui(5.5f)), middle, lean);
  Stitches(draw, hem, true, Ui(6.5f), Ui(4.0f), Ui(2.3f), seed, kThread,
           1.0f - slot.cooling, Darker(cloth, 0.55f));
  if (!slot.icon.empty()) {
    Sewn(draw, IconNamed(slot.icon), middle, side * 0.66f,
         cooling ? Mixed(kUndyed, cloth, 0.72f) : kUndyed,
         cooling ? Mixed(kMustard, cloth, 0.72f) : kMustard, cloth, lean);
  }
  if (cooling) {
    const std::string left =
        absl::StrCat(static_cast<int>(std::ceil(slot.seconds)));
    const float size = side * 0.56f;
    const ImVec2 extent = Extent(type.title, size, left);
    Loose(draw, type.title, size,
          {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, kThread,
          left);
  }
}

// A woven tape with a word on it, turned over at its ends.
void Tape(ImDrawList* draw, ImVec2 at, const std::string& text, ImFont* font,
          float size, float lean, uint32_t seed, ImU32 cloth = kUndyed) {
  const ImVec2 extent = Extent(font, size, text);
  const ImVec2 max{at.x + extent.x + Ui(18.0f), at.y + extent.y + Ui(3.0f)};
  const ImVec2 middle{(at.x + max.x) / 2.0f, (at.y + max.y) / 2.0f};
  Felt(draw,
       Turned(Sheared(Rect(at, max), seed, Ui(40.0f), Ui(0.8f)), middle, lean),
       cloth, 2.0f);
  for (const float x : {at.x + Ui(4.0f), max.x - Ui(4.0f)}) {
    Stitches(
        draw,
        Turned({{x, at.y + Ui(3.0f)}, {x, max.y - Ui(3.0f)}}, middle, lean),
        false, Ui(4.5f), Ui(3.0f), Ui(1.7f), seed, kBrick);
  }
  Write(draw, font, size, {at.x + Ui(9.0f), at.y + Ui(1.0f)}, ThreadOn(cloth),
        text);
}

void DrawFight(ImDrawList* draw, const View& view, const Type& type) {
  const float slot = Ui(64.0f);
  const float gap = Ui(13.0f);
  const float big = Ui(82.0f);
  const float row = big + gap + 9.0f * slot + 8.0f * gap;
  const float left = (view.screen.x - row) / 2.0f;
  const float right = left + row;
  const float middle = view.screen.x / 2.0f;
  const float base = view.screen.y - Ui(82.0f);
  const float half = row / 2.0f + Ui(60.0f);
  // The strap hangs from its two ends.
  const auto sag = [&](float x) {
    const float t = (x - middle) / half;
    return base - Ui(16.0f) * t * t;
  };
  const auto lean = [&](float x) {
    return -2.0f * Ui(16.0f) * (x - middle) / (half * half);
  };
  const float from = left - Ui(34.0f);
  const float to = right + Ui(34.0f);
  const float deep = Ui(44.0f);
  Path strap = Band(
      from, to, [&](float x) { return sag(x) - deep; },
      [&](float x) { return sag(x) + deep + Ui(6.0f); });
  strap.push_back({from + Ui(16.0f), sag(from)});
  strap.insert(strap.begin() + 27, {to - Ui(16.0f), sag(to)});
  Felt(draw, strap, kCharcoal, 4.0f);
  // Experience, along the hem.
  Path hem;
  for (int i = 0; i <= 40; ++i) {
    const float x =
        from + Ui(24.0f) + (to - from - Ui(48.0f)) * static_cast<float>(i) / 40;
    hem.push_back({x, sag(x) + deep - Ui(2.0f)});
  }
  Stitches(draw, hem, false, Ui(9.0f), Ui(5.0f), Ui(3.0f), 21, kMustard,
           view.experience, IM_COL32(14, 11, 10, 255));
  const Path along = Resampled(hem, false, Ui(8.0f));
  const ImVec2 eye = along[static_cast<std::size_t>(
      view.experience * static_cast<float>(along.size() - 1))];
  const float way = lean(eye.x) - 0.12f;
  Stroke(
      draw,
      Between({eye.x + Ui(2.0f), eye.y}, {eye.x + Ui(38.0f) * std::cos(way),
                                          eye.y + Ui(38.0f) * std::sin(way)}),
      [](float s) { return Ui(2.1f) * (s < 0.1f ? 0.7f : 1.0f - 0.85f * s); },
      IM_COL32(214, 218, 222, 255));
  float x = left;
  for (std::size_t i = 0; i < view.skills.size(); ++i) {
    const float side = i == 0 ? big : slot;
    const ImVec2 centre{x + side / 2.0f, sag(x + side / 2.0f) - Ui(6.0f)};
    const auto seed = static_cast<uint32_t>(30 + i * 19);
    Patch(draw, view.skills[i], centre, side,
          lean(centre.x) + 0.05f * (2.0f * Chance(seed) - 1.0f), Dye(i), seed,
          type);
    const float key = Extent(type.bold, Ui(15.0f), view.skills[i].key).x;
    Tape(draw,
         {centre.x - key / 2.0f - Ui(9.0f), centre.y - side / 2.0f - Ui(13.0f)},
         view.skills[i].key, type.bold, Ui(15.0f), lean(centre.x), seed + 4u);
    x += side + gap;
  }
  // Health, on a band of its own over the strap.
  const float tall = Ui(38.0f);
  const float lift = deep + Ui(34.0f);
  const auto over = [&](float at) { return sag(at) - lift - tall; };
  const auto under = [&](float at) { return sag(at) - lift; };
  const float a = left + Ui(10.0f);
  const float b = right - Ui(10.0f);
  Felt(draw, Sheared(Band(a, b, over, under, 12), 61, Ui(60.0f), Ui(1.0f)),
       kPitch);
  const float end = a + Ui(6.0f) + (b - a - Ui(12.0f)) * view.you.share();
  const Path red = Band(
      a + Ui(6.0f), end, [&](float at) { return over(at) + Ui(4.0f); },
      [&](float at) { return under(at) - Ui(4.0f); }, 14);
  Fray(draw, {end, over(end) + Ui(4.0f)}, {end, under(end) - Ui(4.0f)},
       Ui(16.0f), 63, kBrick);
  Fill(draw, red, kBrick);
  Path seam;
  for (int i = 0; i <= 20; ++i) {
    const float at =
        a + Ui(86.0f) + (end - a - Ui(98.0f)) * static_cast<float>(i) / 20;
    seam.push_back({at, over(at) + Ui(8.5f)});
  }
  Stitches(draw, seam, false, Ui(7.0f), Ui(5.0f), Ui(2.2f), 64, kThread);
  const std::string health = absl::StrCat(view.you.health);
  const float size = Ui(32.0f);
  const float y = (over(a + Ui(60.0f)) + under(a + Ui(60.0f))) / 2.0f;
  Write(
      draw, type.title, size,
      {a + Ui(18.0f), y - Extent(type.title, size, health).y / 2.0f - Ui(1.0f)},
      kThread, health);
  const std::string most = absl::StrCat("of  ", view.you.most);
  const ImVec2 extent = Extent(type.bold, Ui(18.0f), most);
  Write(draw, type.bold, Ui(18.0f),
        {b - extent.x - Ui(16.0f),
         (over(b) + under(b) - extent.y) / 2.0f + Ui(3.0f)},
        Mixed(kUndyed, kPitch, 0.25f), most);
}

void DrawTarget(ImDrawList* draw, const View& view, const Type& type) {
  const Target& target = view.target;
  const float middle = view.screen.x / 2.0f;
  const float half = Ui(224.0f);
  const float side = Ui(84.0f);
  const float deep = Ui(158.0f);
  // A banner over the top of the screen, cut to a point under the skull.
  const float point = middle - half * 0.62f;
  const float broad = Ui(54.0f);
  const Path cut = {
      {middle - half, -Ui(8.0f)},       {middle + half, -Ui(8.0f)},
      {middle + half - Ui(4.0f), side}, {middle + half * 0.5f, side + Ui(9.0f)},
      {point + broad, side + Ui(6.0f)}, {point, deep},
      {point - broad, side + Ui(6.0f)}, {middle - half + Ui(4.0f), side}};
  Felt(draw, Sheared(cut, 81, Ui(50.0f), Ui(1.6f)), kCharcoal, 4.0f);
  for (const float at : {-0.86f, -0.2f, 0.32f, 0.84f}) {
    const float x = middle + half * at;
    Stroke(draw, Between({x, -Ui(4.0f)}, {x - Ui(10.0f) * at, side}),
           Swelling(Ui(24.0f)), Faded(kPitch, 0.38f));
  }
  Path hem = Grown(cut, -Ui(7.0f));
  hem = {hem[2], hem[3], hem[4], hem[5], hem[6], hem[7]};
  Stitches(draw, hem, false, Ui(8.0f), Ui(6.0f), Ui(2.4f), 82, kMustard);
  Sewn(draw, IconNamed(target.icon), {point, Ui(66.0f)}, Ui(88.0f), kUndyed,
       kUndyed, kCharcoal, -0.05f);
  const float a = point + Ui(56.0f);
  const float b = middle + half - Ui(22.0f);
  Write(draw, type.title, Ui(32.0f), {a, Ui(7.0f)}, kThread, target.who.name);
  const std::string level = absl::StrCat("Level  ", target.who.level);
  const float small = Ui(17.0f);
  Write(draw, type.bold, small,
        {b - Extent(type.bold, small, level).x, Ui(20.0f)},
        Mixed(kUndyed, kCharcoal, 0.3f), level);
  const float y = Ui(48.0f);
  const float tall = Ui(22.0f);
  Fill(draw, Sheared(Rect({a, y}, {b, y + tall}), 84, Ui(50.0f), Ui(0.9f)),
       kPitch);
  const float end = a + Ui(3.0f) + (b - a - Ui(6.0f)) * target.who.share();
  Fray(draw, {end, y + Ui(3.0f)}, {end, y + tall - Ui(3.0f)}, Ui(12.0f), 85,
       kBrick);
  Fill(draw, Rect({a + Ui(3.0f), y + Ui(3.0f)}, {end, y + tall - Ui(3.0f)}),
       kBrick);
  if (target.cast.empty()) {
    return;
  }
  const float row = side + Ui(22.0f);
  const float words = Extent(type.title, Ui(21.0f), target.cast).x + Ui(18.0f);
  Tape(draw, {a, row}, target.cast, type.title, Ui(21.0f), -0.012f, 86,
       kMustard);
  const float from = a + words + Ui(12.0f);
  Felt(draw,
       Sheared(Rect({from - Ui(8.0f), row + Ui(4.0f)},
                    {b + Ui(6.0f), row + Ui(25.0f)}),
               88, Ui(50.0f), Ui(1.0f)),
       kCharcoal, 2.0f);
  Stitches(draw, {{from, row + Ui(15.0f)}, {b, row + Ui(13.0f)}}, false,
           Ui(12.0f), Ui(6.0f), Ui(5.5f), 87, kMustard, target.wound,
           Faded(kPitch, 0.85f));
}

void DrawParty(ImDrawList* draw, const View& view, const Type& type) {
  float y = Ui(150.0f);
  uint32_t seed = 110;
  for (const Person& person : view.party) {
    const float wide = Ui(214.0f + 26.0f * Chance(seed));
    const float tall = Ui(54.0f);
    const auto wave = [&](float x) {
      return Ui(3.5f) * std::sin(x / Ui(38.0f) + static_cast<float>(seed)) *
             std::min(x / Ui(80.0f), 1.0f);
    };
    Path flag = Band(
        -Ui(10.0f), wide, [&](float x) { return y + wave(x); },
        [&](float x) { return y + tall + wave(x + Ui(12.0f)); }, 16);
    flag.insert(flag.begin() + 17,
                {wide - Ui(24.0f), y + tall / 2.0f + wave(wide)});
    Felt(draw, flag, person.cloth);
    const ImU32 thread = ThreadOn(person.cloth);
    Write(draw, type.title, Ui(20.0f), {Ui(18.0f), y + Ui(5.0f)}, thread,
          person.name);
    const ImVec2 min{Ui(18.0f), y + Ui(33.0f)};
    const ImVec2 max{wide - Ui(34.0f), y + Ui(46.0f)};
    Fill(draw, Sheared(Rect(min, max), seed, Ui(40.0f), Ui(0.7f)), kPitch);
    const float end =
        min.x + Ui(2.0f) + (max.x - min.x - Ui(4.0f)) * person.share();
    Fray(draw, {end, min.y + Ui(2.0f)}, {end, max.y - Ui(2.0f)}, Ui(8.0f),
         seed + 3u, kBrick);
    Fill(draw,
         Rect({min.x + Ui(2.0f), min.y + Ui(2.0f)}, {end, max.y - Ui(2.0f)}),
         Mixed(kBrick, IM_COL32(220, 90, 60, 255), 0.25f));
    y += tall + Ui(14.0f);
    seed += 17;
  }
}

void DrawMap(ImDrawList* draw, const View& view, const Type& type) {
  const float radius = Ui(112.0f);
  const float ring = Ui(24.0f);
  const ImVec2 middle{view.screen.x - radius - ring - Ui(22.0f),
                      radius + ring + Ui(20.0f)};
  const Ground& ground = view.ground;
  const ImVec2 min{middle.x - radius, middle.y - radius};
  const ImVec2 max{middle.x + radius, middle.y + radius};
  const auto turned = [&](ImVec2 at) {
    const float c = std::cos(-ground.heading);
    const float s = std::sin(-ground.heading);
    const ImVec2 d{at.x - middle.x, at.y - middle.y};
    return ImVec2{middle.x + d.x * c - d.y * s, middle.y + d.x * s + d.y * c};
  };
  const auto inside = [&](ImVec2 at, float room) {
    return std::hypot(at.x - middle.x, at.y - middle.y) < radius - room;
  };
  Felt(draw,
       Sheared(Round(middle, radius + ring, 40), 141, Ui(50.0f), Ui(1.5f)),
       kCharcoal, 4.0f);
  Fill(draw, Round(middle, radius + Ui(2.0f), 48), kOlive);
  const Shore shore = ShoreOf(ground, min, max, 40);
  for (const Path& piece : shore.water) {
    Path water;
    for (const ImVec2 point : piece) {
      water.push_back(turned(point));
    }
    if (inside(water.front(), -Ui(4.0f))) {
      const ImDrawListFlags kept = draw->Flags;
      draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
      draw->AddConvexPolyFilled(water.data(), static_cast<int>(water.size()),
                                kNavy);
      draw->Flags = kept;
    }
  }
  int stitch = 0;
  for (const auto& [a, b] : shore.lines) {
    const ImVec2 from = turned(a);
    const ImVec2 to = turned(b);
    if (inside(from, 0.0f)) {
      Stroke(draw, {from, to}, Even(Ui(2.6f)), Darker(kNavy, 0.45f));
      if (++stitch % 2 == 0) {
        Stroke(draw, {from, to}, Even(Ui(1.7f)), kThread);
      }
    }
  }
  std::vector<ImVec2> planted;
  for (const ImVec2 tree : ground.trees) {
    const ImVec2 at = turned(OnMap(ground, min, max, tree.x, tree.y));
    if (inside(at, Ui(6.0f)) &&
        std::ranges::none_of(planted, [&](ImVec2 other) {
          return std::hypot(other.x - at.x, other.y - at.y) < Ui(11.0f);
        })) {
      planted.push_back(at);
      const float r = Ui(5.0f);
      Fill(
          draw,
          {{at.x, at.y - r * 1.3f}, {at.x + r, at.y + r}, {at.x - r, at.y + r}},
          kForest);
    }
  }
  for (std::size_t i = 0; i + 1 < ground.wall.size(); ++i) {
    const ImVec2 from =
        turned(OnMap(ground, min, max, ground.wall[i].x, ground.wall[i].y));
    const ImVec2 to = turned(
        OnMap(ground, min, max, ground.wall[i + 1].x, ground.wall[i + 1].y));
    if (i % 2 == 0 && inside(from, Ui(3.0f)) &&
        std::hypot(to.x - from.x, to.y - from.y) < Ui(9.0f)) {
      Stroke(draw, {from, to}, Even(Ui(2.4f)), kCanvasDark);
    }
  }
  for (const Ground::House& house : ground.houses) {
    const ImVec2 at = turned(OnMap(ground, min, max, house.x, house.z));
    const float r = Ui(house.tower ? 4.0f : 6.5f);
    Fill(draw,
         Turned(Rect({at.x - r, at.y - r * 0.8f}, {at.x + r, at.y + r * 0.8f}),
                at, -ground.heading),
         house.tower ? kUndyed : kRust);
  }
  for (const Ground::Spot& spot : ground.spots) {
    const ImVec2 at = turned(OnMap(ground, min, max, spot.x, spot.z));
    if (!inside(at, Ui(4.0f))) {
      continue;
    }
    if (spot.what == "you") {
      const float r = Ui(11.0f);
      const Path arrow = {{at.x, at.y - r},
                          {at.x + r * 0.7f, at.y + r * 0.8f},
                          {at.x, at.y + r * 0.35f},
                          {at.x - r * 0.7f, at.y + r * 0.8f}};
      Fill(draw, Moved(arrow, {0.0f, Ui(2.0f)}), kPitch);
      Fill(draw, arrow, kMustard);
    } else if (spot.what == "ally" || spot.what == "foe" ||
               spot.what == "player") {
      const float r = Ui(spot.what == "player" ? 2.0f : 4.0f);
      Fill(draw, Round({at.x, at.y + Ui(1.0f)}, r + Ui(1.0f), 9), kPitch);
      Fill(draw, Round(at, r, 9),
           spot.what == "ally"  ? kMustard
           : spot.what == "foe" ? kBrick
                                : kThread);
    } else {
      Sewn(draw, IconNamed(spot.what == "target" ? "skull" : spot.what), at,
           Ui(18.0f), kUndyed, kUndyed, kOlive);
    }
  }
  Stroke(draw, Round(middle, radius + ring * 0.42f, 60), Even(ring * 0.94f),
         kMustard, true);
  Stroke(draw, Round(middle, radius - Ui(0.5f), 60), Even(Ui(2.0f)),
         Darker(kMustard, 0.6f), true);
  // The tape turns with the camera, a mark for each ten degrees.
  constexpr int kMarks = 72;
  for (int i = 0; i < kMarks; ++i) {
    const float a =
        2.0f * kPi * static_cast<float>(i) / kMarks - ground.heading;
    const float s = std::sin(a);
    const float c = -std::cos(a);
    const float outer = radius + ring * 0.88f;
    if (i % 18 == 0) {
      const std::string letter(1, "NESW"[i / 18]);
      const ImVec2 extent = Extent(type.title, Ui(22.0f), letter);
      const float r = radius + ring * 0.42f;
      Write(draw, type.title, Ui(22.0f),
            {middle.x + s * r - extent.x / 2.0f,
             middle.y + c * r - extent.y / 2.0f + Ui(1.0f)},
            i == 0 ? kBrick : kPitch, letter);
      continue;
    }
    if (i % 18 == 1 || i % 18 == 17) {
      continue;
    }
    const float inner = outer - ring * (i % 6 == 0 ? 0.62f : 0.34f);
    Stroke(draw,
           {{middle.x + s * inner, middle.y + c * inner},
            {middle.x + s * outer, middle.y + c * outer}},
           Even(Ui(1.7f)), kPitch);
  }
  float y = middle.y + radius + ring + Ui(12.0f);
  const float right = view.screen.x - Ui(26.0f);
  const float place = Extent(type.title, Ui(24.0f), ground.name).x;
  Tape(draw, {middle.x - place / 2.0f - Ui(9.0f), y - Ui(24.0f)}, ground.name,
       type.title, Ui(24.0f), 0.02f, 150);
  y += Ui(22.0f);
  const auto line = [&](ImFont* font, float size, ImU32 color,
                        const std::string& text) {
    const std::string words = Spaced(text);
    const ImVec2 extent = Extent(font, size, words);
    Loose(draw, font, size, {right - extent.x, y}, color, words);
    y += extent.y + Ui(1.0f);
  };
  if (const std::string crowd = CrowdLine(view.plates); !crowd.empty()) {
    line(type.bold, Ui(17.0f), kUndyed, crowd);
  }
  y += Ui(12.0f);
  for (const Quest& quest : view.quests) {
    line(type.title, Ui(20.0f), kThread, quest.name);
    line(type.bold, Ui(17.0f), kUndyed,
         absl::StrCat(quest.done, " of ", quest.of, " ", quest.wanted));
    const float length = Ui(16.0f) * static_cast<float>(quest.of);
    Stitches(draw, {{right - length, y + Ui(5.0f)}, {right, y + Ui(4.0f)}},
             false, Ui(10.0f), Ui(6.0f), Ui(4.0f), 160, kMustard,
             static_cast<float>(quest.done) / static_cast<float>(quest.of),
             kPitch);
    y += Ui(20.0f);
  }
}

void DrawTalk(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  float y = view.screen.y - Ui(36.0f);
  for (std::size_t i = view.chat.size(); i-- > 0;) {
    const Said& said = view.chat[i];
    const std::string who = absl::StrCat(said.who, "  ");
    y -= size * 1.36f;
    const ImU32 color =
        said.how == Said::How::kParty     ? IM_COL32(232, 186, 92, 255)
        : said.how == Said::How::kWhisper ? IM_COL32(232, 132, 104, 255)
                                          : kUndyed;
    Loose(draw, type.bold, size, {Ui(26.0f), y}, color, who);
    Loose(draw, type.text, size,
          {Ui(26.0f) + Extent(type.bold, size, who).x, y}, kThread,
          Spaced(said.text));
  }
}

void DrawCorner(ImDrawList* draw, const View& view, const Type& type) {
  // The windows' patches hang on a cord.
  const float side = Ui(46.0f);
  const float step = side + Ui(15.0f);
  const auto count = static_cast<float>(view.menu.size());
  const float right = view.screen.x + Ui(10.0f);
  const float left = right - count * step - Ui(48.0f);
  const float top = view.screen.y - Ui(104.0f);
  const auto cord = [&](float x) {
    const float t = (x - left) / (right - left);
    return top + Ui(26.0f) * 4.0f * t * (1.0f - t) - Ui(10.0f) * t;
  };
  Path line;
  for (int i = 0; i <= 24; ++i) {
    const float x = left + (right - left) * static_cast<float>(i) / 24;
    line.push_back({x, cord(x)});
  }
  Stroke(draw, Moved(line, {0.0f, Ui(2.0f)}), Even(Ui(3.4f)),
         Faded(kPitch, 0.6f));
  Stroke(draw, line, Even(Ui(2.8f)), kUndyed);
  Fill(draw, Round({left, cord(left)}, Ui(5.0f), 9), kUndyed);
  for (std::size_t i = 0; i < view.menu.size(); ++i) {
    const MenuEntry& entry = view.menu[i];
    const float x = left + Ui(20.0f) + step * (static_cast<float>(i) + 0.5f);
    const auto seed = static_cast<uint32_t>(170 + i * 7);
    const float lean = 0.09f * (2.0f * Chance(seed) - 1.0f);
    const float y = cord(x) + side / 2.0f - Ui(4.0f);
    const ImVec2 centre{x, y};
    const float half = side / 2.0f;
    const Path shape = Turned(Sheared({{x - half, y - half},
                                       {x + half, y - half},
                                       {x + half, y + half - Ui(4.0f)},
                                       {x, y + half + Ui(6.0f)},
                                       {x - half, y + half - Ui(4.0f)}},
                                      seed, Ui(26.0f), Ui(1.0f)),
                              centre, lean);
    const ImU32 dye =
        entry.open ? kMustard : Mixed(Dye(i + 1), kCharcoal, 0.3f);
    Felt(draw, shape, dye, 2.5f);
    Sewn(draw, IconNamed(entry.icon), {x, y + Ui(1.0f)}, side * 0.68f, kUndyed,
         kMustard, dye, lean);
    for (const float at : {-0.34f, 0.34f}) {
      Stroke(draw,
             Between({x + side * at, y - half - Ui(4.0f)},
                     {x + side * at + Ui(1.0f), y - half + Ui(6.0f)}, 4),
             Swelling(Ui(3.0f)), kThread);
    }
    const float key = Extent(type.bold, Ui(15.0f), entry.key).x;
    Loose(draw, type.bold, Ui(15.0f), {x - key / 2.0f, y + half + Ui(6.0f)},
          kUndyed, entry.key);
  }
  float y = top - Ui(18.0f);
  for (std::size_t i = view.events.size(); i-- > 0;) {
    const Event& event = view.events[i];
    const float size = Ui(18.0f);
    const std::string text = Spaced(event.text);
    const float words = Extent(type.text, size, text).x;
    const float edge = view.screen.x - Ui(26.0f);
    y -= size * 1.5f;
    Loose(draw, type.text, size, {edge - words, y}, kThread, text);
    Sewn(draw, IconNamed(event.icon),
         {edge - words - Ui(20.0f), y + size * 0.6f}, Ui(26.0f), event.tint,
         kBrick, kCharcoal);
  }
}

void DrawPlates(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  for (const ShownPlate& one : Settle(view.plates, type.bold, size, {})) {
    const Plate& plate = *one.plate;
    const ImVec2 at = plate.at;
    if (plate.kind == Plate::Kind::kTarget) {
      const Path pennon = {{at.x - Ui(12.0f), at.y - Ui(34.0f)},
                           {at.x + Ui(12.0f), at.y - Ui(34.0f)},
                           {at.x + Ui(10.0f), at.y - Ui(12.0f)},
                           {at.x, at.y},
                           {at.x - Ui(10.0f), at.y - Ui(12.0f)}};
      Felt(draw, pennon, kBrick);
      Stitches(draw, Grown(pennon, -Ui(4.0f)), true, Ui(5.0f), Ui(4.0f),
               Ui(1.8f), 180, kThread);
    } else if (plate.kind == Plate::Kind::kFoe) {
      const ImVec2 min{at.x - Ui(28.0f), at.y - Ui(9.0f)};
      const ImVec2 max{at.x + Ui(28.0f), at.y};
      Fill(draw, Rect(min, max), kPitch);
      const float end = min.x + (max.x - min.x) * plate.health;
      Fray(draw, {end, min.y + Ui(2.0f)}, {end, max.y - Ui(2.0f)}, Ui(5.0f),
           190, kBrick);
      Fill(draw,
           Rect({min.x + Ui(2.0f), min.y + Ui(2.0f)}, {end, max.y - Ui(2.0f)}),
           kBrick);
    } else if (one.named) {
      const float wide = Extent(type.bold, size, plate.name).x;
      Loose(draw, type.bold, size, {at.x - wide / 2.0f, at.y - size * 1.3f},
            plate.kind == Plate::Kind::kAlly ? IM_COL32(232, 186, 92, 255)
                                             : kThread,
            plate.name);
    } else if (plate.kind == Plate::Kind::kPlayer) {
      Stroke(draw,
             Between({at.x - Ui(8.0f), at.y - Ui(5.0f)},
                     {at.x + Ui(8.0f), at.y - Ui(6.0f)}, 4),
             Swelling(Ui(8.0f)), Faded(kPitch, 0.8f));
      Stroke(draw,
             Between({at.x - Ui(6.5f), at.y - Ui(5.0f)},
                     {at.x + Ui(6.5f), at.y - Ui(6.0f)}, 4),
             Swelling(Ui(4.6f)), kUndyed);
    }
  }
  for (const Hit& hit : view.hits) {
    Loose(draw, type.title, Ui(hit.heavy ? 44.0f : 27.0f), hit.at,
          hit.heavy ? IM_COL32(236, 178, 70, 255) : kThread, hit.text);
  }
}

}  // namespace

void DrawClothHud(ImDrawList* draw, const View& view, const Type& type) {
  DrawPlates(draw, view, type);
  DrawParty(draw, view, type);
  DrawMap(draw, view, type);
  DrawTalk(draw, view, type);
  DrawCorner(draw, view, type);
  DrawTarget(draw, view, type);
  DrawFight(draw, view, type);
}

void DrawClothBag(ImDrawList* draw, const View& view, const Type& type,
                  ImVec2 at) {
  constexpr int kColumns = 6;
  const float cell = Ui(84.0f);
  const float tall = Ui(86.0f);
  const int rows = (view.places + kColumns - 1) / kColumns;
  const float left = at.x + Ui(24.0f);
  const float top = at.y + Ui(64.0f);
  const float right = left + kColumns * cell;
  const float bottom = top + static_cast<float>(rows) * tall;
  const ImVec2 max{right + Ui(24.0f), bottom + Ui(26.0f)};
  Felt(draw,
       Sheared({{at.x, at.y},
                {max.x, at.y},
                {max.x + Ui(3.0f), max.y - Ui(20.0f)},
                {max.x - Ui(26.0f), max.y},
                {at.x + Ui(22.0f), max.y + Ui(3.0f)},
                {at.x - Ui(4.0f), max.y - Ui(26.0f)}},
               200, Ui(70.0f), Ui(2.6f)),
       kCanvas, 5.0f);
  // It rolls up, and what's left of the roll is at the top with its two ties.
  const float roll = Ui(17.0f);
  Felt(draw,
       Sheared(Rect({at.x - Ui(16.0f), at.y - roll},
                    {max.x + Ui(18.0f), at.y + roll}),
               202, Ui(90.0f), Ui(1.8f)),
       Mixed(kCanvas, kUndyed, 0.2f), 5.0f);
  for (const float y : {-0.3f, 0.35f}) {
    Stroke(draw,
           Between({at.x - Ui(4.0f), at.y + roll * y},
                   {max.x + Ui(4.0f), at.y + roll * (y + 0.1f)}),
           Swelling(Ui(3.0f)), Darker(kCanvas, 0.35f));
  }
  for (const float share : {0.31f, 0.66f}) {
    const float x = at.x + (max.x - at.x) * share;
    Felt(draw,
         Sheared(Rect({x, at.y - roll - Ui(5.0f)},
                      {x + Ui(17.0f), at.y + roll + Ui(6.0f)}),
                 203, Ui(20.0f), Ui(1.0f)),
         kBrick, 2.0f);
    for (const float way : {-1.0f, 1.0f}) {
      const float knot = x + Ui(8.5f);
      const float y = at.y + roll + Ui(4.0f);
      Stroke(draw,
             {{knot, y},
              {knot + way * Ui(5.0f), y + Ui(8.0f)},
              {knot + way * Ui(7.0f), y + Ui(17.0f)},
              {knot + way * Ui(5.0f), y + Ui(26.0f)}},
             Even(Ui(5.0f)), Darker(kBrick, 0.15f));
    }
  }
  for (int row = 0; row < rows; ++row) {
    const float y = top + static_cast<float>(row) * tall;
    const auto seed = static_cast<uint32_t>(210 + row * 31);
    Fill(draw,
         Sheared(Rect({left, y + Ui(6.0f)}, {right, y + tall}), seed, Ui(60.0f),
                 Ui(1.0f)),
         kCanvasDark);
    for (int column = 0; column < kColumns; ++column) {
      const auto place = static_cast<std::size_t>(row * kColumns + column);
      if (place < view.bag.size()) {
        const Stack& stack = view.bag[place];
        const bool pointed = static_cast<int>(place) == view.pointed;
        const ImVec2 middle{left + (static_cast<float>(column) + 0.5f) * cell,
                            y + Ui(pointed ? 30.0f : 40.0f)};
        const float lean =
            0.16f *
            (2.0f * Chance(seed + static_cast<uint32_t>(column)) - 1.0f);
        Sewn(draw, IconNamed(stack.icon), middle, Ui(62.0f), stack.tint,
             Mixed(stack.tint, kPitch, 0.45f), kCanvasDark, lean);
      }
    }
    // The pockets' fronts, over what's in them.
    const auto mouth = [&](float x) {
      const float t = std::fmod((x - left) / cell, 1.0f);
      return y + Ui(50.0f) + Ui(7.0f) * 4.0f * t * (1.0f - t);
    };
    const Path front = Band(
        left - Ui(2.0f), right + Ui(2.0f), mouth,
        [&](float) { return y + tall - Ui(2.0f); }, 48);
    Fill(draw, Moved(front, {0.0f, -Ui(3.0f)}), Darker(kCanvas, 0.6f));
    Fill(draw, front, Mixed(kCanvas, kUndyed, 0.12f));
    for (int column = 0; column <= kColumns; ++column) {
      const float x = left + static_cast<float>(column) * cell;
      Stitches(draw, {{x, y + Ui(52.0f)}, {x, y + tall - Ui(4.0f)}}, false,
               Ui(6.0f), Ui(4.0f), Ui(2.2f),
               seed + static_cast<uint32_t>(column), kUndyed);
    }
    for (int column = 0; column < kColumns; ++column) {
      const auto place = static_cast<std::size_t>(row * kColumns + column);
      if (place < view.bag.size() && view.bag[place].count > 1) {
        const std::string count = absl::StrCat(view.bag[place].count);
        const ImVec2 extent = Extent(type.title, Ui(20.0f), count);
        Write(draw, type.title, Ui(20.0f),
              {left + (static_cast<float>(column) + 1.0f) * cell - extent.x -
                   Ui(9.0f),
               y + tall - extent.y - Ui(2.0f)},
              kThread, count);
      }
    }
  }
  Tape(draw, {at.x + Ui(20.0f), at.y - Ui(24.0f)}, "Bag", type.title, Ui(44.0f),
       -0.025f, 240);
  const std::string gold = absl::StrCat(view.gold, " gold");
  const float words = Extent(type.title, Ui(22.0f), gold).x;
  Write(draw, type.title, Ui(22.0f),
        {max.x - words - Ui(28.0f), at.y + Ui(28.0f)},
        IM_COL32(236, 190, 96, 255), gold);
  if (view.pointed < 0 ||
      static_cast<std::size_t>(view.pointed) >= view.bag.size()) {
    return;
  }
  const Stack& stack = view.bag[static_cast<std::size_t>(view.pointed)];
  float wide = Extent(type.title, Ui(26.0f), stack.name).x;
  for (const std::string& line : stack.lines) {
    wide = std::max(wide, Extent(type.text, Ui(19.0f), line).x);
  }
  const float x = left + static_cast<float>(view.pointed % kColumns) * cell;
  const float y =
      top + static_cast<float>(view.pointed / kColumns) * tall + Ui(66.0f);
  const ImVec2 from{x - Ui(60.0f), y};
  const ImVec2 to{
      from.x + wide + Ui(44.0f),
      y + Ui(56.0f) + Ui(25.0f) * static_cast<float>(stack.lines.size())};
  Felt(draw, Sheared(Rect(from, to), 250, Ui(60.0f), Ui(1.6f)), kUndyed, 3.5f);
  Stitches(draw, Grown(Rect(from, to), -Ui(7.0f)), true, Ui(7.0f), Ui(5.0f),
           Ui(2.0f), 251, kBrick);
  Write(draw, type.title, Ui(26.0f), {from.x + Ui(22.0f), y + Ui(12.0f)},
        kPitch, stack.name);
  float at_y = y + Ui(44.0f);
  for (const std::string& line : stack.lines) {
    Write(draw, type.text, Ui(19.0f), {from.x + Ui(22.0f), at_y}, kPitch,
          Spaced(line));
    at_y += Ui(25.0f);
  }
}

void DrawClothSkills(ImDrawList* draw, const View& view, const Type& type,
                     ImVec2 at) {
  const float row = Ui(94.0f);
  const float wide = Ui(620.0f);
  const auto rows = static_cast<float>((view.skills.size() + 1) / 2);
  const ImVec2 max{at.x + wide, at.y + Ui(88.0f) + rows * row};
  // It hangs from a rod, and its foot was never hemmed.
  const float rod = at.y - Ui(20.0f);
  Stroke(draw,
         Between({at.x - Ui(26.0f), rod + Ui(6.0f)},
                 {max.x + Ui(26.0f), rod + Ui(6.0f)}),
         Even(Ui(10.0f)), IM_COL32(0, 0, 0, 90));
  Stroke(draw, Between({at.x - Ui(26.0f), rod}, {max.x + Ui(26.0f), rod}),
         Even(Ui(9.0f)), kCanvasDark);
  Stroke(draw,
         Between({at.x - Ui(22.0f), rod - Ui(2.0f)},
                 {max.x + Ui(22.0f), rod - Ui(2.0f)}),
         Even(Ui(2.4f)), kCanvas);
  Fray(draw, {max.x - Ui(3.0f), max.y - Ui(2.0f)},
       {at.x + Ui(3.0f), max.y - Ui(2.0f)}, Ui(-26.0f), 263, kCharcoal);
  Felt(draw, Sheared(Rect(at, max), 260, Ui(70.0f), Ui(2.6f)), kCharcoal, 2.0f);
  Fray(draw, {at.x + Ui(3.0f), max.y}, {max.x - Ui(3.0f), max.y}, Ui(-24.0f),
       264, Mixed(kCharcoal, kUndyed, 0.12f));
  for (int i = 0; i < 6; ++i) {
    const float x =
        at.x + Ui(8.0f) + (wide - Ui(46.0f)) * static_cast<float>(i) / 5.0f;
    Felt(draw,
         Sheared(Rect({x, rod - Ui(8.0f)}, {x + Ui(30.0f), at.y + Ui(14.0f)}),
                 static_cast<uint32_t>(265 + i), Ui(24.0f), Ui(1.0f)),
         Mixed(kCharcoal, kUndyed, 0.1f), 1.5f);
    Stitches(
        draw,
        {{x + Ui(4.0f), at.y + Ui(8.0f)}, {x + Ui(26.0f), at.y + Ui(8.0f)}},
        false, Ui(5.0f), Ui(3.0f), Ui(2.0f), 261, kMustard);
  }
  Tape(draw, {at.x + Ui(24.0f), at.y - Ui(14.0f)}, "Skills", type.title,
       Ui(44.0f), 0.02f, 262);
  for (std::size_t i = 0; i < view.skills.size(); ++i) {
    SkillSlot slot = view.skills[i];
    slot.cooling = 0.0f;
    const float x = at.x + Ui(30.0f) + static_cast<float>(i % 2) * wide * 0.48f;
    const float y = at.y + Ui(64.0f) + static_cast<float>(i / 2) * row;
    const auto seed = static_cast<uint32_t>(270 + i * 11);
    Patch(draw, slot, {x + Ui(34.0f), y + Ui(36.0f)}, Ui(64.0f),
          0.05f * (2.0f * Chance(seed) - 1.0f), Dye(i), seed, type);
    Write(draw, type.title, Ui(23.0f), {x + Ui(80.0f), y + Ui(8.0f)}, kThread,
          slot.name);
    Write(draw, type.text, Ui(17.0f), {x + Ui(80.0f), y + Ui(36.0f)},
          Mixed(kUndyed, kCharcoal, 0.2f), Spaced(slot.line));
    Tape(draw, {x - Ui(6.0f), y - Ui(8.0f)}, slot.key, type.bold, Ui(15.0f),
         0.0f, seed + 3u);
  }
}

}  // namespace nanommo::looks
