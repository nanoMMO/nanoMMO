#include "client/ui/looks/headpiece.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <imgui.h>

#include "client/render/steps.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/icons.h"
#include "client/ui/looks/parts.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

constexpr uint32_t kMostQuarry = 6;

class Lot {
 public:
  explicit Lot(uint32_t seed) : seed_(seed * 977u + 13u) {}
  float operator()(float from, float to) {
    return from + (to - from) * Chance(seed_ += 31u);
  }
  uint32_t seed() { return seed_ += 31u; }

 private:
  uint32_t seed_;
};

struct Frame {
  ImVec2 min;
  ImVec2 size;

  ImVec2 operator()(float x, float y) const {
    return {min.x + x * size.x, min.y + y * size.y};
  }
  float tall(float share) const { return share * size.y; }
};

void CutRays(ImDrawList* draw, const Frame& in, ImVec2 sun, float from,
             int rays, Lot& lot) {
  for (int i = 0; i < rays; ++i) {
    const float turn = -std::numbers::pi_v<float> *
                       (static_cast<float>(i) + lot(0.1f, 0.6f)) /
                       static_cast<float>(rays);
    const ImVec2 way{std::cos(turn), std::sin(turn)};
    const float start = in.tall(from * lot(1.0f, 1.3f));
    const float reach = start + in.tall(lot(0.7f, 3.6f));
    Stroke(draw,
           Between({sun.x + way.x * start, sun.y + way.y * start},
                   {sun.x + way.x * reach, sun.y + way.y * reach}),
           Swelling(Ui(lot(2.6f, 4.4f))), i % 6 == 2 ? kOchre : kBone);
  }
}

void CutGround(ImDrawList* draw, const Frame& in, float left, float right,
               float rough, float gap, Lot& lot) {
  constexpr int kPoints = 9;
  Path top;
  const uint32_t seed = lot.seed();
  for (int i = 0; i <= kPoints; ++i) {
    const float x = static_cast<float>(i) / kPoints;
    top.push_back(
        in(x, left + (right - left) * x + rough * Drift(x * 3.2f, seed)));
  }
  Path all = top;
  all.push_back(in(1.0f, 1.05f));
  all.push_back(in(0.0f, 1.05f));
  Fill(draw, all, kInk);
  Hatch(draw, all, 1.32f, Ui(gap), in.tall(0.12f), Ui(gap * 0.36f), seed,
        kBone);
  Stroke(draw, top, Even(Ui(2.0f)), kBone);
}

void CutTree(ImDrawList* draw, ImVec2 foot, float tall, Lot& lot) {
  const float wide = tall * 0.24f;
  const float lean = lot(-0.05f, 0.05f) * tall;
  const Path crown = Clockwise({{foot.x + lean, foot.y - tall},
                                {foot.x + wide, foot.y - tall * 0.16f},
                                {foot.x + wide * 0.2f, foot.y - tall * 0.2f},
                                {foot.x - wide, foot.y - tall * 0.12f}});
  Stroke(draw, crown, Even(Ui(5.0f)), kInk, true);
  Fill(draw, crown, kBone);
  Hatch(draw, crown, 0.5f, Ui(5.5f), wide * 1.3f, Ui(2.4f), lot.seed(), kInk);
  Stroke(draw, Between(foot, {foot.x, foot.y - tall * 0.18f}, 2),
         Even(Ui(3.0f)), kBone);
}

void CutPalisade(ImDrawList* draw, const Frame& in, float from, float to,
                 float y, Lot& lot) {
  const float step = 0.0145f;
  const float middle = (from + to) / 2.0f;
  const float tall = in.tall(0.2f);
  for (const float x : Steps(from, to, step)) {
    if (std::abs(x - middle) < 0.042f) {
      continue;
    }
    const ImVec2 foot = in(x, y + 0.012f * Drift(x * 9.0f, 5));
    const float high = tall * lot(0.86f, 1.1f);
    const float half = in.size.x * step * 0.36f;
    Fill(draw,
         {{foot.x - half, foot.y - high * 0.84f},
          {foot.x + lot(-0.3f, 0.3f) * half, foot.y - high},
          {foot.x + half, foot.y - high * 0.84f},
          {foot.x + half, foot.y},
          {foot.x - half, foot.y}},
         kBone);
  }
  const ImVec2 gate = in(middle, y);
  const float side = in.tall(0.36f);
  DrawSilhouette(draw, IconNamed("gate"), {gate.x, gate.y - side * 0.44f}, side,
                 kInk, Ui(3.0f));
  DrawIcon(draw, IconNamed("gate"), {gate.x, gate.y - side * 0.44f}, side,
           {.body = kBone, .other = kBone, .cut = kInk, .hatched = 12.0f});
}

