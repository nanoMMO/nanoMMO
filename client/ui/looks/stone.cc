#include "client/ui/looks/stone.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"
#include "absl/strings/str_cat.h"

#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/view.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr ImU32 kFace = IM_COL32(47, 42, 43, 255);
constexpr ImU32 kLit = IM_COL32(118, 106, 101, 255);
constexpr ImU32 kShade = IM_COL32(20, 16, 17, 255);
constexpr ImU32 kPit = IM_COL32(27, 23, 24, 255);
constexpr ImU32 kBrass = IM_COL32(206, 166, 92, 255);
constexpr ImU32 kAsh = IM_COL32(222, 212, 198, 255);
constexpr ImU32 kDust = IM_COL32(160, 148, 138, 255);
constexpr ImU32 kDeepRed = IM_COL32(140, 28, 10, 255);
constexpr ImU32 kHot = IM_COL32(236, 98, 26, 255);
constexpr ImU32 kWhiteHot = IM_COL32(255, 206, 120, 255);

// The light comes from over the left shoulder, as in the world's own faces.
float Facing(ImVec2 from, ImVec2 to) {
  const ImVec2 along{to.x - from.x, to.y - from.y};
  const float length = std::max(std::hypot(along.x, along.y), 1e-3f);
  const ImVec2 out{along.y / length, -along.x / length};
  return -0.48f * out.x - 0.88f * out.y;
}

ImU32 Lighted(ImU32 face, float facing) {
  return facing > 0.0f ? Mixed(face, kLit, 0.8f * facing)
                       : Mixed(face, kShade, -0.95f * facing);
}

void Quad(ImDrawList* draw, ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d,
          ImU32 color) {
  draw->AddQuadFilled(a, b, c, d, color);
}

// Broken all round, with the flakes' faces along its edge.
void Slab(ImDrawList* draw, const Path& outline, uint32_t seed, float deep,
          ImU32 face = kFace) {
  const Path edge = Clockwise(outline);
  Fill(draw, Moved(edge, Ui(ImVec2{3.0f, 5.0f})), IM_COL32(0, 0, 0, 110));
  Fill(draw, edge, face);
  const std::size_t n = edge.size();
  const Path even = Grown(edge, -1.0f);
  Path inner;
  for (std::size_t i = 0; i < n; ++i) {
    const ImVec2 in{even[i].x - edge[i].x, even[i].y - edge[i].y};
    const float by =
        deep * (0.45f + 1.0f * Chance(seed + static_cast<uint32_t>(i) * 3u));
    inner.push_back({edge[i].x + in.x * by, edge[i].y + in.y * by});
  }
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t next = (i + 1) % n;
    const float rough =
        0.22f * (Chance(seed + static_cast<uint32_t>(i) * 7u) - 0.5f);
    Quad(draw, edge[i], edge[next], inner[next], inner[i],
         Lighted(face, Facing(edge[i], edge[next]) + rough));
  }
}

// An irregular outline a few flakes to a side.
Path Broken(ImVec2 min, ImVec2 max, uint32_t seed, float step, float bite) {
  return Chipped(Rect(min, max), seed, step, bite);
}

// Sunk into the face, so the light catches the sides turned from it.
void Sunk(ImDrawList* draw, const Path& shape, float deep, ImU32 floor) {
  const Path inner = Grown(shape, -deep);
  Fill(draw, shape, floor);
  const std::size_t n = shape.size();
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t next = (i + 1) % n;
    Quad(draw, shape[i], shape[next], inner[next], inner[i],
         Lighted(kFace, -Facing(shape[i], shape[next])));
  }
}

struct Set {
  ImU32 body = kBrass;
  ImU32 other = kHot;
};

// A figure cut into the stone, and filled.
void Inlaid(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
            const Set& with, float turn = 0.0f) {
  const float lip = std::max(1.2f, size * 0.022f);
  DrawSilhouette(draw, icon, {centre.x + lip, centre.y + lip * 1.3f}, size,
                 Mixed(kFace, kLit, 0.75f), lip * 0.5f, turn);
  DrawSilhouette(draw, icon, {centre.x - lip * 0.5f, centre.y - lip * 0.7f},
                 size, kShade, lip * 0.7f, turn);
  DrawIcon(draw, icon, centre, size,
           {.body = with.body, .other = with.other, .cut = kShade}, turn);
}

using Glyph = std::vector<Path>;

