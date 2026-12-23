#include "client/figures/crystals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/swords.h"
#include "common/content/weapons.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Reproducible random numbers in [-1, 1].
class Chance {
 public:
  explicit Chance(uint32_t seed) : seed_(seed) {}

  float Next() {
    return static_cast<float>(Hash(seed_, ++drawn_, 0) & 0xffffff) /
               8388607.5f -
           1.0f;
  }

 private:
  uint32_t seed_;
  int32_t drawn_ = 0;
};

// Darkens and saturates the color below 1, and blends it to white above 1.
Color Toned(Color color, float tone) {
  const auto by = [tone](unsigned char c) {
    const float share = static_cast<float>(c) / 255.0f;
    const float to = tone <= 1.0f ? tone * std::pow(share, 2.0f - tone)
                                  : share + (1.0f - share) * (tone - 1.0f);
    return static_cast<unsigned char>(
        std::lround(255.0f * std::clamp(to, 0.0f, 1.0f)));
  };
  return {by(color.r), by(color.g), by(color.b), color.a};
}

// A six-sided crystal, flattened along `flat`.
struct Shard {
  Vector3 foot;
  Vector3 along;
  Vector3 flat;
  float length;
  // Half of its extents.
  float wide;
  float deep;
  // Fraction of the length that the pointed end takes.
  float point;
  // Width at the start of the point, as a fraction of the width at the foot.
  float taper;
  // Number of growth steps in the outline.
  int steps;
  float uneven;
  Color from;
  Color to;
  // Color of the line along the ridges.
  std::optional<Color> core;
  // Contrast of the facets.
  float contrast = 1.0f;
};

// The six corners of a ring run round the cross-section.
//
//          1 2          +z, front
//        /     \        0 and 3 are the edges, 1-2 and 4-5 the ridges,
//      0         3      off the middle for a broad and a narrow facet
//        \     /        on either side
//          5 4
//
// In this order the faces between two rings wind outward.
constexpr int kSides = 6;
constexpr std::array<float, kSides> kTones = {0.84f, 1.6f, 1.4f,
                                              0.76f, 1.6f, 1.24f};

