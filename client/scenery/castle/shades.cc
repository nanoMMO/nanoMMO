#include "client/scenery/castle/shades.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <raymath.h>

#include "client/render/spread.h"

namespace nanommo {

namespace {

// Leaves the shape inside the mesh, whose far side is then in the shade.
constexpr float kInside = 0.9f;

float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Stones that are laid one by one have corners enough.
bool Broad(Stuff stuff) {
  return stuff == Stuff::kFlags || stuff == Stuff::kWood ||
         stuff == Stuff::kPlaster || stuff == Stuff::kAshlar ||
         stuff == Stuff::kCloth;
}

Masonry::Corner Middle(const Masonry::Corner& a, const Masonry::Corner& b) {
  const auto mean = [](unsigned char x, unsigned char y) {
    return static_cast<unsigned char>((x + y) / 2);
  };
  return {Vector3Scale(Vector3Add(a.at, b.at), 0.5f),
          Vector3Normalize(Vector3Add(a.normal, b.normal)),
          Vector2Scale(Vector2Add(a.uv, b.uv), 0.5f),
          {mean(a.tint.r, b.tint.r), mean(a.tint.g, b.tint.g),
           mean(a.tint.b, b.tint.b), a.tint.a}};
}

// Keeps what it worked out last, since faces that join have the same corners.
class KeptLight {
 public:
  explicit KeptLight(const LightAt& light) : light_(light) {}

  Vector2 At(Vector3 at, Vector3 normal) {
    uint32_t hash = 0;
    for (const float value : {at.x, at.y, at.z, normal.x, normal.y, normal.z}) {
      hash = (std::rotl(hash, 5) ^ std::bit_cast<uint32_t>(value)) * 0x9e3779b1;
    }
    Entry& entry = entries_[hash >> (32 - kBits)];
    if (!entry.used || !Same(entry.at, at) || !Same(entry.normal, normal)) {
      entry = {at, normal, light_(at, normal), true};
    }
    return entry.light;
  }

  void Light(Masonry& masonry, int corner) {
    const Vector2 light = At(masonry.At(corner), masonry.NormalAt(corner));
    masonry.Light(corner, light.x, light.y);
  }

 private:
  static constexpr int kBits = 12;
  struct Entry {
    Vector3 at;
    Vector3 normal;
    Vector2 light;
    bool used = false;
  };

  static bool Same(Vector3 a, Vector3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
  }

  const LightAt& light_;
  std::vector<Entry> entries_ = std::vector<Entry>(1 << kBits);
};

class Refiner {
 public:
  Refiner(Masonry& out, const LightAt& light) : out_(out), light_(light) {}

  void Add(const Masonry::Corner& a, const Masonry::Corner& b,
           const Masonry::Corner& c, Stuff stuff) {
    if (Broad(stuff)) {
      Split(Of(a), Of(b), Of(c), stuff);
    } else {
      Keep(a, b, c, stuff);
    }
  }

 private:
  struct Spot {
    Masonry::Corner corner;
    Vector2 light;
  };

  Spot Of(const Masonry::Corner& corner) {
    return {corner, light_.At(corner.at, corner.normal)};
  }

  void Keep(const Masonry::Corner& a, const Masonry::Corner& b,
            const Masonry::Corner& c, Stuff stuff) {
    const int first = out_.corners();
    out_.Add(a, b, c, stuff);
    for (int k = first; k < out_.corners(); ++k) {
      light_.Light(out_, k);
    }
  }