// Straight cuts alone, as a chisel makes them, on a height of ten.
const std::map<char, Glyph>& Alphabet() {
  static const absl::NoDestructor<std::map<char, Glyph>> letters({
      {'A', {{{0, 10}, {3, 0}, {6, 10}}, {{1.2f, 6.6f}, {4.9f, 5.8f}}}},
      {'B',
       {{{0, 0}, {0, 10}},
        {{0, 0}, {4.6f, 2.2f}, {0.2f, 4.8f}, {5.2f, 7.4f}, {0, 10}}}},
      {'C', {{{5, 0.6f}, {0.8f, 2.6f}, {0, 6}, {1.4f, 8.8f}, {5.2f, 9.8f}}}},
      {'D', {{{0, 0}, {0, 10}}, {{0, 0}, {5, 2.6f}, {5.4f, 6.4f}, {0, 10}}}},
      {'E',
       {{{0, 0}, {0, 10}},
        {{0, 0}, {4.6f, 0.6f}},
        {{0, 5}, {3.8f, 4.5f}},
        {{0, 10}, {4.8f, 9.3f}}}},
      {'F',
       {{{0, 0}, {0, 10}}, {{0, 0}, {4.8f, 0.7f}}, {{0, 5}, {3.8f, 4.5f}}}},
      {'G',
       {{{5, 0.6f},
         {0.8f, 2.6f},
         {0, 6},
         {1.4f, 8.8f},
         {5, 10},
         {5.2f, 5.6f},
         {2.8f, 5.4f}}}},
      {'H',
       {{{0, 0}, {0, 10}}, {{5.6f, 0}, {5.6f, 10}}, {{0, 4.6f}, {5.6f, 5.4f}}}},
      {'I', {{{0, 0}, {0, 10}}}},
      {'J', {{{3.6f, 0}, {3.6f, 7.6f}, {1.8f, 10}, {0, 8.4f}}}},
      {'K', {{{0, 0}, {0, 10}}, {{5.2f, 0}, {0.2f, 5.4f}, {5.6f, 10}}}},
      {'L', {{{0, 0}, {0, 10}, {4.8f, 9.4f}}}},
      {'M', {{{0, 10}, {0.8f, 0}, {3.6f, 6.2f}, {6.4f, 0}, {7.2f, 10}}}},
      {'N', {{{0, 10}, {0, 0}, {5.6f, 10}, {5.6f, 0}}}},
      {'O', {{{3, 0}, {6, 3}, {6, 7}, {3, 10}, {0, 7}, {0, 3}, {3, 0}}}},
      {'P', {{{0, 0}, {0, 10}}, {{0, 0}, {5, 2.8f}, {0.2f, 5.8f}}}},
      {'Q',
       {{{3, 0}, {6, 3}, {6, 7}, {3, 10}, {0, 7}, {0, 3}, {3, 0}},
        {{3.6f, 7}, {6.4f, 10.8f}}}},
      {'R', {{{0, 0}, {0, 10}}, {{0, 0}, {5, 2.8f}, {0.2f, 5.6f}, {5.4f, 10}}}},
      {'S', {{{5, 1}, {2.4f, 0}, {0.2f, 2.8f}, {5, 6.6f}, {3, 10}, {0, 8.8f}}}},
      {'T', {{{0, 0.6f}, {6, 0}}, {{3, 0.3f}, {3, 10}}}},
      {'U', {{{0, 0}, {0, 7.4f}, {2.8f, 10}, {5.6f, 7.4f}, {5.6f, 0}}}},
      {'V', {{{0, 0}, {3, 10}, {6, 0}}}},
      {'W', {{{0, 0}, {1.8f, 10}, {4, 3.4f}, {6.2f, 10}, {8, 0}}}},
      {'X', {{{0, 0}, {5.6f, 10}}, {{5.6f, 0}, {0, 10}}}},
      {'Y', {{{0, 0}, {3, 4.8f}, {6, 0}}, {{3, 4.8f}, {3, 10}}}},
      {'Z', {{{0, 0.3f}, {5.4f, 0}, {0, 10}, {5.6f, 9.6f}}}},
      {'0',
       {{{2.4f, 0},
         {4.8f, 2.6f},
         {4.8f, 7.4f},
         {2.4f, 10},
         {0, 7.4f},
         {0, 2.6f},
         {2.4f, 0}}}},
      {'1', {{{0, 2.6f}, {2, 0}, {2, 10}}}},
      {'2', {{{0, 2.2f}, {2.4f, 0}, {4.8f, 2.6f}, {0, 10}, {5, 9.5f}}}},
      {'3',
       {{{0, 0.6f},
         {4.6f, 0},
         {1.8f, 4.2f},
         {4.8f, 6.8f},
         {2.6f, 10},
         {0, 8.8f}}}},
      {'4', {{{3.6f, 10}, {3.6f, 0}, {0, 6.8f}, {5.4f, 6.4f}}}},
      {'5',
       {{{4.6f, 0}, {0.6f, 0.4f}, {0.2f, 4.4f}, {4.6f, 6}, {3, 10}, {0, 9}}}},
      {'6',
       {{{4, 0},
         {0.4f, 4.6f},
         {0, 7.6f},
         {2.4f, 10},
         {4.8f, 7.6f},
         {2.6f, 5},
         {0.3f, 6.4f}}}},
      {'7', {{{0, 0.4f}, {5, 0}, {1.6f, 10}}}},
      {'8',
       {{{2.4f, 0},
         {4.6f, 2.2f},
         {0, 7.4f},
         {2.4f, 10},
         {4.8f, 7.4f},
         {0.2f, 2.2f},
         {2.4f, 0}}}},
      {'9',
       {{{4.6f, 3.6f},
         {2.2f, 5},
         {0, 2.4f},
         {2.4f, 0},
         {4.8f, 2.6f},
         {4.4f, 6},
         {1, 10}}}},
  });
  return *letters;
}

float GlyphWidth(char letter) {
  const auto found = Alphabet().find(letter);
  if (found == Alphabet().end()) {
    return 2.6f;
  }
  float wide = 0.0f;
  for (const Path& cut : found->second) {
    for (const ImVec2 point : cut) {
      wide = std::max(wide, point.x);
    }
  }
  return wide;
}

constexpr float kSpacing = 2.5f;

float CutWidth(const std::string& text, float tall) {
  float wide = 0.0f;
  for (const char c : text) {
    wide += GlyphWidth(static_cast<char>(std::toupper(c))) + kSpacing;
  }
  return std::max(wide - kSpacing, 0.0f) * tall / 10.0f;
}

// Wider where the chisel went in and where it came out.
void Letters(ImDrawList* draw, ImVec2 at, float tall, const std::string& text,
             ImU32 fill, float weight = 1.7f) {
  const float unit = tall / 10.0f;
  const float lip = std::max(1.0f, tall * 0.035f);
  const auto pass = [&](ImVec2 by, ImU32 color, float wider) {
    float x = at.x + by.x;
    for (const char c : text) {
      const char letter = static_cast<char>(std::toupper(c));
      if (const auto found = Alphabet().find(letter);
          found != Alphabet().end()) {
        for (const Path& cut : found->second) {
          for (std::size_t i = 0; i + 1 < cut.size(); ++i) {
            const ImVec2 a{x + cut[i].x * unit, at.y + by.y + cut[i].y * unit};
            const ImVec2 b{x + cut[i + 1].x * unit,
                           at.y + by.y + cut[i + 1].y * unit};
            const float half = weight * unit / 2.0f;
            Stroke(
                draw, Between(a, b, 5),
                [half, wider](float s) {
                  const float t = 2.0f * s - 1.0f;
                  return half * (0.62f + 0.5f * t * t) + wider;
                },
                color);
          }
        }
      }
      x += (GlyphWidth(letter) + kSpacing) * unit;
    }
  };
  pass({lip, lip * 1.3f}, Mixed(kFace, kLit, 0.7f), 0.3f);
  pass({-lip * 0.4f, -lip * 0.6f}, kShade, lip * 0.6f);
  pass({0.0f, 0.0f}, fill, 0.0f);
}

