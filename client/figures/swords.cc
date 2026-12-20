#include "client/figures/swords.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/weapons.h"
#include "common/content/weapons.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// The first sword's parts, as shares of its length, as they were measured on
// Quaternius's model.
constexpr float kBlade = 0.718f;
constexpr float kWidth = 0.112f;
constexpr float kSwell = 0.0f;
constexpr float kPoint = 0.315f;
constexpr float kGuard = 0.158f;
constexpr float kDroop = 0.006f;
constexpr uint32_t kWraps = 7;
constexpr uint32_t kSteel = 0x5D6375FF;
constexpr uint32_t kEdge = 0x8F8E90FF;
constexpr uint32_t kHilt = 0x7E7E74FF;
constexpr uint32_t kWrap = 0x63484BFF;

// And those the items leave as they are, from the same model.
constexpr float kPommel = 0.03f;       // How tall the pommel is.
constexpr float kPommelWide = 0.027f;  // How far out it reaches across.
constexpr float kPommelDeep = 0.018f;  // And toward the flat.
constexpr float kCore = 0.012f;       // How thick the grip is, from its middle.
constexpr float kWrapped = 0.016f;    // And over its wrapping.
constexpr float kGuardTall = 0.027f;  // How tall the guard is at its ends.
constexpr float kGuardDeep = 0.0127f;  // How far it stands out of the flat.
constexpr float kPeak = 0.011f;        // How far its middle rises over the
                                       // blade's foot.
constexpr float kShoulder = 1.2f;      // How much wider the blade's foot is.
constexpr float kTaper = 0.82f;    // How narrow it is where its point starts.
constexpr float kThick = 0.0053f;  // Half the blade's thickness.
constexpr float kFlat = 0.76f;     // How much of the blade's width is flat.
constexpr int kRound = 6;          // How many sides the grip has.

// The corners of a square bar's side are this much further out than its
// middle.
constexpr float kCorner = std::numbers::sqrt2_v<float>;

// The grip's core, under its wrapping.
Color Darker(Color color) {
  const auto down = [](unsigned char c) {
    return static_cast<unsigned char>(c * 2 / 3);
  };
  return {down(color.r), down(color.g), down(color.b), color.a};
}

}  // namespace

void AddBar(std::vector<Face>& faces, const std::vector<Vector3>& path,
            const std::vector<Vector2>& radii, int sides, float turn,
            const std::vector<Color>& colors) {
  const auto along = [&](std::size_t k) {
    const std::size_t from = k == 0 ? 0 : k - 1;
    const std::size_t to = std::min(k + 1, path.size() - 1);
    return Vector3Normalize(Vector3Subtract(path[to], path[from]));
  };
  // Each ring square to the bar where it is, turned as little as it can be
  // from the one before.
  Vector3 side = Vector3CrossProduct({0.0f, 0.0f, 1.0f}, along(0));
  if (Vector3Length(side) < 0.1f) {
    side = Vector3CrossProduct({1.0f, 0.0f, 0.0f}, along(0));
  }
  side = Vector3Normalize(side);
  std::vector<std::vector<Vector3>> rings;
  for (std::size_t k = 0; k < path.size(); ++k) {
    const Vector3 forward = along(k);
    side = Vector3Normalize(Vector3Subtract(
        side, Vector3Scale(forward, Vector3DotProduct(side, forward))));
    const Vector3 other = Vector3CrossProduct(forward, side);
    std::vector<Vector3> ring;
    for (int s = 0; s < sides; ++s) {
      const float angle = turn + kTurn * static_cast<float>(s) / sides;
      ring.push_back(Vector3Add(
          path[k],
          Vector3Add(Vector3Scale(side, std::cos(angle) * radii[k].x),
                     Vector3Scale(other, std::sin(angle) * radii[k].y))));
    }
    rings.push_back(std::move(ring));
  }
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = Vector3Lerp(path[k], path[k + 1], 0.5f);
    for (int s = 0; s < sides; ++s) {
      const int next = (s + 1) % sides;
      AddFacing(faces, rings[k][s], rings[k][next], rings[k + 1][next], inside,
                colors[k]);
      AddFacing(faces, rings[k][s], rings[k + 1][next], rings[k + 1][s], inside,
                colors[k]);
    }
  }
  // The ends, flat, each facing away from a point a little inside the bar.
  const std::size_t last = path.size() - 1;
  const Vector3 into_first = Vector3Add(path[0], Vector3Scale(along(0), 0.01f));
  const Vector3 into_last =
      Vector3Subtract(path[last], Vector3Scale(along(last), 0.01f));
  for (int s = 1; s + 1 < sides; ++s) {
    AddFacing(faces, rings[0][0], rings[0][s], rings[0][s + 1], into_first,
              colors.front());
    AddFacing(faces, rings[last][0], rings[last][s], rings[last][s + 1],
              into_last, colors.back());
  }
}

