#include "client/scenery/fireworks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/arts.h"
#include "client/render/targets.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGoldenAngle = 2.39996f;
// 1/s. Exponential decay of a star's speed in the air.
constexpr float kDrag = 2.6f;
// Seconds that the sparkles outlast their stars.
constexpr float kSparkles = 1.3f;
// Seconds.
constexpr float kFlash = 0.16f;

float Ramp(float from, float to, float x) {
  const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Color Mixed(Color a, Color b, float share) {
  return ColorLerp(a, b, std::clamp(share, 0.0f, 1.0f));
}

/// Evenly spaced points along the lines.
std::vector<Vector3> Along(const fireworks::Layer& layer) {
  struct Side {
    Vector2 from;
    Vector2 to;
    float start;
    float length;
  };
  std::vector<Side> sides;
  float whole = 0.0f;
  for (const fireworks::Line& line : layer.lines()) {
    const int points = line.points_size();
    for (int i = 0; i + (line.closed() ? 0 : 1) < points; ++i) {
      const fireworks::Point& a = line.points(i);
      const fireworks::Point& b = line.points((i + 1) % points);
      const Side side{.from = {a.x(), a.y()},
                      .to = {b.x(), b.y()},
                      .start = whole,
                      .length = std::hypot(b.x() - a.x(), b.y() - a.y())};
      whole += side.length;
      sides.push_back(side);
    }
  }
  std::vector<Vector3> ways;
  std::size_t at = 0;
  for (uint32_t i = 0; i < layer.stars(); ++i) {
    const float along = whole * (static_cast<float>(i) + 0.5f) /
                        static_cast<float>(layer.stars());
    while (at + 1 < sides.size() &&
           along > sides[at].start + sides[at].length) {
      ++at;
    }
    const Side& side = sides[at];
    const Vector2 point =
        Vector2Lerp(side.from, side.to, (along - side.start) / side.length);
    ways.push_back({point.x, point.y, 0.0f});
  }
  return ways;
}

}  // namespace

float Spread(float age) {
  return 1.0f - std::exp(-kDrag * std::max(age, 0.0f));
}

Vector3 StarAt(Vector3 way, float sinks, float age) {
  const float gone = Spread(age);
  Vector3 at = Vector3Scale(way, gone);
  at.y -= sinks * (std::max(age, 0.0f) - gone / kDrag);
  return at;
}

float Climbed(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left;
}

float Afterglow(float age, float lasts) {
  if (age < 0.0f || age >= lasts) {
    return 0.0f;
  }
  const float flash = std::exp(-9.0f * age);
  const float stars = 0.55f * (1.0f - Ramp(0.35f * lasts, lasts, age));
  return std::min(age / 0.03f, 1.0f) * std::max(flash, stars);
}

std::vector<Vector3> WaysOf(const fireworks::Layer& layer, uint32_t seed) {
  const auto dice = [seed](uint32_t i, uint32_t what) {
    return Random(seed, 0, i, what);
  };
  const uint32_t count = layer.stars();
  std::vector<Vector3> ways;
  switch (layer.shape()) {
    case fireworks::Layer::DRAWING:
      ways = Along(layer);
      break;
    case fireworks::Layer::RING: {
      const Vector3 axis = Vector3Normalize(
          {1.2f * (dice(0, 1) - 0.5f), -0.5f, 0.6f + 0.4f * dice(0, 2)});
      const Vector3 across = Vector3Normalize(Vector3CrossProduct(axis, kUp));
      const Vector3 other = Vector3CrossProduct(axis, across);
      for (uint32_t i = 0; i < count; ++i) {
        const float turn =
            2.0f * PI * static_cast<float>(i) / static_cast<float>(count);
        ways.push_back(Vector3Add(Vector3Scale(across, std::cos(turn)),
                                  Vector3Scale(other, std::sin(turn))));
      }
      break;
    }
    default: {
      // A spiral over the ball, or over the upper part.
      const float lowest =
          layer.shape() == fireworks::Layer::PALM ? -0.1f : -1.0f;
      const float turned = 2.0f * PI * dice(0, 3);
      for (uint32_t i = 0; i < count; ++i) {
        const float share =
            (static_cast<float>(i) + 0.5f) / static_cast<float>(count);
        const float y = std::lerp(1.0f, lowest, share);
        const float flat = std::sqrt(std::max(1.0f - y * y, 0.0f));
        const float turn = turned + kGoldenAngle * static_cast<float>(i) +
                           0.3f * (dice(i, 4) - 0.5f);
        const float reach = 0.9f + 0.14f * dice(i, 5);
        ways.push_back(Vector3Scale(
            {flat * std::sin(turn), y, flat * std::cos(turn)}, reach));
      }
      break;
    }
  }
  return ways;
}