// A crack from left to right, and what runs in it to a share of its length.
void Seam(ImDrawList* draw, ImVec2 from, ImVec2 to, float tall, float share,
          uint32_t seed) {
  const float length = to.x - from.x;
  const int steps = std::max(6, static_cast<int>(length / (tall * 1.15f)));
  Path middle;
  std::vector<float> halves;
  for (int i = 0; i <= steps; ++i) {
    const uint32_t k = seed + static_cast<uint32_t>(i) * 5u;
    const float s = static_cast<float>(i) / static_cast<float>(steps);
    const float off = i == 0 || i == steps ? 0.0f : Chance(k) - 0.5f;
    middle.push_back({from.x + length * s + tall * 0.5f * off,
                      from.y + (to.y - from.y) * s +
                          tall * 0.34f * (Chance(k + 1u) - 0.5f)});
    halves.push_back(tall * (0.34f + 0.2f * Chance(k + 2u)));
  }
  halves.front() *= 0.4f;
  halves.back() *= 0.3f;
  const auto band = [&](float thick, float until, float shrink) {
    Path top;
    Path bottom;
    const float end = from.x + length * until;
    for (std::size_t i = 0; i < middle.size(); ++i) {
      ImVec2 at = middle[i];
      float half = halves[i];
      bool last = false;
      if (at.x > end) {
        if (i == 0) {
          break;
        }
        const ImVec2 before = middle[i - 1];
        const float t = (end - before.x) / std::max(at.x - before.x, 1e-3f);
        at = {end, before.y + (at.y - before.y) * t};
        half = halves[i - 1] + (half - halves[i - 1]) * t;
        last = true;
      }
      const float h = std::max(half * thick - shrink, 0.4f);
      top.push_back({at.x, at.y - h});
      bottom.push_back({at.x, at.y + h * 0.92f});
      if (last) {
        break;
      }
    }
    std::ranges::reverse(bottom);
    top.insert(top.end(), bottom.begin(), bottom.end());
    return top;
  };
  Fill(draw, Moved(band(1.0f, 1.0f, 0.0f), {Ui(0.8f), Ui(2.2f)}),
       Mixed(kFace, kLit, 0.6f));
  Fill(draw, band(1.0f, 1.0f, 0.0f), IM_COL32(12, 9, 9, 255));
  if (share <= 0.0f) {
    return;
  }
  const float cools = std::min(tall * 0.9f / length, share * 0.5f);
  Fill(draw, band(1.0f, share, Ui(1.4f)), kDeepRed);
  Fill(draw, band(0.82f, share - cools * 0.35f, Ui(1.4f)), kHot);
  Fill(draw, band(0.3f, share - cools, 0.0f), kWhiteHot);
}

void Loose(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
           const std::string& text) {
  WriteCut(draw, font, size, at, color, Faded(kShade, 0.6f), Ui(1.8f), text);
}

// Set brass when it's ready, and poured from the bottom up until then.
void CutSkill(ImDrawList* draw, const SkillSlot& slot, ImVec2 middle,
              float size, const Type& type) {
  const Icon& icon = IconNamed(slot.icon);
  if (slot.cooling <= 0.0f) {
    Inlaid(draw, icon, middle, size,
           {.body = kBrass, .other = Mixed(kBrass, kAsh, 0.6f)});
    return;
  }
  constexpr ImU32 kEmpty = IM_COL32(15, 12, 12, 255);
  Inlaid(draw, icon, middle, size, {.body = kEmpty, .other = kEmpty});
  const float half = size / 2.0f + 2.0f;
  draw->PushClipRect({middle.x - half, middle.y - half + size * slot.cooling},
                     {middle.x + half, middle.y + half}, true);
  DrawIcon(
      draw, icon, middle, size,
      {.body = Mixed(kDeepRed, kHot, 0.25f), .other = kDeepRed, .cut = kShade});
  draw->PopClipRect();
  const std::string left =
      absl::StrCat(static_cast<int>(std::ceil(slot.seconds)));
  const float big = size * 0.62f;
  const ImVec2 extent = Extent(type.bold, big, left);
  WriteCut(draw, type.bold, big,
           {middle.x - extent.x / 2.0f, middle.y - extent.y / 2.0f}, kAsh,
           kShade, Ui(2.6f), left);
}

struct Ledge {
  float left = 0.0f;
  float right = 0.0f;
  float top = 0.0f;
  float menu = 0.0f;
  float low = 0.0f;
};

Ledge LedgeOf(const View& view) {
  const float half = Ui(430.0f);
  const float middle = view.screen.x / 2.0f;
  return {.left = middle - half,
          .right = middle + half,
          .top = view.screen.y - Ui(144.0f),
          .menu = view.screen.x - Ui(410.0f),
          .low = view.screen.y - Ui(15.0f)};
}

void DrawFight(ImDrawList* draw, const View& view, const Type& type) {
  // The screen stands on a ledge, which rises to the skills and the windows.
  const Ledge ledge = LedgeOf(view);
  const float floor = view.screen.y + Ui(20.0f);
  const float shelf = view.screen.y - Ui(76.0f);
  Path rough = {{-Ui(12.0f), ledge.low - Ui(7.0f)},
                {ledge.left - Ui(66.0f), ledge.low},
                {ledge.left - Ui(40.0f), ledge.top + Ui(66.0f)},
                {ledge.left - Ui(8.0f), ledge.top + Ui(10.0f)},
                {ledge.left + Ui(70.0f), ledge.top},
                {ledge.right - Ui(50.0f), ledge.top + Ui(5.0f)},
                {ledge.right + Ui(16.0f), ledge.top + Ui(18.0f)},
                {ledge.right + Ui(38.0f), ledge.top + Ui(82.0f)},
                {ledge.right + Ui(70.0f), ledge.low + Ui(2.0f)},
                {ledge.menu - Ui(34.0f), ledge.low - Ui(3.0f)},
                {ledge.menu, shelf + Ui(8.0f)},
                {ledge.menu + Ui(60.0f), shelf},
                {view.screen.x + Ui(12.0f), shelf - Ui(8.0f)},
                {view.screen.x + Ui(12.0f), floor},
                {-Ui(12.0f), floor}};
  Slab(draw, Chipped(rough, 11, Ui(46.0f), Ui(6.0f)), 12, Ui(13.0f));
  Seam(draw, {ledge.left + Ui(92.0f), ledge.top + Ui(34.0f)},
       {ledge.right - Ui(4.0f), ledge.top + Ui(37.0f)}, Ui(30.0f),
       view.you.share(), 31);
  const std::string health = absl::StrCat(view.you.health);
  Letters(draw, {ledge.left + Ui(10.0f), ledge.top + Ui(20.0f)}, Ui(30.0f),
          health, kAsh, 1.9f);
  const float big = Ui(72.0f);
  const float slot = Ui(60.0f);
  const float step = (ledge.right - ledge.left - big - Ui(20.0f)) / 9.0f;
  const float row = view.screen.y - Ui(48.0f);
  for (std::size_t i = 0; i < view.skills.size(); ++i) {
    const float x = i == 0 ? ledge.left + big / 2.0f
                           : ledge.left + big + Ui(20.0f) +
                                 (static_cast<float>(i) - 0.5f) * step;
    const float side = i == 0 ? big : slot;
    CutSkill(draw, view.skills[i], {x, row}, side * 0.86f, type);
    const float key = Extent(type.bold, Ui(15.0f), view.skills[i].key).x;
    Write(draw, type.bold, Ui(15.0f),
          {i == 0 ? x + side * 0.3f : x + slot / 2.0f - key + Ui(4.0f),
           row + Ui(24.0f)},
          kAsh, view.skills[i].key);
    if (i == 0) {
      continue;
    }
    // Where the slab has broken between one and the next.
    const auto seed = static_cast<uint32_t>(40 + i * 9);
    const float edge = x - step / 2.0f;
    Path crack;
    for (int k = 0; k <= 5; ++k) {
      crack.push_back(
          {edge + Ui(9.0f) * (Chance(seed + static_cast<uint32_t>(k)) - 0.5f),
           row - Ui(34.0f) + Ui(16.0f) * static_cast<float>(k)});
    }
    Stroke(draw, Moved(crack, {Ui(1.6f), Ui(0.6f)}), Swelling(Ui(2.0f)),
           Mixed(kFace, kLit, 0.5f));
    Stroke(draw, crack, Swelling(Ui(3.0f)), kShade);
  }
  // Experience sets along the foot of the screen.
  const float y = view.screen.y - Ui(5.0f);
  Stroke(draw, Between({ledge.left, y}, {ledge.right, y}), Even(Ui(5.0f)),
         IM_COL32(12, 9, 9, 255));
  Stroke(
      draw,
      Between({ledge.left, y},
              {ledge.left + (ledge.right - ledge.left) * view.experience, y}),
      Even(Ui(3.0f)), kBrass);
  const float side = Ui(40.0f);
  const float room =
      (view.screen.x - Ui(22.0f) - ledge.menu - Ui(14.0f)) /
      static_cast<float>(std::max<std::size_t>(view.menu.size(), 1));
  for (std::size_t i = 0; i < view.menu.size(); ++i) {
    const MenuEntry& entry = view.menu[i];
    const float x =
        ledge.menu + Ui(18.0f) + (static_cast<float>(i) + 0.5f) * room;
    Inlaid(draw, IconNamed(entry.icon), {x, shelf + Ui(33.0f)}, side,
           {.body = entry.open ? kHot : kBrass, .other = kAsh});
    const float key = Extent(type.bold, Ui(14.0f), entry.key).x;
    Write(draw, type.bold, Ui(14.0f), {x - key / 2.0f, shelf + Ui(55.0f)},
          kDust, entry.key);
  }
}