namespace {

// The blade, from the guard, at from, as long as length, its half-width at
// each share of its length, from its foot to its point, and its flat and
// edges in their colours, with the flat facing along z. A curved blade bows
// back toward -x by curve at its point, with its back blunt and thick and
// its edge on +x alone.
void AddBlade(std::vector<Face>& faces, float from, float length,
              const std::vector<std::pair<float, float>>& profile, Color steel,
              Color edge, float curve) {
  const bool single = curve != 0.0f;
  // Around it, the left edge, the front's flat, the right edge, the back's
  // flat, and each side's colour.
  const std::array<Color, 6> colors =
      single ? std::array<Color, 6>{steel, steel, edge, edge, steel, steel}
             : std::array<Color, 6>{edge, steel, edge, edge, steel, edge};
  // How far the blade's middle is bowed back at a share of its length.
  const auto bow = [&](float t) { return -curve * t * t; };
  const auto ring = [&](float t, float half) {
    // It thins toward its point.
    const float thick = kThick * std::clamp((1.0f - t) * 4.0f, 0.35f, 1.0f);
    const float y = from + t * length;
    const float x = bow(t);
    if (single) {
      return std::array<Vector3, 6>{{{x - half, y, 0.0f},
                                     {x - half * 0.97f, y, thick * 1.25f},
                                     {x + half * 0.5f, y, thick * 0.9f},
                                     {x + half, y, 0.0f},
                                     {x + half * 0.5f, y, -thick * 0.9f},
                                     {x - half * 0.97f, y, -thick * 1.25f}}};
    }
    return std::array<Vector3, 6>{{{x - half, y, 0.0f},
                                   {x - half * kFlat, y, thick},
                                   {x + half * kFlat, y, thick},
                                   {x + half, y, 0.0f},
                                   {x + half * kFlat, y, -thick},
                                   {x - half * kFlat, y, -thick}}};
  };
  for (std::size_t k = 0; k + 1 < profile.size(); ++k) {
    const auto [t0, half0] = profile[k];
    const auto [t1, half1] = profile[k + 1];
    const std::array<Vector3, 6> low = ring(t0, half0);
    const std::array<Vector3, 6> high = ring(t1, half1);
    const Vector3 inside{bow((t0 + t1) / 2.0f),
                         from + (t0 + t1) / 2.0f * length, 0.0f};
    for (std::size_t s = 0; s < 6; ++s) {
      const std::size_t next = (s + 1) % 6;
      AddFacing(faces, low[s], low[next], high[next], inside, colors[s]);
      AddFacing(faces, low[s], high[next], high[s], inside, colors[s]);
    }
  }
  const auto [t, half] = profile.back();
  const std::array<Vector3, 6> top = ring(t, half);
  const Vector3 tip{bow(1.0f), from + length, 0.0f};
  const Vector3 inside{bow(t), from + t * length, 0.0f};
  for (std::size_t s = 0; s < 6; ++s) {
    AddFacing(faces, top[s], top[(s + 1) % 6], tip, inside, colors[s]);
  }
}

// Whether what the look makes is a staff, which comes after the other
// weapons in ForgeItem.
bool HeldStaff(const items::Look& look) {
  return look.has_staff() && !look.has_sword() && !look.has_polearm() &&
         !look.has_axe() && !look.has_mace();
}

}  // namespace