  void Split(const Spot& a, const Spot& b, const Spot& c, Stuff stuff) {
    const std::array<const Spot*, 3> spots = {&a, &b, &c};
    std::array<bool, 3> bends{};
    for (std::size_t k = 0; k < 3 && !Sliver(a, b, c); ++k) {
      bends[k] = Bends(*spots[k], *spots[(k + 1) % 3]);
    }
    const auto split = std::ranges::count(bends, true);
    if (split == 0) {
      Keep(a.corner, b.corner, c.corner, stuff);
      return;
    }
    // Turned for the split edges to come first.
    std::size_t first = 0;
    while (!bends[first] || (split == 2 && bends[(first + 2) % 3])) {
      ++first;
    }
    const Spot& p = *spots[first];
    const Spot& q = *spots[(first + 1) % 3];
    const Spot& r = *spots[(first + 2) % 3];
    const Spot pq = Of(Middle(p.corner, q.corner));
    if (split == 1) {
      Split(p, pq, r, stuff);
      Split(pq, q, r, stuff);
      return;
    }
    const Spot qr = Of(Middle(q.corner, r.corner));
    Split(pq, q, qr, stuff);
    if (split == 2) {
      Split(p, pq, qr, stuff);
      Split(p, qr, r, stuff);
      return;
    }
    const Spot rp = Of(Middle(r.corner, p.corner));
    Split(p, pq, rp, stuff);
    Split(rp, qr, r, stuff);
    Split(pq, qr, rp, stuff);
  }

  // Beside a long edge that just stays whole, splitting would go on for good.
  static bool Sliver(const Spot& a, const Spot& b, const Spot& c) {
    constexpr float kThinnest = 0.08f;
    const Vector3 ab = Vector3Subtract(b.corner.at, a.corner.at);
    const Vector3 ac = Vector3Subtract(c.corner.at, a.corner.at);
    const float longest = std::max({Vector3Length(ab), Vector3Length(ac),
                                    Vector3Distance(b.corner.at, c.corner.at)});
    return Vector3Length(Vector3CrossProduct(ab, ac)) < kThinnest * longest;
  }

  bool Bends(const Spot& a, const Spot& b) {
    constexpr float kShortest = 0.45f;
    constexpr float kShows = 0.07f;
    const float length = Vector3Distance(a.corner.at, b.corner.at);
    if (length < kShortest) {
      return false;
    }
    for (const float share : {0.5f, 0.25f, 0.75f}) {
      if (share != 0.5f && length < 1.0f) {
        break;
      }
      const Vector2 there =
          light_.At(Vector3Lerp(a.corner.at, b.corner.at, share),
                    Vector3Normalize(
                        Vector3Lerp(a.corner.normal, b.corner.normal, share)));
      const Vector2 drawn = Vector2Lerp(a.light, b.light, share);
      if (std::abs(there.x - drawn.x) > kShows ||
          std::abs(there.y - drawn.y) > kShows) {
        return true;
      }
    }
    return false;
  }

