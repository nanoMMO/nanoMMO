#include "client/figures/moon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr uint32_t kSeed = 1969;

/// A corner of the moon's surface, about 1 from the middle.
struct Spot {
  Vector3 at;
  /// How light the ground is, about 1.
  float tone = 1.0f;
  /// From 0 on the highlands to 1 on a sea.
  float sea = 0.0f;
};

struct Surface {
  std::vector<Spot> spots;
  std::vector<std::array<std::size_t, 3>> faces;
};

Vector3 Along(Vector3 from, Vector3 way, float by) {
  return Vector3Add(from, Vector3Scale(way, by));
}

float Noise(Vector3 at) {
  const auto low = [](float x) { return static_cast<int>(std::floor(x)); };
  const std::array<int, 3> cell = {low(at.x), low(at.y), low(at.z)};
  const Vector3 in{Smooth(at.x - static_cast<float>(cell[0])),
                   Smooth(at.y - static_cast<float>(cell[1])),
                   Smooth(at.z - static_cast<float>(cell[2]))};
  float sum = 0.0f;
  for (int i = 0; i < 8; ++i) {
    const int x = i & 1;
    const int y = (i >> 1) & 1;
    const int z = i >> 2;
    const float share = (x != 0 ? in.x : 1.0f - in.x) *
                        (y != 0 ? in.y : 1.0f - in.y) *
                        (z != 0 ? in.z : 1.0f - in.z);
    sum += share * Random(kSeed, static_cast<uint32_t>(cell[0] + x + 64),
                          static_cast<uint32_t>(cell[1] + y + 64),
                          static_cast<uint32_t>(cell[2] + z + 64));
  }
  return sum;
}

struct Crater {
  Vector3 at;
  float radius = 0.1f;
  /// Bright dust that it threw out in rays.
  bool young = false;
};

std::vector<Crater> Craters() {
  std::vector<Crater> craters;
  for (uint32_t i = 0; i < 54; ++i) {
    const float high = 2.0f * Random(kSeed, 1, i, 0) - 1.0f;
    const float turn = 2.0f * PI * Random(kSeed, 1, i, 1);
    const float flat = std::sqrt(1.0f - high * high);
    const float dice = Random(kSeed, 1, i, 2);
    craters.push_back(
        {.at = {flat * std::cos(turn), high, flat * std::sin(turn)},
         .radius = 0.1f + 0.3f * dice * dice * dice,
         .young = i % 11 == 0});
  }
  return craters;
}

Spot SpotAt(Vector3 way, const std::vector<Crater>& craters) {
  const float seas = 0.65f * Noise(Vector3Scale(way, 1.6f)) +
                     0.35f * Noise(Vector3Scale(way, 3.9f));
  Spot spot{.at = way};
  spot.sea = Smooth((seas - 0.5f) / 0.07f);
  spot.tone = 0.9f + 0.2f * Noise(Vector3Scale(way, 9.0f));
  float height = -0.012f * spot.sea;
  for (const Crater& crater : craters) {
    const float t = Vector3Distance(way, crater.at) / crater.radius;
    const float deep = 0.2f * crater.radius;
    if (t < 1.0f) {
      height += deep * (1.35f * t * t - 1.0f);
      spot.tone *= std::lerp(0.6f, 1.16f, Smooth((t - 0.5f) / 0.45f));
    } else if (t < 1.6f) {
      height += 0.35f * deep * (1.6f - t) / 0.6f;
      spot.tone *= std::lerp(1.16f, 1.0f, (t - 1.0f) / 0.6f);
    }
    if (crater.young && t > 1.0f && t < 7.0f) {
      const Vector3 off = Vector3Subtract(way, crater.at);
      const float ray = Noise(Vector3Scale(Vector3Normalize(off), 3.4f));
      const float dust = Smooth((ray - 0.52f) / 0.1f) * (1.0f - t / 7.0f);
      spot.tone += 0.25f * dust;
      spot.sea *= 1.0f - 0.7f * dust;
    }
  }
  spot.at = Vector3Scale(way, 1.0f + height);
  return spot;
}