/// Draws shells onto strokes that face the camera.
class Fireworks::Brush {
 public:
  Brush(const Camera3D& camera, Strokes& strokes)
      : strokes_(strokes), eye_(camera.position) {
    const Vector3 ahead =
        Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    right_ = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
    up_ = Vector3CrossProduct(right_, ahead);
  }

  void Add(const Shell& shell) {
    const Rocket& rocket = shell.rocket;
    const float climbs = shell.firework->climbs();
    const float age = rocket.age - climbs;
    if (rocket.age < climbs + 0.3f) {
      Climb(rocket, climbs);
    }
    if (age < 0.0f) {
      return;
    }
    for (int i = 0; i < shell.firework->layers_size(); ++i) {
      Layer(shell, i, age);
    }
    if (age < kFlash) {
      const float reach = 0.62f * shell.firework->radius() * rocket.size *
                          EaseOut(std::min(age / 0.09f, 1.0f));
      const float left = 1.0f - Ramp(0.6f * kFlash, kFlash, age);
      Star(rocket.burst, {.points = 11,
                          .reach = reach * (0.6f + 0.4f * left),
                          .valley = 0.34f,
                          .turn = 6.0f * Random(rocket.seed, 1, 0, 0),
                          .rough = 0.4f,
                          .seed = rocket.seed,
                          .rim = ColorOf(shell, 0),
                          .bright = 1.5f});
    }
  }

 private:
  struct Sparkle {
    int points = 4;
    float reach = 1.0f;
    /// Radius between the points, as a share of `reach`.
    float valley = 0.22f;
    float turn = 0.0f;
    float rough = 0.0f;
    uint32_t seed = 0;
    Color rim = WHITE;
    float bright = 2.0f;
  };

  /// In two flat tones.
  void Star(Vector3 at, const Sparkle& star) {
    const auto corner = [&](float turn, float far, Color color) {
      return Strokes::Corner{
          Vector3Add(at, Vector3Add(Vector3Scale(right_, far * std::cos(turn)),
                                    Vector3Scale(up_, far * std::sin(turn)))),
          0.0f, 0.0f, color};
    };
    const float step = 2.0f * PI / static_cast<float>(star.points);
    for (const auto& [share, color] :
         {std::pair{1.0f, star.rim},
          std::pair{0.62f, Mixed(star.rim, WHITE, 0.85f)}}) {
      strokes_.Use({.style = Strokes::Style::kGlow, .bright = star.bright});
      const auto middle = corner(0.0f, 0.0f, color);
      for (int i = 0; i < star.points; ++i) {
        const float turn = star.turn + step * static_cast<float>(i);
        const float far =
            share * star.reach *
            (1.0f -
             star.rough * Random(star.seed, 2, static_cast<uint32_t>(i), 0));
        const float low = share * star.reach * star.valley;
        const auto tip = corner(turn, far, color);
        strokes_.Add(middle, corner(turn - 0.5f * step, low, color), tip);
        strokes_.Add(middle, tip, corner(turn + 0.5f * step, low, color));
      }
    }
  }

  /// A stroke along `path`, from the thin end to the round one, with a
  /// lighter one within the front part.
  void Stroke(std::span<const Vector3> path, float wide, Color tail, Color head,
              float bright, float left) {
    // Radians. A pixel at 1080p is about 0.0008.
    constexpr float kThinnest = 0.0036f;
    const float whole =
        std::max(wide, kThinnest * Vector3Distance(path.back(), eye_));
    // A star that hardly moves is a drop.
    const Vector3 back = Vector3Subtract(path.front(), path.back());
    const float length = Vector3Length(back);
    std::array<Vector3, 6> drop;
    if (length < 1.5f * whole) {
      const Vector3 way =
          length > 1e-3f ? Vector3Scale(back, 1.0f / length) : kUp;
      for (std::size_t i = 0; i < drop.size(); ++i) {
        const float share =
            1.0f - static_cast<float>(i) / static_cast<float>(drop.size() - 1);
        drop[i] =
            Vector3Add(path.back(), Vector3Scale(way, 1.5f * whole * share));
      }
      path = drop;
    }
    Strip(path, whole, tail, head, bright, left);
    const std::size_t from = path.size() / 3;
    Strip(path.subspan(from), 0.5f * whole, Mixed(head, WHITE, 0.45f),
          Mixed(head, WHITE, 0.85f), 1.35f * bright, left);
  }