void AddShard(std::vector<Face>& faces, const Shard& shard, Chance& chance) {
  const Vector3 across =
      Vector3Normalize(Vector3CrossProduct(shard.along, shard.flat));
  // From fractions of the length and of half the extents.
  const auto at = [&](Vector3 local) {
    return Vector3Add(
        shard.foot,
        Vector3Add(Vector3Scale(across, local.x * shard.wide),
                   Vector3Add(Vector3Scale(shard.along, local.y * shard.length),
                              Vector3Scale(shard.flat, local.z * shard.deep))));
  };
  const float lift = shard.wide / shard.length;
  using Ring = std::array<Vector3, kSides>;
  const auto ring = [&](float y, float share, float uneven, float slope) {
    const float left = share * (1.0f + uneven * chance.Next());
    const float right = share * (1.0f + uneven * chance.Next());
    const float ridge = share * (0.2f + 0.9f * uneven * chance.Next());
    const float front = share * (1.0f + 0.5f * uneven * chance.Next());
    const float back = share * (1.0f + 0.5f * uneven * chance.Next());
    const float skew = slope * lift;
    // A vein that thins toward the point.
    const float line = shard.core ? 0.1f * share * (1.0f - 0.75f * y) *
                                        (1.0f + 0.8f * uneven * chance.Next())
                                  : 0.0f;
    return Ring{{{-left, y - skew, 0.0f},
                 {ridge - line, y, front},
                 {ridge + line, y, front},
                 {right, y + skew, 0.0f},
                 {-ridge + line, y, -back},
                 {-ridge - line, y, -back}}};
  };

  std::vector<std::pair<float, Ring>> rings;
  rings.emplace_back(0.0f, ring(0.0f, 0.72f, 0.0f, 0.0f));
  const float body = 1.0f - shard.point;
  const float swell = std::min(0.5f * body, 1.6f * lift);
  rings.emplace_back(swell, ring(swell, 1.0f, 0.4f * shard.uneven, 0.0f));
  for (int k = 1; k <= shard.steps; ++k) {
    const float u =
        (static_cast<float>(k) + 0.5f * shard.uneven * chance.Next()) /
        static_cast<float>(shard.steps + 1);
    const float y = swell + (body - swell) * u;
    const float share = std::lerp(1.0f, shard.taper, u);
    const float step = 0.4f * shard.uneven;
    // Alternates the side on which the crystal steps in first.
    const float slope = (k % 2 == 0 ? -1.0f : 1.0f) * shard.uneven *
                        (3.4f + 1.6f * chance.Next());
    rings.emplace_back(y, ring(y, share * (1.0f + 0.5f * step), step, slope));
    const float above = y + 1.5f * lift;
    rings.emplace_back(
        above, ring(above, share * (1.0f - 0.5f * step), 0.6f * step, slope));
  }
  const float cut = shard.point > 0.0f ? 0.3f * shard.point / lift : 0.0f;
  rings.emplace_back(body, ring(body, shard.taper, 0.3f * shard.uneven, cut));
  // Slopes of neighboring steps can cross on the edges.
  for (std::size_t k = 1; k < rings.size(); ++k) {
    for (const int edge : {0, 3}) {
      const float below = rings[k - 1].second[edge].y;
      float& y = rings[k].second[edge].y;
      y = std::max(y, below + 0.1f * lift);
    }
  }
  for (auto& [y, corners] : rings) {
    std::ranges::transform(corners, corners.begin(), at);
  }

  const auto color = [&](float y, int side, float spread) {
    if (shard.core && (side == 1 || side == 4)) {
      return *shard.core;
    }
    const float tone = kTones[side] + spread * chance.Next();
    return Toned(ColorLerp(shard.from, shard.to, std::clamp(y, 0.0f, 1.0f)),
                 1.0f + (tone - 1.0f) * shard.contrast);
  };
  constexpr float kSpread = 0.13f;
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const auto& [y0, low] = rings[k];
    const auto& [y1, high] = rings[k + 1];
    for (int s = 0; s < kSides; ++s) {
      const int next = (s + 1) % kSides;
      if (Vector3Distance(low[s], low[next]) < 1e-6f) {
        continue;
      }
      const float middle = (y0 + y1) / 2.0f;
      faces.push_back(
          {low[s], low[next], high[next], color(middle, s, kSpread)});
      faces.push_back({low[s], high[next], high[s], color(middle, s, kSpread)});
    }
  }
  const Ring& top = rings.back().second;
  const Vector3 tip = at({0.4f * shard.taper, 1.0f, 0.0f});
  for (int s = 0; s < kSides; ++s) {
    const int next = (s + 1) % kSides;
    if (Vector3Distance(top[s], top[next]) >= 1e-6f) {
      faces.push_back(
          {top[s], top[next], tip, Toned(color(1.0f, s, kSpread), 1.12f)});
    }
  }
  const Ring& foot = rings.front().second;
  for (int s = 1; s + 1 < kSides; ++s) {
    faces.push_back({foot[0], foot[s + 1], foot[s], shard.from});
  }
}

// A root through `path`, thinning from `thick` to a point.
void AddRoot(std::vector<Face>& faces, const std::vector<Vector3>& path,
             float thick, Color color) {
  std::vector<Vector2> radii;
  std::vector<Color> colors;
  for (std::size_t k = 0; k < path.size(); ++k) {
    const float u = static_cast<float>(k) / static_cast<float>(path.size() - 1);
    const float radius = thick * std::max(1.0f - u * u, 0.06f);
    radii.push_back({radius, radius});
    if (k + 1 < path.size()) {
      colors.push_back(Toned(color, 1.0f + 0.12f * u));
    }
  }
  AddBar(faces, path, radii, 5, 0.0f, colors);
}