std::vector<Face> ForgeSword(const items::Sword& sword) {
  const float blade = sword.has_blade() ? sword.blade() : kBlade;
  const float width = sword.has_width() ? sword.width() : kWidth;
  const float swell = sword.has_swell() ? sword.swell() : kSwell;
  const float point = sword.has_point() ? sword.point() : kPoint;
  const float guard = sword.has_guard() ? sword.guard() : kGuard;
  const float droop = sword.has_droop() ? sword.droop() : kDroop;
  const int wraps = static_cast<int>(
      std::max(1u, sword.has_wraps() ? sword.wraps() : kWraps));
  const Color steel = GetColor(sword.has_steel() ? sword.steel() : kSteel);
  const Color edge = GetColor(sword.has_edge() ? sword.edge() : kEdge);
  const Color hilt = GetColor(sword.has_hilt() ? sword.hilt() : kHilt);
  const Color wrap = GetColor(sword.has_wrap() ? sword.wrap() : kWrap);
  const float curve = sword.curve();
  const float foot = 1.0f - blade;
  std::vector<Face> faces;

  // The pommel, a block that flares a little and then narrows into the grip.
  AddBar(faces,
         {{0.0f, 0.0f, 0.0f},
          {0.0f, kPommel * 0.63f, 0.0f},
          {0.0f, kPommel, 0.0f}},
         {{kPommelWide * 0.93f * kCorner, kPommelDeep * kCorner},
          {kPommelWide * kCorner, kPommelDeep * kCorner},
          {kCore * kCorner, kCore * kCorner}},
         4, kTurn / 8.0f, {hilt, hilt});

  // The grip, its turns of wrapping fuller than the dark core between them.
  const float grip_to = foot - 0.042f;
  const float turn = (grip_to - kPommel) / static_cast<float>(wraps);
  std::vector<Vector3> grip;
  std::vector<Vector2> grip_radii;
  std::vector<Color> grip_colors;
  const auto ring = [&](float y, float r) {
    grip.push_back({0.0f, y, 0.0f});
    grip_radii.push_back({r, r});
  };
  ring(kPommel, kCore);
  for (int k = 0; k < wraps; ++k) {
    const float y = kPommel + turn * static_cast<float>(k);
    ring(y + turn * 0.12f, kCore);
    ring(y + turn * 0.3f, kWrapped);
    ring(y + turn * 0.7f, kWrapped);
    ring(y + turn * 0.88f, kCore);
    grip_colors.insert(grip_colors.end(), {Darker(wrap), wrap, wrap, wrap});
  }
  ring(grip_to, kCore);
  grip_colors.push_back(Darker(wrap));
  AddBar(faces, grip, grip_radii, kRound, 0.0f, grip_colors);

  // The guard, across the blade's foot, taller toward its ends, which bend
  // toward the grip as far as its droop, and its middle rising in a peak onto
  // the blade.
  const float middle = foot - kGuardTall * 0.55f;
  std::vector<Vector3> bar;
  std::vector<Vector2> bar_radii;
  constexpr int kGuardSteps = 8;
  for (int k = 0; k <= kGuardSteps; ++k) {
    const float u = 2.0f * static_cast<float>(k) / kGuardSteps - 1.0f;
    bar.push_back({u * guard / 2.0f, middle - droop * u * u, 0.0f});
    bar_radii.push_back({kGuardTall / 2.0f * (0.6f + 0.4f * u * u) * kCorner,
                         kGuardDeep * kCorner});
  }
  AddBar(faces, bar, bar_radii, 4, kTurn / 8.0f,
         std::vector<Color>(kGuardSteps, hilt));
  // A wedge over its middle, its ridge running through the blade.
  const float spread = width * kShoulder / 2.0f;
  const float top = foot + kPeak;
  const std::array<Vector3, 6> wedge{{{-spread, middle, -kGuardDeep},
                                      {spread, middle, -kGuardDeep},
                                      {spread, middle, kGuardDeep},
                                      {-spread, middle, kGuardDeep},
                                      {0.0f, top, -kGuardDeep},
                                      {0.0f, top, kGuardDeep}}};
  const Vector3 in_wedge{0.0f, middle + (top - middle) * 0.3f, 0.0f};
  for (const auto& [a, b, c] : std::array<std::array<int, 3>, 6>{{{0, 3, 5},
                                                                  {0, 5, 4},
                                                                  {1, 4, 5},
                                                                  {1, 5, 2},
                                                                  {3, 2, 5},
                                                                  {0, 4, 1}}}) {
    AddFacing(faces, wedge[a], wedge[b], wedge[c], in_wedge, hilt);
  }
  // And a collar under it, round the top of the grip.
  constexpr float kCollar = 0.018f;
  AddBar(faces, {{0.0f, grip_to, 0.0f}, {0.0f, middle, 0.0f}},
         {{kCollar * kCorner, kCollar * kCorner},
          {kCollar * kCorner, kCollar * kCorner}},
         4, kTurn / 8.0f, {hilt});

  // The blade's half-width up its length, wider at the shoulders with a notch
  // each side, then narrowing to the point unless it swells in the middle.
  const float half = width / 2.0f;
  std::vector<std::pair<float, float>> profile{{0.0f, half * kShoulder},
                                               {0.093f, half},
                                               {0.096f, half * 0.78f},
                                               {0.109f, half}};
  const float waist = 1.0f - point;
  const auto full = [&](float s) {
    return half * (1.0f + (kTaper - 1.0f) * s +
                   swell * std::sin(std::numbers::pi_v<float> * s));
  };
  constexpr int kBody = 10;
  for (int k = 1; k <= kBody; ++k) {
    const float s = static_cast<float>(k) / kBody;
    profile.emplace_back(0.109f + (waist - 0.109f) * s, full(s));
  }
  constexpr int kTip = 8;
  for (int k = 1; k < kTip; ++k) {
    const float u = static_cast<float>(k) / kTip;
    profile.emplace_back(waist + point * u,
                         full(1.0f) * std::pow(1.0f - u * u, 0.75f));
  }
  AddBlade(faces, foot, blade, profile, steel, edge, curve);
  return faces;
}