  void Strip(std::span<const Vector3> path, float wide, Color tail, Color head,
             float bright, float left) {
    ribs_.clear();
    for (std::size_t i = 0; i < path.size(); ++i) {
      const float u =
          static_cast<float>(i) / static_cast<float>(path.size() - 1);
      const Vector3 way = Vector3Subtract(
          path[std::min(i + 1, path.size() - 1)], path[i > 0 ? i - 1 : 0]);
      const float half = 0.5f * wide * (0.06f + 0.94f * u);
      ribs_.push_back(
          {.at = path[i],
           .side = Vector3Scale(Vector3Normalize(Vector3CrossProduct(
                                    way, Vector3Subtract(eye_, path[i]))),
                                half),
           .color = Fade(Mixed(tail, head, u), left)});
    }
    // The round end.
    const Strokes::Rib end = ribs_.back();
    const Vector3 ahead = Vector3Scale(
        Vector3Normalize(Vector3Subtract(path.back(), path[path.size() - 2])),
        0.5f * wide);
    for (const auto& [out, half] :
         {std::pair{0.55f, 0.84f}, std::pair{0.9f, 0.42f},
          std::pair{1.0f, 0.02f}}) {
      Strokes::Rib rib = end;
      rib.at = Vector3Add(end.at, Vector3Scale(ahead, out));
      rib.side = Vector3Scale(end.side, half);
      ribs_.push_back(rib);
    }
    strokes_.Use({.style = Strokes::Style::kGlow, .bright = bright});
    strokes_.Strip(ribs_);
  }

  void Climb(const Rocket& rocket, float climbs) {
    constexpr float kTail = 0.42f;
    const auto at = [&](float age) {
      const float share = std::clamp(age / climbs, 0.0f, 1.0f);
      const float swings = 0.5f * (1.0f - share) * std::sin(13.0f * share);
      Vector3 place = Vector3Lerp(rocket.from, rocket.burst, Climbed(share));
      place.x += swings;
      place.z += swings * std::cos(static_cast<float>(rocket.seed));
      return place;
    };
    const float head = std::min(rocket.age, climbs);
    const float tail = std::max(rocket.age - kTail, 0.0f);
    if (head - tail > 0.01f) {
      path_.clear();
      for (int i = 0; i < 9; ++i) {
        path_.push_back(
            at(std::lerp(tail, head, static_cast<float>(i) / 8.0f)));
      }
      Stroke(path_, 0.5f * std::sqrt(rocket.size), GetColor(0xFF7A3CFF),
             GetColor(0xFFE2A8FF), 1.7f, 1.0f);
    }
    // Sparks that the tail drops.
    constexpr int kSparks = 14;
    for (uint32_t i = 0; i < kSparks; ++i) {
      const float shed = climbs * (static_cast<float>(i) + 0.5f) / kSparks;
      const float age = rocket.age - shed;
      const float lasts = 0.35f + 0.4f * Random(rocket.seed, 4, i, 0);
      if (age < 0.0f || age > lasts) {
        continue;
      }
      Vector3 place = at(shed);
      place.x += 1.6f * age * (Random(rocket.seed, 4, i, 1) - 0.5f);
      place.y -= 3.0f * age * age + 0.8f * age;
      Star(place, {.reach = 0.34f * (1.0f - age / lasts),
                   .turn = PI * Random(rocket.seed, 4, i, 2),
                   .rim = GetColor(0xFFB45AFF)});
    }
  }