void DrawTarget(ImDrawList* draw, const View& view, const Type& type) {
  // A lintel over the top of the screen, whose edge has the compass's notches.
  const Target& target = view.target;
  const float middle = view.screen.x / 2.0f;
  const float half = Ui(330.0f);
  const float strip = Ui(34.0f);
  const float deep = Ui(118.0f);
  const Path outline = {{middle - half - Ui(60.0f), -Ui(12.0f)},
                        {middle + half + Ui(60.0f), -Ui(12.0f)},
                        {middle + half + Ui(34.0f), strip},
                        {middle + half * 0.86f, strip + Ui(14.0f)},
                        {middle + half * 0.78f, deep - Ui(8.0f)},
                        {middle + half * 0.2f, deep + Ui(2.0f)},
                        {middle - half * 0.5f, deep - Ui(5.0f)},
                        {middle - half * 0.66f, deep + Ui(8.0f)},
                        {middle - half * 0.94f, deep - Ui(18.0f)},
                        {middle - half * 0.98f, strip + Ui(8.0f)},
                        {middle - half - Ui(40.0f), strip - Ui(5.0f)}};
  Slab(draw, Chipped(outline, 51, Ui(52.0f), Ui(5.0f)), 52, Ui(11.0f));
  constexpr float kPi = std::numbers::pi_v<float>;
  constexpr float kShown = 1.7f;
  for (int i = 0; i < 48; ++i) {
    float a = 2.0f * kPi * static_cast<float>(i) / 48.0f - view.ground.heading;
    a = std::remainder(a, 2.0f * kPi);
    if (std::fabs(a) > kShown) {
      continue;
    }
    const float x = middle + half * a / kShown;
    if (i % 12 == 0) {
      const std::string letter(1, "NESW"[i / 12]);
      Letters(draw, {x - CutWidth(letter, Ui(17.0f)) / 2.0f, Ui(7.0f)},
              Ui(17.0f), letter, i == 0 ? kHot : kBrass, 2.0f);
      continue;
    }
    const float tall = Ui(i % 6 == 0 ? 15.0f : i % 3 == 0 ? 10.0f : 6.0f);
    Stroke(draw, Between({x + 1.0f, 1.0f}, {x + 1.0f, tall + 1.5f}, 4),
           Tapering(Ui(4.6f)), Mixed(kFace, kLit, 0.6f));
    Stroke(draw, Between({x, 0.0f}, {x, tall}, 4), Tapering(Ui(4.0f)), kShade);
  }
  const Path here = {{middle - Ui(7.0f), Ui(31.0f)},
                     {middle, Ui(24.0f)},
                     {middle + Ui(7.0f), Ui(31.0f)}};
  Fill(draw, here, kHot);
  const float face = Ui(74.0f);
  const float left = middle - half * 0.92f;
  Inlaid(draw, IconNamed(target.icon), {left + face * 0.52f, strip + Ui(41.0f)},
         face, {.body = kAsh});
  const float x = left + face + Ui(18.0f);
  const float right = middle + half * 0.72f;
  Letters(draw, {x, Ui(45.0f)}, Ui(23.0f), target.who.name, kAsh, 1.8f);
  const std::string level = absl::StrCat("Level ", target.who.level);
  Write(draw, type.bold, Ui(16.0f),
        {right - Extent(type.bold, Ui(16.0f), level).x, Ui(48.0f)}, kDust,
        level);
  Seam(draw, {x, Ui(88.0f)}, {right, Ui(89.0f)}, Ui(20.0f), target.who.share(),
       55);
  if (target.cast.empty()) {
    return;
  }
  const float y = deep + Ui(16.0f);
  Loose(draw, type.bold, Ui(21.0f), {x, y}, kWhiteHot, target.cast);
  const float from =
      x + Extent(type.bold, Ui(21.0f), target.cast).x + Ui(14.0f);
  Path crack;
  constexpr int kPieces = 12;
  for (int i = 0; i <= kPieces; ++i) {
    crack.push_back(
        {from + (right - from) * static_cast<float>(i) / kPieces,
         y + Ui(14.0f) +
             Ui(9.0f) * (Chance(static_cast<uint32_t>(60 + i)) - 0.5f)});
  }
  Stroke(draw, crack, Even(Ui(5.0f)), Faded(kShade, 0.85f));
  const auto gone = static_cast<std::ptrdiff_t>(
      std::lround(target.wound * static_cast<float>(kPieces)) + 1);
  if (gone > 1) {
    Stroke(draw, Path(crack.begin(), crack.begin() + gone), Even(Ui(3.2f)),
           kHot);
  }
}