void CutHills(ImDrawList* draw, const Frame& in, bool left, Lot& lot) {
  const auto across = [left](float x) { return left ? x : 1.0f - x; };
  const float sun = across(lot(0.6f, 0.68f));
  CutRays(draw, in, in(sun, 0.6f), 0.3f, 40, lot);
  const float disc = in.tall(0.24f);
  Fill(draw, Knifed(Round(in(sun, 0.6f), disc, 26), lot.seed(), Ui(9.0f), 1.0f),
       kBone);
  CutGround(draw, in, 0.62f, 0.6f, 0.05f, 9.0f, lot);
  const float wall = across(0.27f);
  CutPalisade(draw, in, wall - 0.13f, wall + 0.13f, 0.66f, lot);
  for (int i = 0; i < 7; ++i) {
    const float x =
        i < 3 ? across(lot(0.02f, 0.12f)) : across(lot(0.42f, 1.0f));
    CutTree(draw, in(x, lot(0.66f, 0.72f)), in.tall(lot(0.16f, 0.28f)), lot);
  }
}

void CutVolcano(ImDrawList* draw, const Frame& in, bool left, Lot& lot) {
  const auto across = [left](float x) { return left ? x : 1.0f - x; };
  const float peak = across(lot(0.3f, 0.38f));
  for (int i = 0; i < 16; ++i) {
    const float turn = lot(-0.6f, 0.6f);
    const float far = lot(0.12f, 0.42f);
    Path plume;
    for (int k = 0; k <= 6; ++k) {
      const float s = static_cast<float>(k) / 6.0f;
      plume.push_back(in(peak + turn * 0.05f + turn * far * s * 1.1f +
                             (left ? 0.16f : -0.16f) * s * s,
                         0.2f - far * 1.4f * s));
    }
    Stroke(draw, plume, Swelling(Ui(lot(2.6f, 5.0f))),
           i % 4 == 1 ? kRed : kBone);
  }
  const Path cone = Knifed(
      {in(peak - 0.045f, 0.2f), in(peak - 0.01f, 0.23f),
       in(peak + 0.04f, 0.18f), in(peak + 0.13f, 0.5f), in(peak + 0.27f, 0.86f),
       in(peak - 0.27f, 0.86f), in(peak - 0.14f, 0.52f)},
      lot.seed(), Ui(16.0f), Ui(2.4f));
  Stroke(draw, cone, Even(Ui(6.0f)), kInk, true);
  Fill(draw, cone, kBone);
  Hatch(draw, cone, 1.1f, Ui(7.5f), in.tall(0.42f), Ui(3.8f), lot.seed(), kInk);
  for (const float lean : {-0.5f, 0.1f, 0.75f}) {
    Path crack;
    for (int k = 0; k <= 7; ++k) {
      const float s = static_cast<float>(k) / 7.0f;
      crack.push_back(
          in(peak + lean * 0.05f + lean * 0.14f * s + lot(-0.008f, 0.008f),
             0.21f + 0.6f * s * (lean == 0.1f ? 1.0f : 0.7f)));
    }
    Stroke(draw, crack, Tapering(Ui(8.0f)), kInk);
    Stroke(draw, crack, Tapering(Ui(5.4f)), kRed);
  }
  for (int i = 0; i < 26; ++i) {
    const ImVec2 at =
        in(peak + lot(-0.24f, 0.5f) * (left ? 1.0f : -1.0f), lot(0.04f, 0.6f));
    const float r = Ui(lot(1.2f, 2.8f));
    Fill(draw,
         {{at.x, at.y - r * 1.5f},
          {at.x + r, at.y},
          {at.x, at.y + r},
          {at.x - r, at.y}},
         i % 3 == 0 ? kRed : kOchre);
  }
  CutGround(draw, in, 0.74f, 0.72f, 0.045f, 8.0f, lot);
}