std::vector<Face> ForgeFlask(const items::Flask& flask) {
  const Color liquid =
      GetColor(flask.has_liquid() ? flask.liquid() : 0xD83A3AFF);
  const Color glass = GetColor(flask.has_glass() ? flask.glass() : 0xCFE6EEFF);
  const Color cork = GetColor(flask.has_cork() ? flask.cork() : 0x9C6B3FFF);
  // Its radius at each height, from the bottom up: the body, two thirds full,
  // the shoulder and the neck, the lip and the cork.
  constexpr std::array<std::pair<float, float>, 15> kProfile = {{
      {0.0f, 0.15f},
      {0.015f, 0.22f},
      {0.06f, 0.28f},
      {0.14f, 0.32f},
      {0.24f, 0.33f},
      {0.34f, 0.31f},
      {0.42f, 0.25f},
      {0.48f, 0.15f},
      {0.52f, 0.085f},
      {0.68f, 0.08f},
      {0.7f, 0.105f},
      {0.74f, 0.105f},
      {0.75f, 0.075f},
      {0.8f, 0.085f},
      {0.9f, 0.08f},
  }};
  std::vector<Vector3> path;
  std::vector<Vector2> radii;
  std::vector<Color> colors;
  for (std::size_t k = 0; k < kProfile.size(); ++k) {
    const auto [y, r] = kProfile[k];
    path.push_back({0.0f, y, 0.0f});
    radii.push_back({r, r});
    if (k + 1 < kProfile.size()) {
      colors.push_back(k < 5 ? liquid : k < 11 ? glass : cork);
    }
  }
  std::vector<Face> faces;
  AddBar(faces, path, radii, 12, 0.0f, colors);
  return faces;
}

std::vector<Face> ForgeBone(const items::Bone& bone) {
  const Color color = GetColor(bone.has_color() ? bone.color() : 0xE8E0C8FF);
  const Color knob = {static_cast<unsigned char>(color.r * 9 / 10),
                      static_cast<unsigned char>(color.g * 9 / 10),
                      static_cast<unsigned char>(color.b * 9 / 10), color.a};
  std::vector<Face> faces;
  // The shaft, narrowest in its middle.
  AddBar(faces,
         {{0.0f, 0.14f, 0.0f},
          {0.0f, 0.3f, 0.0f},
          {0.0f, 0.5f, 0.0f},
          {0.0f, 0.7f, 0.0f},
          {0.0f, 0.86f, 0.0f}},
         {{0.05f, 0.05f},
          {0.042f, 0.042f},
          {0.038f, 0.038f},
          {0.042f, 0.042f},
          {0.05f, 0.05f}},
         8, 0.0f, {color, color, color, color});
  // Two knobs side by side at each end, each rounded off at both of its own.
  constexpr std::array<std::pair<float, float>, 5> kKnob = {{{0.0f, 0.02f},
                                                             {0.03f, 0.055f},
                                                             {0.08f, 0.065f},
                                                             {0.14f, 0.055f},
                                                             {0.2f, 0.03f}}};
  for (const float x : {-0.05f, 0.05f}) {
    for (const bool top : {false, true}) {
      std::vector<Vector3> path;
      std::vector<Vector2> radii;
      for (const auto [y, r] : kKnob) {
        path.push_back({x, top ? 1.0f - y : y, 0.0f});
        radii.push_back({r, r});
      }
      AddBar(faces, path, radii, 8, 0.0f, {knob, knob, knob, knob});
    }
  }
  return faces;
}