void DrawParty(ImDrawList* draw, const View& view, const Type& type) {
  // Standing stones, whose seams fill from the ground up.
  float x = Ui(30.0f);
  uint32_t seed = 90;
  for (const Person& person : view.party) {
    const float wide = Ui(74.0f);
    const float tall = Ui(96.0f + 12.0f * Chance(seed));
    const float foot = Ui(136.0f);
    const float top = foot - tall;
    const float lean = Ui(7.0f) * (Chance(seed + 1u) - 0.5f);
    const Path outline = {{x + Ui(10.0f) + lean, top + Ui(9.0f)},
                          {x + wide * 0.55f + lean, top},
                          {x + wide - Ui(5.0f) + lean, top + Ui(16.0f)},
                          {x + wide, foot - Ui(20.0f)},
                          {x + wide - Ui(6.0f), foot},
                          {x + Ui(5.0f), foot + Ui(2.0f)},
                          {x, foot - Ui(28.0f)}};
    Slab(draw, Chipped(outline, seed, Ui(30.0f), Ui(3.0f)), seed + 2u,
         Ui(8.0f));
    const std::string first = person.name.substr(0, 1);
    Letters(draw,
            {x + Ui(30.0f) - CutWidth(first, Ui(32.0f)) / 2.0f + lean * 0.6f,
             top + Ui(34.0f)},
            Ui(32.0f), first, Mixed(person.cloth, kAsh, 0.5f), 2.1f);
    const ImVec2 low{x + wide - Ui(17.0f), foot - Ui(12.0f)};
    const ImVec2 high{low.x + lean * 0.7f, top + Ui(26.0f)};
    Stroke(draw, Moved(Between(low, high), {Ui(1.4f), Ui(1.0f)}),
           Even(Ui(12.0f)), Mixed(kFace, kLit, 0.6f));
    Stroke(draw, Between(low, high), Even(Ui(12.0f)), IM_COL32(12, 9, 9, 255));
    const ImVec2 full{low.x + (high.x - low.x) * person.share(),
                      low.y + (high.y - low.y) * person.share()};
    Stroke(draw, Between(low, full), Even(Ui(9.0f)), kDeepRed);
    Stroke(draw,
           Between({low.x, low.y - Ui(1.0f)}, {full.x, full.y + Ui(2.0f)}),
           Even(Ui(6.0f)), kHot);
    const float name = Extent(type.bold, Ui(16.0f), person.name).x;
    Loose(draw, type.bold, Ui(16.0f),
          {x + (wide - name) / 2.0f, foot + Ui(8.0f)},
          person.share() < 0.4f ? kWhiteHot : kAsh, person.name);
    x += wide + Ui(24.0f);
    seed += 23;
  }
}

