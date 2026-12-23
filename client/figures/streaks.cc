#include "client/figures/streaks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/arts.h"
#include "client/figures/strokes.h"
#include "client/render/scene.h"
#include "client/scenery/ground.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

// Seconds that the path follows the figure, and the start and the length of the
// fade.
constexpr float kFollows = 0.24f;
constexpr float kDries = 0.12f;
constexpr float kGoes = 0.26f;

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};

struct Line {
  // Meters above the soles, to the right of the path, and across.
  float up;
  float aside;
  float wide;
  // Where it starts, as a share of the path.
  float from;
};

constexpr std::array<Line, 4> kLines = {{
    {.up = 1.12f, .aside = 0.0f, .wide = 0.3f, .from = 0.0f},
    {.up = 1.34f, .aside = 0.26f, .wide = 0.07f, .from = 0.3f},
    {.up = 0.78f, .aside = -0.26f, .wide = 0.12f, .from = 0.14f},
    {.up = 0.34f, .aside = 0.12f, .wide = 0.08f, .from = 0.34f},
}};

struct Puff {
  // Meters behind the start and to its right, and half the width.
  float behind;
  float aside;
  float size;
};

// Overlap, which makes one outline of them.
constexpr std::array<Puff, 7> kPuffs = {{
    {.behind = 1.4f, .aside = 0.1f, .size = 0.13f},
    {.behind = 1.12f, .aside = -0.14f, .size = 0.2f},
    {.behind = 0.8f, .aside = 0.17f, .size = 0.27f},
    {.behind = 0.5f, .aside = -0.2f, .size = 0.33f},
    {.behind = 0.3f, .aside = 0.25f, .size = 0.32f},
    {.behind = 0.08f, .aside = -0.02f, .size = 0.38f},
    {.behind = -0.25f, .aside = 0.07f, .size = 0.23f},
}};
// Seconds.
constexpr float kSpreads = 0.16f;
constexpr float kSettles = 0.42f;

Color DustOn(const Terrain& terrain, const Look& look, Vector3 at) {
  constexpr float kLevel = 1.0f;
  const float height = BeltHeight(terrain, at.y);
  const Color ground = SurfaceAt(height, kLevel, look.belts) == Surface::kGrass
                           ? EarthOf(look)
                           : GroundColor(look, height, kLevel);
  return ColorLerp(ground, Color{255, 243, 220, 255}, 0.42f);
}

void DrawDust(Canvas& canvas, Vector3 start, Vector3 way, Vector3 right,
              float age, uint32_t seed) {
  if (!canvas.look || age >= kSettles) {
    return;
  }
  const float spread = EaseOut(std::min(age / kSpreads, 1.0f));
  const float gone = std::clamp(
      (age - 0.5f * kSpreads) / (kSettles - 0.5f * kSpreads), 0.0f, 1.0f);
  const Color color =
      Fade(DustOn(canvas.terrain, *canvas.look, start), 1.0f - gone * gone);
  uint32_t index = 0;
  for (const Puff& puff : kPuffs) {
    const float size = puff.size * (0.45f + 0.55f * spread) *
                       (0.85f + 0.3f * Random(seed, 1, index, 0));
    const Vector3 off = way * (-puff.behind * (0.3f + 0.7f * spread)) +
                        right * (puff.aside * (0.6f + 0.4f * spread));
    canvas.strokes.Use({.style = Strokes::Style::kDust,
                        .bright = 1.0f,
                        .seed = Random(seed, 1, index, 1),
                        .hides = true});
    canvas.strokes.Sheet(OnGround(canvas.terrain, start, {off.x, off.z},
                                  (0.5f + 0.35f * gone) * size),
                         canvas.right * (1.5f * size), canvas.up * size, color);
    ++index;
  }
}

}  // namespace

Streaks::Streaks(const ItemTable& items) {
  for (const auto& [id, item] : items.by_id) {
    if (item.look().has_cloak()) {
      cloaks_[id] = item.look().dyed() ? BLANK : GetColor(item.look().tint());
    }
  }
}

Color Streaks::ColorOf(const Figure& figure) const {
  for (const uint32_t item : figure.wearing) {
    const auto cloak = cloaks_.find(item);
    if (cloak != cloaks_.end() && cloak->second.a > 0) {
      return cloak->second;
    }
  }
  return nanommo::ColorOf(figure);
}

void Streaks::Update(const std::vector<Figure>& figures, float seconds) {
  std::map<uint32_t, Path> paths;
  for (const Figure& figure : figures) {
    if (figure.monster || figure.npc) {
      continue;
    }
    const auto found = paths_.find(figure.id);
    Path path = found != paths_.end() ? std::move(found->second)
                                      : Path{.count = figure.rush.count,
                                             .points = {figure.position}};
    path.age += seconds;
    if (std::exchange(path.count, figure.rush.count) != figure.rush.count) {
      path = {.count = path.count,
              .points = {path.points.back()},
              .color = ColorOf(figure),
              .seed = ++seeds_,
              .dusty = figure.elevation <= 0.0f && figure.depth <= 0.0f,
              .age = 0.0f};
    }
    if (path.age < kFollows) {
      path.points.push_back(figure.position);
    } else if (path.age > std::max(kDries + kGoes, kSettles)) {
      path.points = {figure.position};
    }
    paths.emplace(figure.id, std::move(path));
  }
  paths_ = std::move(paths);
}

void Streaks::Draw(Canvas& canvas) const {
  for (const auto& [id, path] : paths_) {
    const Vector3 way = path.points.back() - path.points.front();
    if (path.points.size() < 2 || Vector3Length(way) < 0.1f) {
      continue;
    }
    const float gone = std::clamp((path.age - kDries) / kGoes, 0.0f, 1.0f);
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(way, kUp));
    if (path.dusty) {
      DrawDust(canvas, path.points.front(), Vector3CrossProduct(kUp, right),
               right, path.age, path.seed);
    }
    uint32_t index = 0;
    for (const Line& line : kLines) {
      std::vector<Vector3> points;
      std::ranges::transform(
          path.points, std::back_inserter(points),
          [&](Vector3 at) { return at + right * line.aside + kUp * line.up; });
      PaintLine(canvas, points,
                {.style = Strokes::Style::kInk,
                 .wide = line.wide,
                 .color = path.color,
                 .bright = 1.0f,
                 .seed = Random(path.seed, 0, index, 0),
                 .swell = 0.82f,
                 .full = 0.8f,
                 .from = std::lerp(line.from, 1.0f, gone * gone),
                 .left = 1.0f - gone,
                 .ahead = 0.4f});
      ++index;
    }
  }
}

}  // namespace nanommo