std::vector<Face> Grow(const items::Sword& given, float contrast) {
  const items::Sword sword = Filled(given);
  const items::Crystal& crystal = sword.crystal();
  const Color steel = GetColor(sword.steel());
  const Color tip = GetColor(crystal.tip());
  const Color edge = GetColor(sword.edge());
  const Color hilt = GetColor(sword.hilt());
  const Color wrap = GetColor(sword.wrap());
  const float blade = sword.blade();
  const float wide = sword.width() / 2.0f;
  const float deep = wide * crystal.depth();
  const float foot = 1.0f - blade;
  Chance chance(crystal.seed());
  std::vector<Face> faces;

  // The blade starts inside the hilt.
  constexpr float kSunk = 0.012f;
  AddShard(faces,
           {.foot = {0.0f, foot - kSunk, 0.0f},
            .along = {0.0f, 1.0f, 0.0f},
            .flat = {0.0f, 0.0f, 1.0f},
            .length = blade + kSunk,
            .wide = wide,
            .deep = deep,
            .point = sword.point(),
            .taper = 0.56f,
            .steps = 5,
            .uneven = crystal.uneven(),
            .from = steel,
            .to = tip,
            .core = edge,
            .contrast = contrast},
           chance);

  const auto shards = static_cast<int>(crystal.shards());
  for (int k = 0; k < shards; ++k) {
    const float side = k % 2 == 0 ? -1.0f : 1.0f;
    const float u = static_cast<float>(k) / static_cast<float>(shards);
    const float length = blade * std::lerp(0.36f, 0.07f, std::sqrt(u)) *
                         (1.0f + 0.2f * crystal.uneven() * chance.Next());
    const float lean =
        (3.0f + 52.0f * u + 6.0f * crystal.uneven() * chance.Next()) * DEG2RAD;
    const float toward = (k % 4 < 2 ? 1.0f : -1.0f) * (0.1f + 0.5f * u);
    const Vector3 along = Vector3Normalize(
        {side * std::sin(lean), std::cos(lean), toward * std::sin(lean)});
    const Vector3 flat = Vector3Normalize(
        Vector3Subtract({0.0f, 0.0f, 1.0f}, Vector3Scale(along, along.z)));
    const float half = wide * std::lerp(0.54f, 0.46f, u);
    AddShard(faces,
             {.foot = {side * wide * 0.55f, foot - kSunk * 0.5f,
                       toward * deep * 0.8f},
              .along = along,
              .flat = flat,
              .length = length,
              .wide = half,
              .deep = half * 0.8f,
              .point = std::min(0.45f, 2.0f * half / length),
              .taper = 0.86f,
              .steps = k < 2 ? 1 : 0,
              .uneven = crystal.uneven(),
              .from = steel,
              .to = ColorLerp(steel, tip, 0.5f),
              .core = std::nullopt,
              .contrast = contrast},
             chance);
  }

  // A crystal for a pommel, held by the lower ends of the strands.
  constexpr float kPommel = 0.052f;
  constexpr float kStrand = 0.0062f;
  AddShard(faces,
           {.foot = {0.0f, kPommel, 0.0f},
            .along = {0.0f, -1.0f, 0.0f},
            .flat = {0.0f, 0.0f, 1.0f},
            .length = kPommel,
            .wide = 0.0105f,
            .deep = 0.0085f,
            .point = 0.5f,
            .taper = 1.0f,
            .steps = 0,
            .uneven = 0.0f,
            .from = steel,
            .to = steel,
            .core = std::nullopt,
            .contrast = contrast},
           chance);

  constexpr int kStrands = 3;
  constexpr float kFrom = 0.026f;
  const float to = foot - 0.004f;
  const int rings = std::clamp(static_cast<int>(sword.wraps()) * 3, 12, 192);
  for (int s = 0; s < kStrands; ++s) {
    std::vector<Vector3> path;
    std::vector<Vector2> radii;
    for (int k = 0; k <= rings; ++k) {
      const float u = static_cast<float>(k) / static_cast<float>(rings);
      const float y = std::lerp(kFrom, to, u);
      // Opens at both ends, round the pommel and round the blade.
      const float low = std::max(1.0f - (y - kFrom) / 0.04f, 0.0f);
      const float high = std::max(1.0f - (to - y) / 0.035f, 0.0f);
      const float out = 0.0052f + 0.006f * low * (1.0f - 0.4f * low) +
                        0.55f * wide * high * high;
      const float angle =
          kTurn * (static_cast<float>(sword.wraps()) * u / kStrands +
                   static_cast<float>(s) / kStrands);
      const float thick = kStrand * (1.0f - 0.55f * low * low + 0.25f * high);
      path.push_back({out * std::cos(angle), y, out * std::sin(angle)});
      radii.push_back({thick, thick});
    }
    AddBar(faces, path, radii, 6, static_cast<float>(s),
           std::vector<Color>(static_cast<std::size_t>(rings),
                              s == 0 ? wrap : hilt));
  }

  const float middle = foot - 0.02f;
  const float guard = sword.guard() / 2.0f;
  if (guard > 0.0f) {
    for (const float side : {-1.0f, 1.0f}) {
      constexpr int kSteps = 7;
      const float reach = guard * (side < 0.0f ? 1.0f : 0.9f);
      const float wave = 0.006f * chance.Next();
      std::vector<Vector3> path;
      for (int k = 0; k <= kSteps; ++k) {
        const float u = static_cast<float>(k) / kSteps;
        path.push_back({side * reach * u,
                        middle - sword.droop() * u * u +
                            wave * std::sin(kTurn * 0.75f * u),
                        0.004f * std::sin(kTurn * u)});
      }
      AddRoot(faces, path, 0.0095f, hilt);
      const Vector3 knee = path[4];
      AddRoot(faces,
              {knee,
               {knee.x + side * 0.004f, knee.y + 0.011f, knee.z + 0.003f},
               {knee.x + side * 0.003f, knee.y + 0.026f, knee.z + 0.004f}},
              0.0045f, hilt);
    }
  }

  const auto roots = static_cast<int>(crystal.roots());
  for (int k = 0; k < roots; ++k) {
    const float angle =
        kTurn * (static_cast<float>(k) + 0.5f) / static_cast<float>(roots) +
        0.25f * chance.Next();
    const float climbs = 0.075f * (1.0f + 0.45f * chance.Next());
    const auto on = [&](float y, float off, float turn) {
      return Vector3{std::cos(angle + turn) * (wide * 0.95f + off), y,
                     std::sin(angle + turn) * (deep * 0.8f + off)};
    };
    AddRoot(
        faces,
        {on(middle - 0.004f, -0.004f, 0.0f), on(foot + 0.004f, 0.004f, 0.1f),
         on(foot + climbs * 0.45f, 0.0025f, 0.3f),
         on(foot + climbs * 0.8f, 0.001f, 0.35f),
         on(foot + climbs, -0.001f, 0.6f)},
        0.0062f, k % 3 == 0 ? wrap : hilt);
  }
  return faces;
}

}  // namespace

std::vector<Face> GrowSword(const items::Sword& sword) {
  return Grow(sword, 1.0f);
}

std::vector<Face> GrowSwordForPicture(const items::Sword& sword) {
  constexpr float kContrast = 0.4f;
  constexpr float kThick = 1.8f;
  constexpr uint32_t kShards = 4;
  items::Sword plain = Filled(sword);
  items::Crystal& crystal = *plain.mutable_crystal();
  crystal.set_shards(std::min(crystal.shards(), kShards));
  std::vector<Face> faces = Grow(plain, kContrast);
  for (Face& face : faces) {
    for (Vector3* corner : {&face.a, &face.b, &face.c}) {
      corner->x *= kThick;
      corner->z *= kThick;
    }
  }
  return faces;
}

}  // namespace nanommo