void DrawMap(ImDrawList* draw, const View& view, const Type& type) {
  // The land itself, cut in relief.
  const float side = Ui(236.0f);
  const ImVec2 min{view.screen.x - side - Ui(34.0f), Ui(30.0f)};
  const ImVec2 max{min.x + side, min.y + side};
  const float rim = Ui(18.0f);
  const Path outline = {{min.x - rim, min.y + Ui(30.0f)},
                        {min.x + Ui(26.0f), min.y - rim},
                        {max.x - Ui(60.0f), min.y - rim + Ui(4.0f)},
                        {max.x + rim, min.y - Ui(4.0f)},
                        {max.x + rim - Ui(5.0f), max.y - Ui(46.0f)},
                        {max.x - Ui(22.0f), max.y + rim},
                        {min.x + Ui(70.0f), max.y + rim - Ui(5.0f)},
                        {min.x - rim + Ui(4.0f), max.y - Ui(10.0f)}};
  Slab(draw, Chipped(outline, 121, Ui(44.0f), Ui(6.0f)), 122, Ui(12.0f));
  const Ground& ground = view.ground;
  constexpr int kCells = 17;
  constexpr std::size_t kAcross = kCells + 1;
  struct Corner {
    ImVec2 at;
    ImVec2 land;
    float height = 0.0f;
  };
  std::array<Corner, kAcross * kAcross> corners;
  const float step = 2.0f * ground.around / kCells;
  for (std::size_t j = 0; j < kAcross; ++j) {
    for (std::size_t i = 0; i < kAcross; ++i) {
      const auto k = static_cast<uint32_t>(700 + j * kAcross + i);
      const bool side_on = i == 0 || i == kCells;
      const bool end_on = j == 0 || j == kCells;
      const float x =
          static_cast<float>(i) + (side_on ? 0.0f : 0.62f * (Chance(k) - 0.5f));
      const float z = static_cast<float>(j) +
                      (end_on ? 0.0f : 0.62f * (Chance(k + 400u) - 0.5f));
      Corner& corner = corners[j * kAcross + i];
      corner.land = {ground.x - ground.around + x * step,
                     ground.z - ground.around + z * step};
      corner.at = OnMap(ground, min, max, corner.land.x, corner.land.y);
      corner.height = ground.height(corner.land.x, corner.land.y);
    }
  }
  const ImDrawListFlags kept = draw->Flags;
  draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
  const auto facet = [&](const Corner& a, const Corner& b, const Corner& c) {
    const ImVec2 p{b.land.x - a.land.x, b.land.y - a.land.y};
    const ImVec2 q{c.land.x - a.land.x, c.land.y - a.land.y};
    const float u = b.height - a.height;
    const float v = c.height - a.height;
    const float area = p.x * q.y - p.y * q.x;
    const float along = (u * q.y - v * p.y) / area;
    const float down = (v * p.x - u * q.x) / area;
    const float light =
        std::clamp(2.6f * (0.55f * along + 0.8f * down), -0.8f, 0.7f);
    const ImU32 face =
        Mixed(IM_COL32(88, 79, 74, 255), IM_COL32(140, 127, 116, 255),
              std::clamp((a.height + b.height + c.height) / 36.0f, 0.0f, 1.0f));
    draw->AddTriangleFilled(
        a.at, b.at, c.at,
        light > 0.0f ? Mixed(face, kAsh, light) : Mixed(face, kShade, -light));
  };
  for (std::size_t j = 0; j < kCells; ++j) {
    for (std::size_t i = 0; i < kCells; ++i) {
      const Corner& a = corners[j * kAcross + i];
      const Corner& b = corners[j * kAcross + i + 1];
      const Corner& c = corners[(j + 1) * kAcross + i + 1];
      const Corner& d = corners[(j + 1) * kAcross + i];
      if ((i + j) % 2 == 0) {
        facet(a, b, c);
        facet(a, c, d);
      } else {
        facet(a, b, d);
        facet(b, c, d);
      }
    }
  }
  const Shore shore = ShoreOf(ground, min, max, 40);
  constexpr ImU32 kPolish = IM_COL32(22, 32, 40, 255);
  for (const Path& piece : shore.water) {
    draw->AddConvexPolyFilled(piece.data(), static_cast<int>(piece.size()),
                              kPolish);
  }
  draw->Flags = kept;
  for (const auto& [a, b] : shore.lines) {
    Stroke(draw, {{a.x, a.y + Ui(1.4f)}, {b.x, b.y + Ui(1.4f)}}, Even(Ui(2.0f)),
           kAsh);
    Stroke(draw, {a, b}, Even(Ui(2.4f)), kShade);
  }
  const Path frame = Rect(min, max);
  for (std::size_t i = 0; i < 4; ++i) {
    const ImVec2 a = frame[i];
    const ImVec2 b = frame[(i + 1) % 4];
    const Path in = Grown(frame, -Ui(5.0f));
    Quad(draw, a, b, in[(i + 1) % 4], in[i], Lighted(kFace, -Facing(a, b)));
  }
  std::vector<ImVec2> planted;
  for (const ImVec2 tree : ground.trees) {
    const ImVec2 at = OnMap(ground, min, max, tree.x, tree.y);
    if (at.x > min.x + Ui(9.0f) && at.x < max.x - Ui(9.0f) &&
        at.y > min.y + Ui(9.0f) && at.y < max.y - Ui(9.0f) &&
        std::ranges::none_of(planted, [&](ImVec2 other) {
          return std::hypot(other.x - at.x, other.y - at.y) < Ui(10.0f);
        })) {
      planted.push_back(at);
      const float r = Ui(4.6f);
      Fill(draw,
           {{at.x, at.y - r}, {at.x, at.y + r}, {at.x - r, at.y + r * 0.7f}},
           kLit);
      Fill(draw,
           {{at.x, at.y - r}, {at.x + r, at.y + r * 0.7f}, {at.x, at.y + r}},
           kShade);
    }
  }
  for (const ImVec2 stake : ground.wall) {
    const ImVec2 at = OnMap(ground, min, max, stake.x, stake.y);
    Fill(draw, Round({at.x + Ui(0.8f), at.y + Ui(1.2f)}, Ui(2.0f), 6), kShade);
    Fill(draw, Round(at, Ui(1.6f), 6), kAsh);
  }
  for (const Ground::House& house : ground.houses) {
    const ImVec2 at = OnMap(ground, min, max, house.x, house.z);
    const float r = Ui(house.tower ? 4.0f : 6.0f);
    Fill(draw, Rect({at.x - r, at.y - r * 0.4f}, {at.x + r, at.y + r}), kShade);
    Fill(draw,
         {{at.x - r, at.y - r * 0.4f},
          {at.x, at.y - r * 1.4f},
          {at.x + r, at.y - r * 0.4f}},
         kBrass);
  }
  for (const Ground::Spot& spot : ground.spots) {
    const ImVec2 at = OnMap(ground, min, max, spot.x, spot.z);
    if (at.x < min.x || at.x > max.x || at.y < min.y || at.y > max.y) {
      continue;
    }
    if (spot.what == "you") {
      const float c = std::sin(ground.heading);
      const float s = -std::cos(ground.heading);
      const float r = Ui(11.0f);
      const Path arrow = Clockwise({{at.x + c * r, at.y + s * r},
                                    {at.x - c * r * 0.7f - s * r * 0.6f,
                                     at.y - s * r * 0.7f + c * r * 0.6f},
                                    {at.x - c * r * 0.3f, at.y - s * r * 0.3f},
                                    {at.x - c * r * 0.7f + s * r * 0.6f,
                                     at.y - s * r * 0.7f - c * r * 0.6f}});
      Stroke(draw, arrow, Even(Ui(4.0f)), kShade, true);
      Fill(draw, arrow, kWhiteHot);
    } else if (spot.what == "ally" || spot.what == "foe" ||
               spot.what == "player") {
      const float r = Ui(spot.what == "player" ? 2.0f : 4.0f);
      Fill(draw, Round(at, r + Ui(1.2f), 7), kShade);
      Fill(draw, Round(at, r, 7),
           spot.what == "ally"  ? kBrass
           : spot.what == "foe" ? kHot
                                : kAsh);
    } else {
      Inlaid(draw, IconNamed(spot.what == "target" ? "skull" : spot.what), at,
             Ui(17.0f), {.body = kAsh});
    }
  }
  const float tall = Ui(17.0f);
  const float wide = CutWidth(ground.name, tall) + Ui(28.0f);
  const ImVec2 plaque{max.x - wide - Ui(2.0f), max.y - Ui(8.0f)};
  Slab(draw,
       Broken(plaque, {plaque.x + wide, plaque.y + Ui(36.0f)}, 131, Ui(30.0f),
              Ui(3.0f)),
       132, Ui(6.0f));
  Letters(draw, {plaque.x + Ui(14.0f), plaque.y + Ui(9.0f)}, tall, ground.name,
          kBrass, 1.9f);
  float y = plaque.y + Ui(48.0f);
  const float right = view.screen.x - Ui(26.0f);
  const auto line = [&](ImFont* font, float size, ImU32 color,
                        const std::string& text) {
    const ImVec2 extent = Extent(font, size, text);
    Loose(draw, font, size, {right - extent.x, y}, color, text);
    y += extent.y + Ui(2.0f);
  };
  if (const std::string crowd = CrowdLine(view.plates); !crowd.empty()) {
    line(type.text, Ui(17.0f), kDust, crowd);
  }
  y += Ui(12.0f);
  for (const Quest& quest : view.quests) {
    line(type.bold, Ui(19.0f), kBrass, quest.name);
    line(type.text, Ui(17.0f), kAsh,
         absl::StrCat(quest.done, " of ", quest.of, " ", quest.wanted));
    y += Ui(8.0f);
  }
}

void DrawTalk(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  const Ledge ledge = LedgeOf(view);
  float y = ledge.low - Ui(26.0f);
  for (std::size_t i = view.chat.size(); i-- > 0;) {
    const Said& said = view.chat[i];
    const std::string who = absl::StrCat(said.who, "  ");
    y -= size * 1.34f;
    Loose(draw, type.bold, size, {Ui(26.0f), y},
          said.how == Said::How::kParty     ? kBrass
          : said.how == Said::How::kWhisper ? kWhiteHot
                                            : kDust,
          who);
    Loose(draw, type.text, size,
          {Ui(26.0f) + Extent(type.bold, size, who).x, y}, kAsh, said.text);
  }
  y = view.screen.y - Ui(96.0f);
  const float right = view.screen.x - Ui(26.0f);
  for (std::size_t i = view.events.size(); i-- > 0;) {
    const Event& event = view.events[i];
    y -= size * 1.5f;
    const float words = Extent(type.text, size, event.text).x;
    Loose(draw, type.text, size, {right - words, y}, kAsh, event.text);
    const ImVec2 at{right - words - Ui(20.0f), y + size * 0.62f};
    DrawSilhouette(draw, IconNamed(event.icon), at, Ui(26.0f), kShade,
                   Ui(2.0f));
    DrawIcon(draw, IconNamed(event.icon), at, Ui(26.0f),
             {.body = event.tint, .other = kHot, .cut = kShade});
  }
}