/// An icosahedron with the faces cut in four, four times.
const Surface& Ground() {
  static const auto* const kGround = [] {
    constexpr float kGolden = 1.618034f;
    std::vector<Vector3> ways = {
        {-1, kGolden, 0}, {1, kGolden, 0}, {-1, -kGolden, 0}, {1, -kGolden, 0},
        {0, -1, kGolden}, {0, 1, kGolden}, {0, -1, -kGolden}, {0, 1, -kGolden},
        {kGolden, 0, -1}, {kGolden, 0, 1}, {-kGolden, 0, -1}, {-kGolden, 0, 1}};
    for (Vector3& way : ways) {
      way = Vector3Normalize(way);
    }
    std::vector<std::array<std::size_t, 3>> faces = {
        {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
        {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
        {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
        {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1}};
    for (int time = 0; time < 4; ++time) {
      std::map<std::pair<std::size_t, std::size_t>, std::size_t> halfway;
      const auto between = [&](std::size_t a, std::size_t b) {
        const auto [found, added] =
            halfway.try_emplace(std::minmax(a, b), ways.size());
        if (added) {
          ways.push_back(Vector3Normalize(Vector3Add(ways[a], ways[b])));
        }
        return found->second;
      };
      std::vector<std::array<std::size_t, 3>> finer;
      for (const auto& [a, b, c] : faces) {
        const std::size_t ab = between(a, b);
        const std::size_t bc = between(b, c);
        const std::size_t ca = between(c, a);
        finer.push_back({a, ab, ca});
        finer.push_back({ab, b, bc});
        finer.push_back({ca, bc, c});
        finer.push_back({ab, bc, ca});
      }
      faces = std::move(finer);
    }
    const std::vector<Crater> craters = Craters();
    auto* ground = new Surface{.faces = std::move(faces)};
    for (const Vector3& way : ways) {
      ground->spots.push_back(SpotAt(way, craters));
    }
    return ground;
  }();
  return *kGround;
}

/// What is left of a face on the side of the plane that `way` points to.
std::vector<Spot> Clip(const std::array<Spot, 3>& face, Vector3 way) {
  std::vector<Spot> kept;
  for (std::size_t i = 0; i < 3; ++i) {
    const Spot& a = face[i];
    const Spot& b = face[(i + 1) % 3];
    const float da = Vector3DotProduct(a.at, way);
    const float db = Vector3DotProduct(b.at, way);
    if (da >= 0.0f) {
      kept.push_back(a);
    }
    if ((da >= 0.0f) != (db >= 0.0f)) {
      const float share = da / (da - db);
      kept.push_back({.at = Vector3Lerp(a.at, b.at, share),
                      .tone = std::lerp(a.tone, b.tone, share),
                      .sea = std::lerp(a.sea, b.sea, share)});
    }
  }
  return kept;
}

class Moon {
 public:
  Moon(const Moment& m, Canvas& canvas)
      : m_(m), canvas_(canvas), radius_(m.fx.size()), pale_(m.Main()) {
    const float waxed = std::min(m.age / m.span, 1.0f);
    middle_ = m.at;
    floor_ = canvas.terrain.HeightUnder(m.at.x, m.at.y, m.at.z);
    const float rises = EaseOut(std::min(waxed / 0.8f, 1.0f));
    middle_.y = std::lerp(floor_ - 1.05f * radius_, middle_.y, rises);
    since_ = m.age - m.span;
    eyeward_ = Vector3Normalize(Vector3Subtract(canvas.eye, middle_));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(kUp, eyeward_));
    // The sun goes around it as over a month, and stops short of full, where
    // the craters still have shadows.
    const float phase = std::lerp(1.9f, 0.6f, Smooth(waxed / 0.8f));
    sun_ = Vector3Normalize(
        Vector3Add(Vector3Add(Vector3Scale(eyeward_, std::cos(phase)),
                              Vector3Scale(right, std::sin(phase))),
                   Vector3Scale(kUp, 0.35f)));
    const float slant = m.fx.angle() * DEG2RAD;
    along_ = Vector3Add(Vector3Scale(canvas.right, std::cos(slant)),
                        Vector3Scale(canvas.up, std::sin(slant)));
    cut_ = Vector3Normalize(Vector3CrossProduct(along_, eyeward_));
    const float turn = 2.0f * PI * m.Random(0, 0) + 0.12f * m.now;
    for (const Spot& spot : Ground().spots) {
      spots_.push_back(spot);
      spots_.back().at = Vector3RotateByAxisAngle(spot.at, kUp, turn);
    }
  }

  void Draw() const {
    DrawHalo();
    // The cut hangs for a moment before the halves know of it.
    const float apart = since_ - 0.07f;
    if (apart <= 0.0f) {
      DrawPart({});
    } else {
      DrawPart(HalfAt(1.0f, apart));
      DrawPart(HalfAt(-1.0f, apart));
    }
    DrawCut();
  }

 private:
  /// From the cut to the ground, in seconds.
  static constexpr float kFalls = 0.57f;

  struct Part {
    /// 0 for the whole moon, or the side of the cut.
    float side = 0.0f;
    Vector3 off{};
    float tips = 0.0f;
    float left = 1.0f;
  };

  Part HalfAt(float side, float apart) const {
    const float fell = std::min(apart / kFalls, 1.0f);
    const float slid = 0.4f * radius_ * EaseOut(fell);
    Part part{.side = side, .off = Vector3Scale(along_, side * slid)};
    const bool top = side * cut_.y > 0.0f;
    const float drop = middle_.y - floor_ - 0.35f * radius_;
    part.off.y += 0.2f * radius_ * EaseOut(fell) * (top ? 1.0f : -0.4f) -
                  std::max(drop, 0.0f) * fell * fell;
    // The top half comes down on what stands in front of it.
    part.off = Along(part.off, AheadOf(m_.yaw),
                     (top ? -1.7f : -0.5f) * radius_ * fell * fell);
    part.tips = side * 0.75f * fell * fell;
    part.left = 1.0f - Smooth((apart - kFalls) / 0.4f);
    return part;
  }

  Vector3 Placed(Vector3 corner, const Part& part) const {
    const Vector3 tipped =
        Vector3RotateByAxisAngle(corner, eyeward_, part.tips);
    return Vector3Add(Vector3Add(middle_, part.off),
                      Vector3Scale(tipped, radius_));
  }

  Color ColorOf(const Spot& spot, float day) const {
    constexpr Color kSea{0x62, 0x68, 0x86, 0xFF};
    const Color night =
        m_.fx.shades_size() > 0 ? m_.Shade(0) : Color{0x1B, 0x21, 0x44, 0xFF};
    const Color ground = ColorLerp(pale_, kSea, 0.9f * spot.sea);
    const auto toned = [&](unsigned char c) {
      return static_cast<unsigned char>(
          std::clamp(static_cast<float>(c) * spot.tone, 0.0f, 255.0f));
    };
    return ColorLerp(
        night, Color{toned(ground.r), toned(ground.g), toned(ground.b), 0xFF},
        day);
  }

  void DrawPart(const Part& part) const {
    if (part.left <= 0.0f) {
      return;
    }
    const Vector3 way = Vector3Scale(cut_, part.side);
    const float shine = std::lerp(0.34f, 0.07f, canvas_.daylight);
    std::vector<Vector3> rim;
    for (const auto& [a, b, c] : Ground().faces) {
      const std::array<Spot, 3> face = {spots_[a], spots_[b], spots_[c]};
      const Vector3 normal = FaceNormal(face[0].at, face[1].at, face[2].at);
      std::vector<Spot> kept(face.begin(), face.end());
      if (part.side != 0.0f) {
        kept = Clip(face, way);
        for (const Spot& spot : kept) {
          if (std::abs(Vector3DotProduct(spot.at, way)) < 1e-4f) {
            rim.push_back(spot.at);
          }
        }
      }
      // The far side of a whole moon can't be seen.
      if (kept.size() < 3 ||
          (part.side == 0.0f && Vector3DotProduct(normal, eyeward_) < -0.3f)) {
        continue;
      }
      // The ball's shade, and that of the craters' walls on top of it.
      const float wall = Vector3DotProduct(
          Vector3Subtract(normal, Vector3Normalize(face[0].at)), sun_);
      const auto day = [&](const Spot& spot) {
        return Smooth(1.3f *
                          Vector3DotProduct(Vector3Normalize(spot.at), sun_) +
                      0.3f + 0.9f * wall);
      };
      const Pieces::How how{.glow = shine * (0.25f + 0.75f * day(kept[0])),
                            .left = part.left};
      for (std::size_t i = 2; i < kept.size(); ++i) {
        canvas_.pieces.Add(
            {Placed(kept[0].at, part), Placed(kept[i - 1].at, part),
             Placed(kept[i].at, part)},
            {ColorOf(kept[0], day(kept[0])),
             ColorOf(kept[i - 1], day(kept[i - 1])),
             ColorOf(kept[i], day(kept[i]))},
            how);
      }
    }
    DrawInside(part, way, std::move(rim));
  }

  /// The cut face, which is hot toward the middle.
  void DrawInside(const Part& part, Vector3 way,
                  std::vector<Vector3> rim) const {
    if (rim.size() < 3) {
      return;
    }
    const Vector3 other = Vector3CrossProduct(way, along_);
    std::ranges::sort(rim, {}, [&](const Vector3& corner) {
      return std::atan2(Vector3DotProduct(corner, other),
                        Vector3DotProduct(corner, along_));
    });
    const Color crust = ColorLerp(pale_, BLACK, 0.35f);
    const Color core = Hot(pale_, 0.6f);
    for (std::size_t i = 0; i < rim.size(); ++i) {
      const Vector3 a = rim[i];
      const Vector3 b = rim[(i + 1) % rim.size()];
      const Vector3 a_in = Vector3Scale(a, 0.55f);
      const Vector3 b_in = Vector3Scale(b, 0.55f);
      const auto add = [&](Vector3 p, Vector3 q, Vector3 r, Color color,
                           float glow) {
        canvas_.pieces.Add(Placed(p, part), Placed(q, part), Placed(r, part),
                           color, {.glow = glow, .left = part.left});
      };
      add({}, a_in, b_in, core, 0.7f);
      add(a_in, a, b, crust, 0.12f);
      add(a_in, b, b_in, crust, 0.12f);
    }
  }

  void DrawHalo() const {
    const float left =
        std::clamp(m_.age / 0.4f, 0.0f, 1.0f) *
        (1.0f - Smooth(std::max(since_, 0.0f) / (kFalls + 0.07f)));
    const float wide = 1.75f * radius_;
    canvas_.strokes.Use({.style = Strokes::Style::kSoft,
                         .bright = 0.45f * m_.calm,
                         .cover = 0.1f});
    canvas_.strokes.Sheet(Along(middle_, eyeward_, -radius_),
                          Vector3Scale(canvas_.right, wide),
                          Vector3Scale(canvas_.up, wide),
                          Fade(Color{0xA8, 0xBC, 0xFF, 0xFF}, 0.7f * left));
  }

  void DrawCut() const {
    constexpr float kDraws = 0.05f;
    constexpr float kLasts = 0.3f;
    if (since_ < -kDraws || since_ > kLasts) {
      return;
    }
    std::array<Vector3, 9> line;
    for (std::size_t i = 0; i < line.size(); ++i) {
      const float u = static_cast<float>(i) / 8.0f * 2.0f - 1.0f;
      line[i] = Along(Along(middle_, eyeward_, 1.05f * radius_), along_,
                      1.7f * radius_ * u);
    }
    PaintLine(canvas_, line,
              {.style = Strokes::Style::kSpark,
               .wide = 0.55f * (1.0f - Smooth(since_ / kLasts)),
               .color = Color{0xC8, 0xD4, 0xFF, 0xFF},
               .bright = 2.6f * m_.calm,
               .cover = 0.4f,
               .to = std::clamp((since_ + kDraws) / kDraws, 0.0f, 1.0f),
               .left = 1.0f - Smooth(since_ / kLasts)});
  }

  const Moment& m_;
  Canvas& canvas_;
  float radius_;
  Color pale_;
  Vector3 middle_;
  /// Height of the ground under it.
  float floor_ = 0.0f;
  /// Seconds since the cut, negative before it.
  float since_ = 0.0f;
  Vector3 eyeward_;
  Vector3 sun_;
  Vector3 along_;
  /// Normal of the cut.
  Vector3 cut_;
  std::vector<Spot> spots_;
};

}  // namespace

void DrawMoon(const Moment& m, Canvas& canvas) { Moon(m, canvas).Draw(); }

}  // namespace nanommo