void CutVault(ImDrawList* draw, const Frame& in, bool left, Lot& lot) {
  constexpr int kArches = 5;
  const float shift = lot(-0.03f, 0.03f);
  for (int i = 0; i < kArches; ++i) {
    const float middle = shift + (static_cast<float>(i) + 0.5f) / kArches;
    const float half = 0.074f;
    const auto arch = [&](float grown) {
      Path path = {in(middle - half - grown, 0.8f)};
      constexpr int kBend = 8;
      for (int k = 0; k <= kBend; ++k) {
        const float a = static_cast<float>(k) / kBend;
        path.push_back(
            in(middle - (half + grown) * std::cos(a * 1.4708f),
               0.42f - (0.3f + grown * 2.6f) * std::sin(a * 1.4708f)));
      }
      for (int k = kBend; k >= 0; --k) {
        const float a = static_cast<float>(k) / kBend;
        path.push_back(
            in(middle + (half + grown) * std::cos(a * 1.4708f),
               0.42f - (0.3f + grown * 2.6f) * std::sin(a * 1.4708f)));
      }
      path.push_back(in(middle + half + grown, 0.8f));
      return path;
    };
    const Path out = arch(0.017f);
    Stroke(draw, out, Even(Ui(9.0f)), kBone);
    for (std::size_t k = 1; k + 1 < out.size(); k += 2) {
      const ImVec2 to = in(middle, 0.46f);
      const float far = std::hypot(to.x - out[k].x, to.y - out[k].y);
      const ImVec2 way{(to.x - out[k].x) / far, (to.y - out[k].y) / far};
      Stroke(draw,
             Between({out[k].x - way.x * Ui(6.0f), out[k].y - way.y * Ui(6.0f)},
                     {out[k].x + way.x * Ui(6.0f), out[k].y + way.y * Ui(6.0f)},
                     2),
             Even(Ui(2.0f)), kInk);
    }
    const float light = in.tall(0.13f);
    const bool lit = i % 2 == (left ? 0 : 1);
    if (lit) {
      const ImVec2 foot = in(middle, 0.72f);
      for (int ray = 0; ray < 11; ++ray) {
        const float a = -3.35f + 3.56f * static_cast<float>(ray) / 10.0f;
        const float from = light * lot(0.8f, 1.0f);
        const float to = light * lot(1.6f, 2.5f);
        const float y = foot.y - light * 1.6f;
        Stroke(
            draw,
            Between({foot.x + std::cos(a) * from, y + std::sin(a) * from},
                    {foot.x + std::cos(a) * to * 0.8f, y + std::sin(a) * to}),
            Swelling(Ui(2.8f)), kOchre);
      }
      const float wick = light * 0.24f;
      Fill(draw, Rect({foot.x - wick, foot.y - light}, {foot.x + wick, foot.y}),
           kBone);
      Fill(draw,
           Clockwise({{foot.x, foot.y - light * 2.1f},
                      {foot.x + wick * 1.3f, foot.y - light * 1.4f},
                      {foot.x, foot.y - light * 1.08f},
                      {foot.x - wick * 1.3f, foot.y - light * 1.4f}}),
           kOchre);
    } else {
      Hatch(draw, arch(-0.004f), 1.57f, Ui(7.0f), in.tall(0.24f), Ui(2.4f),
            lot.seed(), kBone);
    }
  }
  CutGround(draw, in, 0.78f, 0.78f, 0.008f, 11.0f, lot);
}

void CutColonnade(ImDrawList* draw, const Frame& in, bool left, Lot& lot) {
  CutRays(draw, in, in(left ? 0.3f : 0.7f, 0.7f), 0.2f, 34, lot);
  CutGround(draw, in, 0.74f, 0.74f, 0.012f, 9.0f, lot);
  for (int i = 0; i < 6; ++i) {
    const float x = (static_cast<float>(i) + 0.5f) / 6.0f + lot(-0.02f, 0.02f);
    const float high = i % 3 == 1 ? lot(0.4f, 0.55f) : 0.16f;
    const Path shaft = Knifed(Rect(in(x - 0.018f, high), in(x + 0.018f, 0.8f)),
                              lot.seed(), Ui(12.0f), Ui(1.6f));
    Stroke(draw, shaft, Even(Ui(5.0f)), kInk, true);
    Fill(draw, shaft, kBone);
    Hatch(draw, shaft, 1.5f, Ui(5.0f), in.tall(0.6f), Ui(1.8f), lot.seed(),
          kInk);
    if (high < 0.2f) {
      Fill(draw, Rect(in(x - 0.027f, high - 0.05f), in(x + 0.027f, high)),
           kBone);
    }
  }
}