void DrawPlates(ImDrawList* draw, const View& view, const Type& type) {
  const float size = Ui(18.0f);
  for (const ShownPlate& one : Settle(view.plates, type.bold, size, {})) {
    const Plate& plate = *one.plate;
    const ImVec2 at = plate.at;
    if (plate.kind == Plate::Kind::kTarget) {
      const Path shard = {{at.x - Ui(11.0f), at.y - Ui(30.0f)},
                          {at.x + Ui(4.0f), at.y - Ui(34.0f)},
                          {at.x + Ui(12.0f), at.y - Ui(24.0f)},
                          {at.x, at.y}};
      Stroke(draw, shard, Even(Ui(5.0f)), kShade, true);
      Fill(draw, shard, kHot);
      Fill(draw, {shard[0], shard[1], shard[3]}, kWhiteHot);
    } else if (plate.kind == Plate::Kind::kFoe) {
      Seam(draw, {at.x - Ui(30.0f), at.y - Ui(5.0f)},
           {at.x + Ui(30.0f), at.y - Ui(5.0f)}, Ui(10.0f), plate.health, 140);
    } else if (one.named) {
      const float wide = Extent(type.bold, size, plate.name).x;
      Loose(draw, type.bold, size, {at.x - wide / 2.0f, at.y - size * 1.3f},
            plate.kind == Plate::Kind::kAlly ? kBrass : kAsh, plate.name);
    } else if (plate.kind == Plate::Kind::kPlayer) {
      const Path chip = {{at.x - Ui(4.5f), at.y - Ui(7.0f)},
                         {at.x + Ui(3.5f), at.y - Ui(8.5f)},
                         {at.x + Ui(1.0f), at.y}};
      Stroke(draw, chip, Even(Ui(3.0f)), kShade, true);
      Fill(draw, chip, kAsh);
    }
  }
  for (const Hit& hit : view.hits) {
    WriteCut(draw, type.bold, Ui(hit.heavy ? 46.0f : 28.0f), hit.at,
             hit.heavy ? kWhiteHot : kAsh, kShade, Ui(hit.heavy ? 4.0f : 2.8f),
             hit.text);
  }
}

enum class Gone { kTopRight, kBottomLeft };

// A corner has come away, and lies by it.
float Tablet(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed, Gone gone,
             const std::string& title) {
  const float off = Ui(74.0f);
  Path outline;
  Path chip;
  if (gone == Gone::kTopRight) {
    outline = {{min.x + Ui(16.0f), min.y},
               {max.x - off, min.y + Ui(4.0f)},
               {max.x - off + Ui(14.0f), min.y + Ui(30.0f)},
               {max.x - Ui(26.0f), min.y + Ui(46.0f)},
               {max.x, min.y + off},
               {max.x - Ui(5.0f), max.y - Ui(24.0f)},
               {max.x - Ui(34.0f), max.y},
               {min.x + Ui(6.0f), max.y - Ui(5.0f)},
               {min.x - Ui(3.0f), min.y + Ui(28.0f)}};
    chip = {{max.x - off + Ui(18.0f), min.y + Ui(1.0f)},
            {max.x - Ui(2.0f), min.y - Ui(5.0f)},
            {max.x + Ui(10.0f), min.y + Ui(26.0f)},
            {max.x + Ui(9.0f), min.y + off - Ui(12.0f)},
            {max.x - Ui(16.0f), min.y + Ui(38.0f)},
            {max.x - off + Ui(30.0f), min.y + Ui(23.0f)}};
  } else {
    outline = {{min.x + Ui(40.0f), min.y + Ui(5.0f)},
               {max.x - Ui(90.0f), min.y},
               {max.x - Ui(12.0f), min.y + Ui(12.0f)},
               {max.x, min.y + Ui(60.0f)},
               {max.x - Ui(8.0f), max.y - Ui(3.0f)},
               {min.x + Ui(190.0f), max.y},
               {min.x + Ui(150.0f), max.y - Ui(34.0f)},
               {min.x + Ui(74.0f), max.y - Ui(48.0f)},
               {min.x + Ui(40.0f), max.y - Ui(92.0f)},
               {min.x, max.y - Ui(116.0f)},
               {min.x + Ui(4.0f), min.y + Ui(30.0f)}};
    chip = {{min.x - Ui(8.0f), max.y - Ui(100.0f)},
            {min.x + Ui(30.0f), max.y - Ui(78.0f)},
            {min.x + Ui(62.0f), max.y - Ui(36.0f)},
            {min.x + Ui(140.0f), max.y - Ui(22.0f)},
            {min.x + Ui(172.0f), max.y + Ui(10.0f)},
            {min.x + Ui(20.0f), max.y + Ui(14.0f)},
            {min.x - Ui(12.0f), max.y - Ui(20.0f)}};
  }
  Slab(draw, Chipped(outline, seed, Ui(58.0f), Ui(6.0f)), seed + 1u, Ui(15.0f));
  Slab(draw, chip, seed + 5u, Ui(9.0f));
  Letters(draw, {min.x + Ui(32.0f), min.y + Ui(28.0f)}, Ui(34.0f), title,
          kBrass, 1.8f);
  return min.y + Ui(88.0f);
}

}  // namespace

void DrawStoneHud(ImDrawList* draw, const View& view, const Type& type) {
  DrawPlates(draw, view, type);
  DrawParty(draw, view, type);
  DrawMap(draw, view, type);
  DrawTalk(draw, view, type);
  DrawTarget(draw, view, type);
  DrawFight(draw, view, type);
}