  void Layer(const Shell& shell, int index, float age) {
    const fireworks::Layer& layer = shell.firework->layers(index);
    const Rocket& rocket = shell.rocket;
    const float radius = shell.firework->radius() * rocket.size * layer.reach();
    const float grown = std::sqrt(rocket.size);
    const Color first = ColorOf(shell, index);
    const Color later = layer.turns() != 0 && rocket.colors.empty()
                            ? GetColor(layer.turns())
                            : first;
    const std::vector<Vector3>& ways = shell.ways[index];
    const float away = Vector3Distance(rocket.burst, eye_);
    const int ribs = away < 150.0f ? 9 : 6;
    for (uint32_t i = 0; i < ways.size(); ++i) {
      const auto dice = [&](uint32_t what) {
        return Random(rocket.seed, 8 + static_cast<uint32_t>(index), i, what);
      };
      const float lasts = layer.lasts() * (0.82f + 0.18f * dice(0));
      const Vector3 way = Vector3Scale(
          Vector3RotateByAxisAngle(ways[i], kUp, rocket.yaw), radius);
      const auto at = [&](float when) {
        return Vector3Add(rocket.burst, StarAt(way, layer.sinks(), when));
      };
      if (age < lasts) {
        const float share = age / lasts;
        const float left = 1.0f - Ramp(0.62f, 1.0f, share);
        // The tail catches up with the head as the star burns out.
        const float tail =
            std::max(age - layer.tail() * std::lerp(0.45f, 1.0f, left), 0.0f);
        if (age - tail > 0.004f) {
          path_.clear();
          for (int k = 0; k < ribs; ++k) {
            path_.push_back(at(std::lerp(
                tail, age,
                static_cast<float>(k) / static_cast<float>(ribs - 1))));
          }
          const Color main =
              Mixed(first, later, Ramp(0.4f, 0.52f, share + 0.08f * dice(1)));
          const Color hot = Mixed(main, WHITE, 0.8f * std::exp(-7.0f * age));
          Stroke(path_, layer.wide() * grown * std::lerp(0.35f, 1.0f, left),
                 Mixed(main, GetColor(0x7A2050FF), 0.35f), hot,
                 std::lerp(1.5f, 2.6f, std::exp(-1.6f * age)),
                 std::lerp(0.55f, 1.0f, left));
        }
      }
      for (uint32_t k = 0; k < layer.glints(); ++k) {
        const float when =
            lasts * (0.55f + 0.2f * dice(20 + k)) + kSparkles * dice(40 + k);
        const float lit = 0.16f + 0.16f * dice(60 + k);
        const float since = age - when;
        if (since < 0.0f || since > lit) {
          continue;
        }
        const Vector3 off = {dice(80 + k) - 0.5f, dice(100 + k) - 0.5f,
                             dice(120 + k) - 0.5f};
        const float reach = 1.25f * grown * std::sin(PI * since / lit) *
                            (0.6f + 0.7f * dice(140 + k));
        Star(Vector3Add(at(std::min(when, lasts)), Vector3Scale(off, 5.0f)),
             {.reach = reach,
              .turn = 0.5f * PI * dice(160 + k),
              .rim = k % 2 == 0 ? later : GetColor(0xFFF4D8FF),
              .bright = 2.4f});
      }
    }
  }

  Strokes& strokes_;
  Vector3 eye_;
  Vector3 right_{};
  Vector3 up_{};
  std::vector<Vector3> path_;
  std::vector<Strokes::Rib> ribs_;
};

Fireworks::Fireworks(const fireworks::Fireworks& content) {
  for (const fireworks::Firework& firework : content.fireworks()) {
    kinds_.emplace(firework.name(), firework);
  }
}

const fireworks::Firework* Fireworks::Find(const std::string& name) const {
  const auto found = kinds_.find(name);
  return found != kinds_.end() ? &found->second : nullptr;
}

bool Fireworks::Launch(const Rocket& rocket) {
  const fireworks::Firework* const kind = Find(rocket.kind);
  if (kind == nullptr) {
    return false;
  }
  Shell shell{.rocket = rocket, .firework = kind};
  uint32_t index = 0;
  for (const fireworks::Layer& layer : kind->layers()) {
    shell.ways.push_back(WaysOf(layer, rocket.seed + 101u * index++));
    shell.lasts = std::max(
        shell.lasts, layer.lasts() + (layer.glints() > 0 ? kSparkles : 0.0f));
  }
  shell.lasts = kind->climbs() + shell.lasts;
  if (rocket.age < 0.2f) {
    reports_.push_back({.at = rocket.from, .size = rocket.size});
  }
  shells_.push_back(std::move(shell));
  return true;
}

void Fireworks::Update(float seconds) {
  for (Shell& shell : shells_) {
    const float bursts = shell.firework->climbs();
    const float before = shell.rocket.age;
    shell.rocket.age += seconds;
    if (before < bursts && shell.rocket.age >= bursts) {
      const bool crackles = std::ranges::any_of(
          shell.firework->layers(),
          [](const auto& layer) { return layer.glints() > 2; });
      reports_.push_back(
          {.bursts = true,
           .crackles = crackles,
           .at = shell.rocket.burst,
           .size = shell.rocket.size * shell.firework->radius() / 22.0f});
    }
  }
  std::erase_if(shells_, [](const Shell& shell) {
    return shell.rocket.age > shell.lasts;
  });
}