void CutQuarry(ImDrawList* draw, const Frame& in, const Scene& scene, bool left,
               Lot& lot) {
  const Icon& icon = IconNamed(scene.quarry);
  const uint32_t count = std::clamp(scene.count, 1u, kMostQuarry);
  for (uint32_t i = count; i-- > 0;) {
    const float x = i == 0 ? lot(0.76f, 0.82f)
                           : 0.68f -
                                 0.6f * (static_cast<float>(i) - 0.5f) /
                                     static_cast<float>(count - 1) +
                                 lot(-0.03f, 0.03f);
    const float side = in.tall(i == 0 ? 0.74f : lot(0.26f, 0.38f));
    const float y = i == 0 ? 0.57f : lot(0.68f, 0.76f);
    const ImVec2 at = in(left ? x : 1.0f - x, y);
    const float lean = lot(-0.22f, 0.22f);
    DrawSilhouette(draw, icon, at, side, kInk, Ui(i == 0 ? 6.0f : 4.0f), lean);
    if (scene.land == Scene::Land::kVolcano) {
      for (int k = 0; k < 7; ++k) {
        const float a = -2.7f + 2.26f * static_cast<float>(k) / 6.0f;
        const float reach = side * lot(0.62f, 0.86f);
        const ImVec2 from{at.x + std::cos(a) * side * 0.4f,
                          at.y + std::sin(a) * side * 0.42f};
        Stroke(draw,
               Between(from, {from.x + std::cos(a) * reach * 0.34f,
                              at.y + std::sin(a) * reach}),
               Tapering(side * 0.13f), k % 3 == 1 ? kOchre : kRed);
      }
    }
    DrawIcon(draw, icon, at, side, OnInk(i == 0 ? 7.0f : 11.0f), lean);
  }
}

ImVec2 CutHouse(ImDrawList* draw, const Frame& in, float middle, Lot& lot) {
  const float half = lot(0.05f, 0.062f);
  const float eaves = lot(0.56f, 0.64f);
  const float ridge = eaves - lot(0.18f, 0.26f);
  const Path wall = Rect(in(middle - half, eaves), in(middle + half, 0.9f));
  Stroke(draw, wall, Even(Ui(5.0f)), kInk, true);
  Fill(draw, wall, kBone);
  const float beam = Ui(3.0f);
  const float floor = eaves + 0.13f;
  Stroke(draw, Between(in(middle - half, floor), in(middle + half, floor), 2),
         Even(beam), kInk);
  for (const float side : {-1.0f, 1.0f}) {
    const float post = middle + side * half * 0.42f;
    Stroke(draw, Between(in(post, eaves), in(post, floor), 2), Even(beam),
           kInk);
    Stroke(draw, Between(in(post, floor), in(middle + side * half, eaves), 2),
           Even(beam), kInk);
  }
  Fill(draw,
       Rect(in(middle - half * 0.3f, eaves + 0.025f),
            in(middle + half * 0.3f, floor - 0.025f)),
       kInk);
  Fill(draw,
       Rect(in(middle - half * 0.2f, eaves + 0.04f),
            in(middle + half * 0.2f, floor - 0.04f)),
       kOchre);
  const float door = middle + half * lot(-0.5f, 0.5f);
  Fill(
      draw,
      Rect(in(door - half * 0.2f, floor + 0.05f), in(door + half * 0.2f, 0.9f)),
      kInk);
  const Path roof =
      Knifed({in(middle - half - 0.014f, eaves + 0.02f), in(middle, ridge),
              in(middle + half + 0.014f, eaves + 0.02f)},
             lot.seed(), Ui(14.0f), Ui(1.6f));
  Stroke(draw, roof, Even(Ui(8.0f)), kInk, true);
  Fill(draw, roof, kInk);
  Hatch(draw, roof, 1.2f, Ui(7.0f), in.tall(0.16f), Ui(3.4f), lot.seed(),
        kBone);
  Stroke(draw, roof, Even(Ui(2.6f)), kBone, true);
  return in(middle, ridge);
}