void DrawStoneBag(ImDrawList* draw, const View& view, const Type& type,
                  ImVec2 at) {
  constexpr int kColumns = 6;
  const float cell = Ui(80.0f);
  const int rows = (view.places + kColumns - 1) / kColumns;
  const ImVec2 max{
      at.x + kColumns * cell + Ui(56.0f),
      at.y + Ui(96.0f) + static_cast<float>(rows) * cell + Ui(116.0f)};
  const float top = Tablet(draw, at, max, 300, Gone::kTopRight, "Bag");
  const std::string gold = absl::StrCat(view.gold, " gold");
  Write(draw, type.bold, Ui(21.0f),
        {max.x - Ui(100.0f) - Extent(type.bold, Ui(21.0f), gold).x,
         at.y + Ui(36.0f)},
        kBrass, gold);
  const float left = at.x + Ui(28.0f);
  for (int i = 0; i < view.places; ++i) {
    const float x = left + static_cast<float>(i % kColumns) * cell;
    const float y = top + static_cast<float>(i / kColumns) * cell;
    const auto seed = static_cast<uint32_t>(320 + i * 9);
    const auto uneven = [&](uint32_t k) { return Ui(6.0f) * Chance(seed + k); };
    const float room = Ui(4.0f);
    const Path pit = {
        {x + room + uneven(0) + Ui(4.0f), y + room + uneven(1)},
        {x + cell - room - uneven(2), y + room + uneven(3)},
        {x + cell - room - uneven(4) * 0.5f, y + cell * 0.6f},
        {x + cell - room - uneven(5) - Ui(4.0f), y + cell - room - uneven(6)},
        {x + room + uneven(7), y + cell - room - uneven(8)},
        {x + room + uneven(3) * 0.5f, y + cell * 0.4f}};
    const bool pointed = i == view.pointed;
    Sunk(draw, pit, Ui(5.0f), pointed ? Mixed(kPit, kDeepRed, 0.55f) : kPit);
    if (static_cast<std::size_t>(i) >= view.bag.size()) {
      continue;
    }
    const Stack& stack = view.bag[static_cast<std::size_t>(i)];
    const ImVec2 middle{x + cell / 2.0f, y + cell / 2.0f};
    const float lean = 0.12f * (2.0f * Chance(seed + 11u) - 1.0f);
    DrawSilhouette(draw, IconNamed(stack.icon),
                   {middle.x + Ui(3.0f), middle.y + Ui(4.0f)}, Ui(52.0f),
                   IM_COL32(10, 8, 8, 255), 0.0f, lean);
    DrawIcon(draw, IconNamed(stack.icon), middle, Ui(52.0f),
             {.body = Mixed(stack.tint, kFace, 0.12f),
              .other = Mixed(stack.tint, kShade, 0.45f),
              .cut = Mixed(stack.tint, kShade, 0.75f)},
             lean);
    if (stack.count > 1) {
      const std::string count = absl::StrCat(stack.count);
      const ImVec2 extent = Extent(type.bold, Ui(18.0f), count);
      WriteCut(draw, type.bold, Ui(18.0f),
               {x + cell - extent.x - Ui(9.0f), y + cell - extent.y - Ui(5.0f)},
               kAsh, kShade, Ui(2.2f), count);
    }
  }
  if (view.pointed < 0 ||
      static_cast<std::size_t>(view.pointed) >= view.bag.size()) {
    return;
  }
  const Stack& stack = view.bag[static_cast<std::size_t>(view.pointed)];
  float y = top + static_cast<float>(rows) * cell + Ui(16.0f);
  Letters(draw, {left + Ui(6.0f), y}, Ui(21.0f), stack.name, kAsh, 1.8f);
  y += Ui(36.0f);
  for (const std::string& line : stack.lines) {
    Write(draw, type.text, Ui(19.0f), {left + Ui(6.0f), y}, kAsh, line);
    y += Ui(23.0f);
  }
}

void DrawStoneQuests(ImDrawList* draw, const View& view, const Type& type,
                     ImVec2 at) {
  const ImVec2 max{at.x + Ui(560.0f), at.y + Ui(560.0f)};
  float y = Tablet(draw, at, max, 400, Gone::kBottomLeft, "Quests") + Ui(6.0f);
  const float left = at.x + Ui(34.0f);
  const float right = max.x - Ui(40.0f);
  bool first = true;
  for (const Quest& quest : view.quests) {
    Letters(draw, {left, y}, Ui(21.0f), quest.name, kAsh, 1.8f);
    y += Ui(32.0f);
    if (first) {
      const float size = std::round(Ui(20.0f));
      const char* words = quest.text.c_str();
      const char* end = words + quest.text.size();
      while (words < end) {
        const char* stop =
            type.text->CalcWordWrapPosition(size, words, end, right - left);
        stop += stop == words ? 1 : 0;
        Write(draw, type.text, size, {left, y}, kAsh, std::string(words, stop));
        words = stop;
        while (words < end && *words == ' ') {
          ++words;
        }
        y += Ui(26.0f);
      }
      Write(draw, type.text, Ui(17.0f), {left, y + Ui(2.0f)}, kDust,
            absl::StrCat("Asked by the ", quest.giver));
      y += Ui(36.0f);
    }
    float x = left + Ui(4.0f);
    for (int i = 0; i < quest.of; ++i) {
      const Path notch = Between({x + Ui(5.0f), y}, {x, y + Ui(30.0f)});
      Stroke(draw, Moved(notch, Ui(ImVec2{1.6f, 1.2f})), Swelling(Ui(9.0f)),
             Mixed(kFace, kLit, 0.7f));
      Stroke(draw, notch, Swelling(Ui(9.0f)), kShade);
      if (i < quest.done) {
        Stroke(draw, notch, Swelling(Ui(6.4f)), kBrass);
      }
      x += Ui(18.0f);
    }
    Write(draw, type.text, Ui(20.0f), {x + Ui(10.0f), y + Ui(4.0f)}, kAsh,
          absl::StrCat(quest.done, " of ", quest.of, " ", quest.wanted));
    y += Ui(48.0f);
    if (first) {
      x = left;
      for (const Stack& prize : quest.prizes) {
        const ImVec2 min{x, y};
        const ImVec2 to{x + Ui(64.0f), y + Ui(64.0f)};
        Sunk(draw, Broken(min, to, 420, Ui(40.0f), Ui(4.0f)), Ui(5.0f), kPit);
        DrawIcon(draw, IconNamed(prize.icon), {x + Ui(32.0f), y + Ui(32.0f)},
                 Ui(46.0f),
                 {.body = prize.tint,
                  .other = Mixed(prize.tint, kShade, 0.45f),
                  .cut = Mixed(prize.tint, kShade, 0.75f)});
        const std::string name =
            prize.count > 1 ? absl::StrCat(prize.count, " ", prize.name)
                            : prize.name;
        Write(draw, type.text, Ui(20.0f), {x + Ui(76.0f), y + Ui(8.0f)}, kAsh,
              name);
        Write(draw, type.text, Ui(18.0f), {x + Ui(76.0f), y + Ui(33.0f)}, kDust,
              absl::StrCat(quest.experience, " experience"));
      }
      y += Ui(92.0f);
      Path crack;
      for (int i = 0; i <= 14; ++i) {
        crack.push_back(
            {left + (right - left) * static_cast<float>(i) / 14,
             y - Ui(8.0f) +
                 Ui(10.0f) * (Chance(static_cast<uint32_t>(430 + i)) - 0.5f)});
      }
      Stroke(draw, Moved(crack, Ui(ImVec2{0.6f, 1.6f})), Swelling(Ui(2.6f)),
             Mixed(kFace, kLit, 0.6f));
      Stroke(draw, crack, Swelling(Ui(3.4f)), kShade);
      y += Ui(18.0f);
    }
    first = false;
  }
}

}  // namespace nanommo::looks