std::vector<Face> ForgePole(const items::Pole& pole) {
  const Color wood = GetColor(pole.has_wood() ? pole.wood() : 0x8A5A2EFF);
  const Color cork = GetColor(pole.has_cork() ? pole.cork() : 0xC8A070FF);
  const Color reel = GetColor(0x50555CFF);
  std::vector<Face> faces;
  AddBar(
      faces,
      {{0.0f, 0.0f, 0.0f},
       {0.0f, 0.02f, 0.0f},
       {0.0f, 0.2f, 0.0f},
       {0.0f, 0.22f, 0.0f}},
      {{0.012f, 0.012f}, {0.016f, 0.016f}, {0.016f, 0.016f}, {0.011f, 0.011f}},
      8, 0.0f, {cork, cork, cork});
  AddBar(faces,
         {{0.0f, 0.22f, 0.0f},
          {0.0f, 0.45f, 0.0f},
          {0.0f, 0.7f, 0.0f},
          {0.0f, 1.0f, 0.0f}},
         {{0.011f, 0.011f},
          {0.008f, 0.008f},
          {0.0055f, 0.0055f},
          {0.003f, 0.003f}},
         6, 0.0f, {wood, wood, wood});
  AddBar(faces, {{-0.018f, 0.26f, -0.03f}, {0.018f, 0.26f, -0.03f}},
         {{0.028f, 0.028f}, {0.028f, 0.028f}}, 10, 0.0f, {reel});
  return faces;
}

namespace {

// All of a look's faces, its glowing edge's among them.
std::vector<Face> ForgeWhole(const items::Look& look) {
  if (look.has_sword()) {
    return ForgeSword(look.sword());
  }
  if (look.has_polearm()) {
    return ForgePolearm(look.polearm(), look.length());
  }
  if (look.has_axe()) {
    return ForgeAxe(look.axe(), look.length());
  }
  if (look.has_mace()) {
    return ForgeMace(look.mace(), look.length());
  }
  if (look.has_staff()) {
    return ForgeStaff(look.staff(), look.length());
  }
  if (look.has_flask()) {
    return ForgeFlask(look.flask());
  }
  if (look.has_bone()) {
    return ForgeBone(look.bone());
  }
  if (look.has_pole()) {
    return ForgePole(look.pole());
  }
  return {};
}

// How brightly a sword's, a polearm's, an axe's or a mace's edge glows, and
// the edge's colour, whose faces glow.
std::pair<float, Color> EdgeGlowOf(const items::Look& look) {
  if (look.has_sword()) {
    return {look.sword().glow(),
            GetColor(look.sword().has_edge() ? look.sword().edge() : kEdge)};
  }
  if (look.has_polearm()) {
    const items::Polearm polearm = Filled(look.polearm());
    return {polearm.glow(), GetColor(polearm.edge())};
  }
  if (look.has_axe()) {
    const items::Axe axe = Filled(look.axe());
    return {axe.glow(), GetColor(axe.edge())};
  }
  if (look.has_mace()) {
    const items::Mace mace = Filled(look.mace());
    return {mace.glow(), GetColor(mace.edge())};
  }
  return {0.0f, BLANK};
}

bool Same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// The faces of a look in its glowing edge's colour, or the rest of them.
std::vector<Face> EdgeFaces(const items::Look& look, bool glowing) {
  std::vector<Face> faces = ForgeWhole(look);
  const auto [glow, edge] = EdgeGlowOf(look);
  if (glow <= 0.0f) {
    return glowing ? std::vector<Face>{} : faces;
  }
  std::erase_if(faces, [&](const Face& face) {
    return Same(face.color, edge) != glowing;
  });
  return faces;
}

}  // namespace

std::vector<Face> ForgeItem(const items::Look& look) {
  return EdgeFaces(look, false);
}

bool Forged(const items::Look& look) {
  return look.has_sword() || look.has_polearm() || look.has_axe() ||
         look.has_mace() || look.has_staff() || look.has_flask() ||
         look.has_bone() || look.has_pole();
}

float RaiseOf(const items::Look& look) {
  if (look.has_raise()) {
    return look.raise();
  }
  constexpr float kLeaning = -20.0f;
  constexpr float kPolearm = 25.0f;
  constexpr float kUpright = 70.0f;
  if (HeldStaff(look)) {
    return kUpright;
  }
  return look.has_polearm() && !look.has_sword() ? kPolearm : kLeaning;
}

std::vector<Face> ForgeGlow(const items::Look& look) {
  return HeldStaff(look) ? ForgeGem(look.staff(), look.length())
                         : EdgeFaces(look, true);
}

float GlowOf(const items::Look& look) {
  return HeldStaff(look) ? Filled(look.staff()).glow() : EdgeGlowOf(look).first;
}

}  // namespace nanommo