Color Fireworks::ColorOf(const Shell& shell, int layer) {
  const std::vector<Color>& colors = shell.rocket.colors;
  return layer < static_cast<int>(colors.size())
             ? colors[layer]
             : GetColor(shell.firework->layers(layer).color());
}

std::array<float, 3> Fireworks::LightOf(const Shell& shell) {
  const fireworks::Firework& firework = *shell.firework;
  const float age = shell.rocket.age - firework.climbs();
  const float much = Afterglow(age, firework.layers(0).lasts()) *
                     std::min(shell.rocket.size, 2.0f);
  const Color color = Mixed(ColorOf(shell, 0), WHITE,
                            0.6f * std::exp(-9.0f * std::max(age, 0.0f)));
  return {much * static_cast<float>(color.r) / 255.0f,
          much * static_cast<float>(color.g) / 255.0f,
          much * static_cast<float>(color.b) / 255.0f};
}

void Fireworks::Gather(const Camera3D& camera) {
  if (shells_.empty()) {
    if (strokes_) {
      strokes_->Clear();
    }
    return;
  }
  if (!strokes_) {
    strokes_ = std::make_unique<Strokes>();
  }
  strokes_->Clear();
  Brush brush(camera, *strokes_);
  for (const Shell& shell : shells_) {
    brush.Add(shell);
  }
}

void Fireworks::Draw(const Atmosphere& atmosphere) {
  if (!strokes_ || shells_.empty()) {
    return;
  }
  // Bright enough to be seen further than the land.
  Atmosphere clear = atmosphere;
  clear.fog_near *= 3.0f;
  clear.fog_far *= 5.0f;
  strokes_->Draw(clear, static_cast<float>(TargetHeight()));
}

void Fireworks::Lights(const Grounds& grounds,
                       std::vector<PointLight>& lights) const {
  constexpr std::size_t kMost = 4;
  // Meters over the ground, which is also the height that the walls are lit to.
  constexpr float kOver = 6.0f;
  std::vector<std::pair<float, PointLight>> found;
  for (const Shell& shell : shells_) {
    const std::array<float, 3> light = LightOf(shell);
    const float most = std::ranges::max(light);
    if (most <= 0.02f) {
      continue;
    }
    const Vector3 at = shell.rocket.burst;
    const float ground = std::max(grounds.At(at.x, at.z)->Height(at.x, at.z),
                                  Terrain::kSeaLevel);
    found.emplace_back(
        most,
        PointLight{
            .at = {at.x, ground + kOver, at.z},
            .color = {0.9f * light[0], 0.9f * light[1], 0.9f * light[2]},
            .reach = at.y - ground +
                     1.4f * shell.firework->radius() * shell.rocket.size});
  }
  std::ranges::sort(found, std::ranges::greater{},
                    [](const auto& light) { return light.first; });
  for (std::size_t i = 0; i < std::min(found.size(), kMost); ++i) {
    lights.push_back(found[i].second);
  }
}

void Fireworks::Shine(Vector3 eye, Atmosphere& atmosphere) const {
  // Meters at which a burst counts for half.
  constexpr float kHalf = 90.0f;
  std::array<float, 3> sum = {};
  for (const Shell& shell : shells_) {
    const float away = Vector3Distance(eye, shell.rocket.burst) / kHalf;
    const std::array<float, 3> light = LightOf(shell);
    for (std::size_t c = 0; c < sum.size(); ++c) {
      sum[c] += light[c] / (1.0f + away * away);
    }
  }
  const float most = std::ranges::max(sum);
  if (most <= 0.0f) {
    return;
  }
  // Levels off, for a finale of a dozen.
  const float share = 1.0f / (1.0f + 0.7f * most);
  for (std::size_t c = 0; c < sum.size(); ++c) {
    const float light = share * sum[c];
    atmosphere.sunlight[c] += 0.65f * light;
    atmosphere.ambient[c] += 0.34f * light;
    atmosphere.sky[c] += 0.12f * light;
    atmosphere.zenith[c] += 0.09f * light;
    atmosphere.clouds[c] += 0.16f * light;
  }
}

}  // namespace nanommo