void CutClockTower(ImDrawList* draw, const Frame& in, float middle, Lot& lot) {
  const float half = 0.032f;
  const Path wall =
      Knifed(Rect(in(middle - half, 0.34f), in(middle + half, 0.9f)),
             lot.seed(), Ui(16.0f), Ui(1.4f));
  Stroke(draw, wall, Even(Ui(6.0f)), kInk, true);
  Fill(draw, wall, kBone);
  Hatch(draw, wall, 0.0f, Ui(8.0f), in.tall(0.1f), Ui(2.6f), lot.seed(), kInk);
  const Path roof =
      Clockwise({in(middle - half - 0.012f, 0.35f), in(middle, 0.07f),
                 in(middle + half + 0.012f, 0.35f)});
  Stroke(draw, roof, Even(Ui(7.0f)), kInk, true);
  Fill(draw, roof, kRed);
  const ImVec2 dial = in(middle, 0.46f);
  const float round = in.size.x * half * 0.72f;
  Fill(draw, Round(dial, round + Ui(3.0f), 22), kInk);
  Fill(draw, Round(dial, round, 22), kOchre);
  Stroke(draw, Between(dial, {dial.x, dial.y - round * 0.8f}, 2),
         Even(Ui(2.6f)), kInk);
  Stroke(draw,
         Between(dial, {dial.x + round * 0.55f, dial.y + round * 0.2f}, 2),
         Even(Ui(2.6f)), kInk);
}

void CutTown(ImDrawList* draw, const Frame& in, const Scene& scene, bool left,
             Lot& lot) {
  constexpr uint32_t kHouses = 6;
  CutRays(draw, in, in(0.5f, 0.75f), 0.3f, 44, lot);
  std::array<ImVec2, kHouses> ridges;
  for (uint32_t i = 0; i < kHouses; ++i) {
    // Leaves a gap for the tower in the middle.
    const float x = (static_cast<float>(i) + (i < kHouses / 2 ? 0.5f : 1.5f)) /
                    (kHouses + 1);
    ridges[i] = CutHouse(draw, in, x + lot(-0.008f, 0.008f), lot);
  }
  CutClockTower(draw, in, left ? 0.494f : 0.506f, lot);
  const uint32_t count = std::clamp(scene.count, 1u, kHouses);
  for (uint32_t i = 0; i < count; ++i) {
    const ImVec2 ridge = ridges[(i * kHouses + kHouses / 2) / count];
    const float side = in.tall(lot(0.24f, 0.3f));
    const ImVec2 at{ridge.x + side * 0.2f, ridge.y - side * 0.62f};
    const float lean = lot(-0.1f, 0.1f);
    const Icon& icon = IconNamed(scene.quarry);
    DrawSilhouette(draw, icon, at, side, kInk, Ui(4.0f), lean);
    DrawIcon(draw, icon, at, side, OnInk(11.0f), lean);
  }
}

void CutScene(ImDrawList* draw, const Frame& in, const Scene& scene) {
  Lot lot(scene.seed);
  const bool left = Chance(scene.seed * 7u + 3u) < 0.5f;
  switch (scene.land) {
    case Scene::Land::kVolcano:
      CutVolcano(draw, in, left, lot);
      break;
    case Scene::Land::kVault:
      CutVault(draw, in, left, lot);
      break;
    case Scene::Land::kColonnade:
      CutColonnade(draw, in, left, lot);
      break;
    case Scene::Land::kTown:
      CutTown(draw, in, scene, left, lot);
      break;
    default:
      CutHills(draw, in, left, lot);
  }
  if (scene.land != Scene::Land::kTown) {
    CutQuarry(draw, in, scene, left, lot);
  }
  CutGround(draw, in, 0.84f, 0.85f, 0.04f, 7.0f, lot);
}

}  // namespace

void DrawScene(ImDrawList* draw, ImVec2 min, ImVec2 max, const Scene& scene) {
  const OnSheet sheet(draw);
  const ImVec2 size{max.x - min.x, max.y - min.y};
  const float out = Ui(9.0f);
  Paper(draw, {min.x - out, min.y - out}, {max.x + out, max.y + out},
        600u + scene.seed);
  Block(draw, min, max, 620u + scene.seed);
  const float edge = Ui(4.0f);
  draw->PushClipRect({min.x + edge, min.y + edge}, {max.x - edge, max.y - edge},
                     true);
  Stamped(draw, min,
          StampKey(scene.quarry, scene.seed, static_cast<ImU32>(scene.land),
                   size.x, size.y, static_cast<float>(scene.count)),
          [&](ImVec2 at) { CutScene(draw, {.min = at, .size = size}, scene); });
  draw->PopClipRect();
}

}  // namespace nanommo::looks