  Masonry& out_;
  KeptLight light_;
};

}  // namespace

float Blocker::Around() const {
  return round ? half.x : Vector2Length({half.x, half.z});
}

Vector3 Blocker::Closest(Vector3 at) const {
  const Vector3 off = Vector3Subtract(at, middle);
  const float y = std::clamp(off.y, -half.y, half.y);
  if (round) {
    const float out = Vector2Length({off.x, off.z});
    const float share = out > half.x ? half.x / out : 1.0f;
    return Vector3Add(middle, {off.x * share, y, off.z * share});
  }
  return Vector3Add(middle, {std::clamp(off.x, -half.x, half.x), y,
                             std::clamp(off.z, -half.z, half.z)});
}

float Blocker::Off(Vector3 at) const {
  const Vector3 off = Vector3Subtract(at, middle);
  const float up = std::abs(off.y) - half.y;
  if (round) {
    const float out = Vector2Length({off.x, off.z}) - half.x;
    return std::min(std::max(out, up), 0.0f) +
           Vector2Length({std::max(out, 0.0f), std::max(up, 0.0f)});
  }
  const Vector3 out{std::abs(off.x) - half.x, up, std::abs(off.z) - half.z};
  return std::min(std::max({out.x, out.y, out.z}), 0.0f) +
         Vector3Length(Vector3Max(out, {}));
}

float Blocker::Deepest(Vector3 from, Vector3 way) const {
  float enters = -1e9f;
  float leaves = 1e9f;
  const auto between = [&](float off, float along, float reach) {
    if (std::abs(along) > 1e-4f) {
      const float middle = off / along;
      const float around = reach / std::abs(along);
      enters = std::max(enters, middle - around);
      leaves = std::min(leaves, middle + around);
    }
  };
  const Vector3 off = Vector3Subtract(middle, from);
  between(off.y, way.y, half.y);
  if (round) {
    const float flat = Vector2Length({way.x, way.z});
    if (flat > 1e-4f) {
      const float past = (off.x * way.z - off.z * way.x) / flat;
      between((off.x * way.x + off.z * way.z) / flat, flat,
              std::sqrt(std::max(half.x * half.x - past * past, 0.0f)));
    }
  } else {
    between(off.x, way.x, half.x);
    between(off.z, way.z, half.z);
  }
  enters = std::clamp(enters, 0.0f, 1.0f);
  leaves = std::clamp(leaves, 0.0f, 1.0f);
  return (enters + leaves) / 2.0f;
}

Shadow::Shadow(Vector3 light, float wide, float reach,
               const std::vector<Blocker>& blockers)
    : light_(light), wide_(wide) {
  for (const Blocker& blocker : blockers) {
    const Vector2 way{blocker.middle.x - light.x, blocker.middle.z - light.z};
    const float far = Vector2Length(way);
    const float around = blocker.Around() + 0.5f * wide;
    if (far - around > reach || blocker.Off(light) < 0.0f) {
      continue;
    }
    const Near near{blocker, far - around, blocker.Around()};
    if (far <= around) {
      for (std::vector<Near>& all : ways_) {
        all.push_back(near);
      }
      continue;
    }
    // At most half of the way round.
    const float half = std::asin(around / far);
    const int last = WayOf(Vector2Rotate(way, half));
    int k = WayOf(Vector2Rotate(way, -half));
    ways_[k].push_back(near);
    while (k != last) {
      k = (k + 1) % kWays;
      ways_[k].push_back(near);
    }
  }
}

int Shadow::WayOf(Vector2 way) {
  // Grows with the angle as the tangent does in each quarter, from 0 to 4.
  const float across = std::abs(way.x) + std::abs(way.y);
  const float share = across > 0.0f ? way.y / across : 0.0f;
  const float quarters = way.x < 0.0f   ? 2.0f - share
                         : share < 0.0f ? 4.0f + share
                                        : share;
  return static_cast<int>(quarters / 4.0f * static_cast<float>(kWays)) % kWays;
}

float Shadow::Reaches(Vector3 at) const {
  const Vector3 way = Vector3Subtract(light_, at);
  const float flat = Vector2Length({way.x, way.z});
  const float half = 0.5f * wide_;
  const float low = std::min(at.y, light_.y);
  const float high = std::max(at.y, light_.y);
  float share = 1.0f;
  for (const auto& [blocker, from, around] : ways_[WayOf({-way.x, -way.z})]) {
    const float x = blocker.middle.x - at.x;
    const float y = blocker.middle.y;
    const float z = blocker.middle.z - at.z;
    const float tall = blocker.half.y + half;
    if (flat < from || low > y + tall || high < y - tall ||
        std::abs(x * way.z - z * way.x) > (around + half) * flat) {
      continue;
    }
    // Where the way to the light is deepest in the shape, or closest to it, and
    // how much of the light's cone it covers there.
    const float t = std::clamp(blocker.Deepest(at, way), 0.02f, 1.0f);
    const float gap = blocker.Off(Vector3Add(at, Vector3Scale(way, t)));
    const float cone = std::max(half * t, 0.03f);
    if (gap >= cone || blocker.Off(at) < 0.0f) {
      continue;
    }
    share = std::min(share, Smooth(0.5f + 0.5f * gap / cone));
  }
  return share;
}

namespace {

void AddBlockers(const CastleFitting& fitting, std::vector<Blocker>& blockers) {
  const bool turned =
      fitting.facing == castle::EAST || fitting.facing == castle::WEST;
  const float x = kInside * (turned ? fitting.depth : fitting.width) / 2.0f;
  const float z = kInside * (turned ? fitting.width : fitting.depth) / 2.0f;
  const auto put = [&](float from, float to, float half_x, float half_z,
                       bool round) {
    blockers.push_back(
        {.middle = {fitting.x, fitting.y + (from + to) / 2.0f, fitting.z},
         .half = {half_x, (to - from) / 2.0f, half_z},
         .round = round});
  };
  const float tall = fitting.height;
  switch (fitting.kind) {
    case castle::Fitting::TABLE:
    case castle::Fitting::DESK:
    case castle::Fitting::BENCH:
      // Thick enough to cover the cone of a flame.
      put(0.35f * tall, tall - 0.02f, x, z, false);
      break;
    case castle::Fitting::SHELF:
    case castle::Fitting::THRONE:
      put(0.0f, 0.97f * tall, x, z, false);
      break;
    case castle::Fitting::BED:
      put(0.0f, 0.6f, x, z, false);
      break;
    case castle::Fitting::PILLAR:
      put(0.0f, tall, x, x, true);
      break;
    case castle::Fitting::BARREL:
    case castle::Fitting::GLOBE:
      put(0.0f, 0.95f * tall, x, x, true);
      break;
    case castle::Fitting::STATUE: {
      // A plinth and a figure that narrows to the hood.
      constexpr float kPlinth = 0.84f;
      const float size = (tall - kPlinth) / 2.28f;
      put(0.0f, kPlinth, x, z, false);
      put(kPlinth, kPlinth + 1.0f * size, 0.42f * size, 0.0f, true);
      put(kPlinth + 1.0f * size, kPlinth + 1.7f * size, 0.34f * size, 0.0f,
          true);
      put(kPlinth + 1.7f * size, kPlinth + 2.2f * size, 0.16f * size, 0.0f,
          true);
      break;
    }
    default:
      break;
  }
}

}  // namespace

std::vector<Blocker> BlockersOf(const CastlePlan& plan) {
  std::vector<Blocker> blockers;
  for (const CastleFitting& fitting : plan.fittings) {
    AddBlockers(fitting, blockers);
  }
  return blockers;
}

float Beside(const std::vector<Blocker>& blockers, Vector3 at, Vector3 normal) {
  constexpr float kReach = 1.2f;
  constexpr float kFades = 0.35f;
  constexpr float kMost = 0.62f;
  float left = 1.0f;
  for (const Blocker& blocker : blockers) {
    const Vector3 way = Vector3Subtract(blocker.Closest(at), at);
    if (Vector3LengthSqr(way) > kReach * kReach) {
      continue;
    }
    const float off = Vector3Length(way);
    // None on the faces, which turn away from it.
    const bool under =
        normal.y > 0.9f && at.y < blocker.middle.y - blocker.half.y + 0.1f;
    const float turned =
        off > 1e-4f ? Vector3DotProduct(normal, way) / off : -1.0f;
    const float faces = under ? 1.0f : std::clamp(1.0f + turned, 0.0f, 1.0f);
    left = std::min(left, 1.0f - kMost * faces * std::exp(-off / kFades));
  }
  return left;
}

void LightCorners(Masonry& masonry, std::span<const int> corners,
                  const LightAt& light) {
  constexpr std::size_t kEach = 1024;
  const std::size_t parts = (corners.size() + kEach - 1) / kEach;
  Spread(static_cast<int>(parts), [&](int part) {
    KeptLight kept(light);
    const std::span<const int> rest = corners.subspan(part * kEach);
    for (const int corner : rest.first(std::min(kEach, rest.size()))) {
      kept.Light(masonry, corner);
    }
  });
}

Masonry Refined(const Masonry& masonry, const LightAt& light) {
  constexpr int kEach = 256;
  const int triangles = masonry.triangles();
  std::vector<Masonry> parts((triangles + kEach - 1) / kEach);
  Spread(static_cast<int>(parts.size()), [&](int part) {
    Refiner refiner(parts[part], light);
    const int end = std::min(triangles, (part + 1) * kEach);
    for (int k = part * kEach; k < end; ++k) {
      refiner.Add(masonry.CornerAt(3 * k), masonry.CornerAt(3 * k + 1),
                  masonry.CornerAt(3 * k + 2), masonry.StuffAt(3 * k));
    }
  });
  Masonry out;
  for (const Masonry& part : parts) {
    out.Append(part);
  }
  return out;
}

}  // namespace nanommo
