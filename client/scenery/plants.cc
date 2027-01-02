#include "client/scenery/plants.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"
#include "client/scenery/bark.h"
#include "client/scenery/shapes.h"
#include "common/content/scatter.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

Vector3 Out(float turn, float out, float up) {
  return {out * std::cos(turn), up, out * std::sin(turn)};
}

Color Mixed(uint32_t rgba, float shade) { return Shade(ColorOf(rgba), shade); }

Color Grey(float shade) { return Shade(WHITE, std::min(shade, 1.0f)); }

class Grower {
 public:
  Grower(uint32_t seed, float size, bool far)
      : seed_(seed), size_(size), far_(far) {}

  bool far() const { return far_; }
  float size() const { return size_; }

  float Between(float low, float high) {
    return std::lerp(low, high, Roll(seed_, next_++, 5));
  }

  void Add(Vector3 a, Vector3 b, Vector3 c, Color color, float marks = 0.0f) {
    const Vector3 normal = FaceNormal(a, b, c);
    for (const Vector3& at : {a, b, c}) {
      corners_.push_back(
          {.at = at, .marks = marks, .normal = normal, .color = color});
    }
  }

  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color,
           float marks = 0.0f) {
    Add(a, b, c, color, marks);
    Add(a, c, d, color, marks);
  }

  /// A leaf of a bush in two halves, `out` of which is up. It's lit by `round`,
  /// and darker toward the foot, which the leaves above it shade.
  void Leaf(Vector3 foot, Vector3 along, Vector3 out, float length,
            Vector3 round, Color color, float marks) {
    const Vector3 tip = Vector3Add(foot, Vector3Scale(along, length));
    const Vector3 waist = Vector3Lerp(foot, tip, 0.45f);
    const Vector3 side = Vector3Scale(
        Vector3Normalize(Vector3CrossProduct(along, out)), 0.31f * length);
    const auto corner = [&](Vector3 at, float shade) {
      corners_.push_back({.at = at,
                          .marks = marks + kLeaf,
                          .normal = round,
                          .color = ColorAlpha(color, shade)});
    };
    corner(foot, 0.68f);
    corner(Vector3Add(waist, side), 0.92f);
    corner(tip, 1.0f);
    corner(foot, 0.62f);
    corner(tip, 0.9f);
    corner(Vector3Subtract(waist, side), 0.84f);
  }

  /// The places of the last quad's corners on a limb, in the order of Add().
  void Grain(Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
    const std::array<Vector2, 6> placed = {a, b, c, a, c, d};
    for (std::size_t k = 0; k < placed.size(); ++k) {
      corners_[corners_.size() - placed.size() + k].grain = placed[k];
    }
  }

  /// A blade from a foot to a tip, wide at `middle` of the way.
  void Blade(Vector3 foot, Vector3 tip, float half, float middle, Color color,
             float marks = 0.0f) {
    const Vector3 along = Vector3Subtract(tip, foot);
    Vector3 side = Vector3CrossProduct(along, {0.0f, 1.0f, 0.0f});
    if (Vector3Length(side) < 1e-4f) {
      side = Out(Between(0.0f, kTurn), 1.0f, 0.0f);
    }
    side = Vector3Scale(Vector3Normalize(side), half);
    const Vector3 waist = Vector3Lerp(foot, tip, middle);
    if (far_ || middle <= 0.0f) {
      Add(Vector3Subtract(foot, side), Vector3Add(foot, side), tip, color,
          marks);
      return;
    }
    Add(foot, Vector3Add(waist, side), tip, color, marks);
    Add(foot, tip, Vector3Subtract(waist, side), Shade(color, 0.86f), marks);
  }

  void Stalk(Vector3 foot, Vector3 tip, float half, Color color) {
    Vector3 side = Vector3CrossProduct(Vector3Subtract(tip, foot),
                                       Out(Between(0.0f, kTurn), 1.0f, 0.0f));
    side = Vector3Scale(Vector3Normalize(side), half);
    Add(Vector3Subtract(foot, side), Vector3Add(foot, side), tip, color);
  }

  /// A stalk as wide at the top, with a quarter turn on the way up, which shows
  /// a face to all sides.
  void Stem(Vector3 foot, Vector3 tip, float half, Color color) {
    const Vector3 along = Vector3Subtract(tip, foot);
    const Vector3 low = Vector3Normalize(
        Vector3CrossProduct(along, Out(Between(0.0f, kTurn), 1.0f, 0.0f)));
    const Vector3 high = Vector3Normalize(Vector3CrossProduct(along, low));
    const Vector3 left = Vector3Subtract(foot, Vector3Scale(low, half));
    const Vector3 right = Vector3Add(foot, Vector3Scale(low, half));
    const Vector3 back = Vector3Subtract(tip, Vector3Scale(high, 0.8f * half));
    const Vector3 front = Vector3Add(tip, Vector3Scale(high, 0.8f * half));
    Add(left, right, front, color);
    Add(left, front, back, Shade(color, 0.85f));
  }

  /// Two cones base to base, of so many sides.
  void Bud(Vector3 at, float radius, float up, float down, int sides,
           Color color, float marks) {
    const float turn = Between(0.0f, kTurn);
    const Vector3 top = Vector3Add(at, {0.0f, up, 0.0f});
    const Vector3 bottom = Vector3Add(at, {0.0f, -down, 0.0f});
    for (int k = 0; k < sides; ++k) {
      const auto rim = [&](int i) {
        return Vector3Add(
            at, Out(turn + kTurn * static_cast<float>(i) / sides, radius, 0));
      };
      Add(rim(k), top, rim(k + 1), Shade(color, k % 2 == 0 ? 1.0f : 0.9f),
          marks);
      if (down > 0.0f) {
        Add(rim(k), rim(k + 1), bottom, Shade(color, 0.72f), marks);
      }
    }
  }

  /// A lump of twenty faces, flat underneath.
  void Lump(Vector3 at, Vector3 reach, Color color, float marks) {
    constexpr int kSides = 5;
    const float turn = Between(0.0f, kTurn);
    std::array<Vector3, kSides> low;
    std::array<Vector3, kSides> high;
    for (int k = 0; k < kSides; ++k) {
      const float around = kTurn * static_cast<float>(k) / kSides;
      const Vector3 a = Out(turn + around, Between(0.85f, 1.1f), -0.35f);
      const Vector3 b = Out(turn + around + kTurn / (2 * kSides),
                            Between(0.72f, 0.9f), Between(0.4f, 0.6f));
      low[k] = Vector3Add(at, Vector3Multiply(a, reach));
      high[k] = Vector3Add(at, Vector3Multiply(b, reach));
    }
    const Vector3 top = Vector3Add(at, {0.0f, reach.y, 0.0f});
    const Vector3 under = Vector3Add(at, {0.0f, -0.6f * reach.y, 0.0f});
    for (int k = 0; k < kSides; ++k) {
      const int next = (k + 1) % kSides;
      Add(low[k], high[k], low[next], Shade(color, Between(0.74f, 0.88f)),
          marks);
      Add(low[next], high[k], high[next], Shade(color, Between(0.8f, 0.94f)),
          marks);
      Add(high[k], top, high[next], Shade(color, Between(0.92f, 1.0f)), marks);
      if (!far_) {
        Add(low[k], low[next], under, Shade(color, 0.55f), marks);
      }
    }
  }

  std::vector<PlantCorner> Take() { return std::move(corners_); }

 private:
  uint32_t seed_;
  float size_;
  bool far_;
  int next_ = 0;
  std::vector<PlantCorner> corners_;
};

void GrowFlower(Grower& grower, const world::Flower& flower) {
  const auto stalks = static_cast<int>(flower.stalks());
  const Color stem = ColorOf(flower.stem());
  const float across = flower.across();
  const float spread = 0.3f * across * std::sqrt(static_cast<float>(stalks)) +
                       (stalks > 1 ? 0.12f : 0.0f);
  if (!grower.far()) {
    const int leaves = 2 + stalks;
    for (int k = 0; k < leaves; ++k) {
      const float turn = 2.4f * static_cast<float>(k) + grower.Between(0, 1);
      const Vector3 foot = Out(turn, 0.3f * spread, 0.0f);
      grower.Blade(foot,
                   Out(turn, spread + 0.25f * grower.size(),
                       grower.Between(0.18f, 0.42f) * grower.size()),
                   0.06f * grower.size() + 0.006f, 0.4f, Shade(stem, 0.9f));
    }
  }
  for (int k = 0; k < stalks; ++k) {
    const float turn = 2.4f * static_cast<float>(k) + grower.Between(0, 0.8f);
    const float out = stalks == 1
                          ? 0.0f
                          : spread * std::sqrt((static_cast<float>(k) + 0.5f) /
                                               static_cast<float>(stalks));
    const float tall = grower.size() * grower.Between(0.72f, 1.1f);
    const Vector3 foot = Out(turn, 0.45f * out, 0.0f);
    const Vector3 head = Out(turn, 1.2f * out, tall);
    grower.Stem(foot, head, grower.far() ? 0.02f : 0.015f, Shade(stem, 0.62f));
    if (!grower.far() && k % 2 == 0) {
      const Vector3 from = Vector3Lerp(foot, head, grower.Between(0.3f, 0.5f));
      grower.Blade(
          from, Vector3Add(from, Out(turn + 1.9f, 0.3f * tall, 0.16f * tall)),
          0.03f * tall, 0.45f, Shade(stem, 0.72f));
    }
    const float shade = grower.Between(0.84f, 1.0f);
    switch (flower.head()) {
      case world::Flower::SPIKE: {
        const float from = 0.42f * tall;
        if (grower.far()) {
          const Vector3 middle = Vector3Lerp(foot, head, 0.7f);
          grower.Bud(middle, 0.36f * across, 0.34f * tall, 0.22f * tall, 3,
                     Grey(shade), kTinted + kGlowing);
          break;
        }
        const auto rings = static_cast<int>(std::max(flower.petals(), 1u));
        for (int ring = 0; ring < rings; ++ring) {
          const float up =
              (static_cast<float>(ring) + 0.5f) / static_cast<float>(rings);
          const Vector3 at =
              Vector3Lerp(foot, head, (from + (tall - from) * up) / tall);
          const float wide = 0.5f * across * (1.0f - 0.68f * up);
          const float high = 0.62f * (tall - from) / static_cast<float>(rings);
          grower.Bud(at, wide, high, 0.6f * high, 4,
                     Grey(shade * (0.8f + 0.2f * up)), kTinted + kGlowing);
        }
        break;
      }
      case world::Flower::TUFT:
        grower.Bud(head, 0.5f * across, 0.55f * across, 0.4f * across,
                   grower.far() ? 3 : 5, Grey(shade), kTinted + kGlowing);
        break;
      default: {
        const auto petals =
            static_cast<int>(grower.far() ? 3 : std::max(flower.petals(), 3u));
        // Each looks a different way, mostly up.
        const Vector3 up = Vector3Normalize(
            Out(grower.Between(0, kTurn), grower.Between(0.1f, 0.55f), 1.0f));
        const Vector3 right =
            Vector3Normalize(Vector3CrossProduct(up, {0.3f, 0.1f, 1.0f}));
        const Vector3 ahead = Vector3CrossProduct(right, up);
        const auto rim = [&](float around, float away, float high) {
          const Vector3 flat =
              Vector3Add(Vector3Scale(right, away * std::cos(around)),
                         Vector3Scale(ahead, away * std::sin(around)));
          return Vector3Add(Vector3Add(head, flat), Vector3Scale(up, high));
        };
        const float reach = 0.5f * across;
        if (!grower.far()) {
          grower.Bud(head, 0.4f * reach, 0.12f * reach, 0.6f * reach, 3,
                     Shade(stem, 0.7f), 0.0f);
        }
        // A few petals make a cup, and many lie open.
        const float cup = flower.petals() <= 5 ? 0.72f : 0.28f;
        for (int p = 0; p < petals; ++p) {
          const float around = kTurn * static_cast<float>(p) / petals;
          const float half = 0.62f * kTurn / petals;
          const Color color = Grey(shade * (p % 2 == 0 ? 1.0f : 0.76f));
          if (grower.far()) {
            grower.Add(
                rim(around, 1.15f * reach, 0.8f * cup * reach),
                rim(around + kTurn / petals, 1.15f * reach, 0.8f * cup * reach),
                rim(0.0f, 0.0f, 0.0f), color, kTinted + kGlowing);
            continue;
          }
          const Vector3 root = rim(around, 0.0f, 0.0f);
          const Vector3 left =
              rim(around - half, 0.72f * reach, 0.8f * cup * reach);
          const Vector3 tip = rim(around, 1.05f * reach, cup * reach);
          const Vector3 last =
              rim(around + half, 0.72f * reach, 0.8f * cup * reach);
          grower.Add(root, left, tip, color, kTinted + kGlowing);
          grower.Add(root, tip, last, Shade(color, 0.93f), kTinted + kGlowing);
        }
        if (!grower.far()) {
          const Vector3 top = rim(0.0f, 0.0f, 0.42f * reach);
          for (int k = 0; k < 4; ++k) {
            const float around = kTurn * static_cast<float>(k) / 4.0f;
            grower.Add(rim(around, 0.3f * reach, 0.12f * reach), top,
                       rim(around + kTurn / 4.0f, 0.3f * reach, 0.12f * reach),
                       Mixed(flower.heart(), k % 2 == 0 ? 1.0f : 0.85f));
          }
        }
      }
    }
  }
}

void GrowFern(Grower& grower, const world::Fern& fern) {
  const auto fronds = static_cast<int>(fern.fronds());
  const float size = grower.size();
  const float start = grower.Between(0.0f, kTurn);
  for (int k = 0; k < fronds; ++k) {
    const float turn =
        start + kTurn *
                    (static_cast<float>(k) + grower.Between(-0.25f, 0.25f)) /
                    static_cast<float>(fronds);
    const float reach = size * grower.Between(1.0f, 1.45f);
    const float high = size * grower.Between(0.75f, 1.0f);
    const auto rib = [&](float t) {
      return Out(turn, reach * t, high * 1.9f * t * (1.0f - 0.62f * t));
    };
    const Vector3 across = Out(turn + kTurn / 4.0f, 1.0f, 0.0f);
    const Color color = Mixed(fern.color(), grower.Between(0.82f, 1.1f));
    if (grower.far()) {
      const Vector3 half = Vector3Scale(across, 0.17f * size);
      grower.Add(rib(0.0f), Vector3Add(rib(0.5f), half), rib(1.0f), color);
      grower.Add(rib(0.0f), rib(1.0f), Vector3Subtract(rib(0.5f), half),
                 Shade(color, 0.84f));
      continue;
    }
    // Pairs of leaflets, which get shorter to the tip.
    constexpr int kPairs = 5;
    for (int p = 0; p < kPairs; ++p) {
      const float t = 0.14f + 0.8f * static_cast<float>(p) / kPairs;
      const Vector3 from = rib(t);
      const Vector3 to = rib(t + 0.2f);
      const float wide = 0.27f * size * (1.0f - 0.75f * t);
      const Vector3 ahead = Vector3Subtract(rib(t + 0.24f), from);
      for (const float side : {-1.0f, 1.0f}) {
        const Vector3 tip =
            Vector3Add(Vector3Add(from, ahead),
                       Vector3Add(Vector3Scale(across, side * wide),
                                  {0.0f, -0.25f * wide, 0.0f}));
        grower.Add(from, to, tip,
                   Shade(color, (side > 0.0f ? 1.0f : 0.86f) *
                                    (p % 2 == 0 ? 1.0f : 0.94f)));
      }
    }
    grower.Blade(rib(0.0f), rib(0.3f), 0.012f, 0.0f, Shade(color, 0.7f));
  }
}

void GrowReeds(Grower& grower, const world::Reeds& reeds) {
  const auto blades = static_cast<int>(reeds.blades());
  const float size = grower.size();
  const float spread = 0.09f * std::sqrt(static_cast<float>(blades)) + 0.05f;
  for (int k = 0; k < blades; ++k) {
    if (grower.far() && k % 2 == 1) {
      continue;
    }
    const float turn = 2.4f * static_cast<float>(k);
    const float out =
        spread * std::sqrt((static_cast<float>(k) + 0.5f) / blades);
    const Vector3 foot = Out(turn, out, 0.0f);
    const float tall = size * grower.Between(0.6f, 1.05f);
    const Color color = Mixed(reeds.color(), grower.Between(0.78f, 1.12f));
    const bool headed = reeds.heads() != 0 && k % 3 == 0;
    if (!headed) {
      const Vector3 tip =
          Vector3Add(foot, Out(turn + grower.Between(-0.6f, 0.6f),
                               grower.Between(0.08f, 0.34f) * size, tall));
      grower.Blade(foot, tip, grower.far() ? 0.035f : 0.026f, 0.45f, color);
      continue;
    }
    const Vector3 top = Vector3Add(foot, Out(turn, 0.05f * size, tall));
    grower.Stalk(foot, top, 0.014f, color);
    const Vector3 low = Vector3Lerp(foot, top, 0.74f);
    const Color head = Mixed(reeds.heads(), grower.Between(0.85f, 1.1f));
    const float wide = 0.03f;
    const float high = 0.2f * tall;
    constexpr int kSides = 5;
    for (int side = 0; side < (grower.far() ? 2 : kSides); ++side) {
      const float at = kTurn * static_cast<float>(side) / kSides;
      const float next = at + kTurn / kSides;
      const Vector3 up{0.0f, high, 0.0f};
      const Vector3 a = Vector3Add(low, Out(at, wide, 0.0f));
      const Vector3 b = Vector3Add(low, Out(next, wide, 0.0f));
      grower.Add(a, b, Vector3Add(b, up), Vector3Add(a, up),
                 Shade(head, side % 2 == 0 ? 1.0f : 0.84f));
    }
  }
}

void GrowThorns(Grower& grower, const world::Bush& bush) {
  const float size = grower.size();
  const int stems = grower.far() ? 5 : 9;
  const auto twig = [&](Vector3 from, float turn, float reach, float high,
                        float half) {
    const Vector3 to = Vector3Add(from, Out(turn, reach, high));
    const Color color = Grey(grower.Between(0.72f, 1.0f));
    const Vector3 side = Out(turn + 0.25f * kTurn, half, 0.0f);
    grower.Add(Vector3Subtract(from, side), Vector3Add(from, side), to, color,
               kTinted);
    if (!grower.far()) {
      grower.Add(Vector3Add(from, {0.0f, half, 0.0f}), to,
                 Vector3Add(from, {0.0f, -half, 0.0f}), Shade(color, 0.8f),
                 kTinted);
    }
    return to;
  };
  const auto berry = [&](Vector3 at) {
    if (bush.berries() != 0) {
      grower.Bud(at, grower.far() ? 0.05f : 0.036f, 0.05f, 0.036f, 3,
                 Mixed(bush.berries(), grower.Between(0.8f, 1.1f)), kGlowing);
    }
  };
  for (int k = 0; k < stems; ++k) {
    const float turn = 2.4f * static_cast<float>(k) + grower.Between(0, 0.8f);
    const float out = grower.Between(0.25f, 0.85f);
    const Vector3 elbow =
        twig(Out(turn, 0.05f * size, 0.0f), turn, 0.45f * size * out,
             size * grower.Between(0.4f, 0.62f), 0.032f * size + 0.006f);
    const Vector3 low = Vector3Subtract(
        elbow, Vector3Scale(Vector3Normalize(elbow), 0.06f * size));
    for (const float way : {-0.7f, 0.5f}) {
      const Vector3 tip =
          twig(low, turn + way + grower.Between(-0.4f, 0.4f),
               size * grower.Between(0.2f, 0.45f),
               size * grower.Between(0.18f, 0.42f), 0.018f * size + 0.004f);
      if (way < 0.0f || k % 2 == 0) {
        berry(tip);
      }
    }
  }
}

/// A part of a bush, as an ellipsoid.
struct Mound {
  Vector3 at{};
  Vector3 reach{};

  /// 1 on the surface, for a place in the bush.
  float Out(Vector3 place) const {
    return Vector3Length(Vector3Divide(Vector3Subtract(place, at), reach));
  }
};

// Leaves lie over each other as shingles do, from the top of a mound down, as
// foliage.vert lays those of a tree.
void AddLeavesOf(Grower& grower, std::span<const Mound> mounds,
                 const Mound& mound, const world::Bush& bush) {
  constexpr float kGolden = 2.399963f;
  const float length = (grower.far() ? 0.5f : 0.3f) * grower.size();
  const int leaves =
      static_cast<int>((grower.far() ? 10.0f : 26.0f) * mound.reach.x *
                       mound.reach.x / (length * length));
  for (int k = 0; k < leaves; ++k) {
    const float up =
        std::lerp(1.0f, -0.4f, (static_cast<float>(k) + 0.5f) / leaves);
    const Vector3 out =
        Out(kGolden * static_cast<float>(k), std::sqrt(1.0f - up * up), up);
    const Vector3 foot =
        Vector3Add(mound.at, Vector3Scale(Vector3Multiply(out, mound.reach),
                                          grower.Between(0.86f, 1.0f)));
    const float spin = grower.Between(-0.9f, 0.9f);
    const float lifted = grower.Between(0.3f, 0.8f);
    const Vector3 stirred{grower.Between(-0.3f, 0.3f),
                          grower.Between(-0.3f, 0.3f),
                          grower.Between(-0.3f, 0.3f)};
    const float shade = grower.Between(0.9f, 1.0f);
    const float size = length * grower.Between(0.75f, 1.25f);
    const bool blooms = grower.Between(0.0f, 1.0f) < bush.bloom();
    if (std::ranges::any_of(mounds, [&](const Mound& other) {
          return &other != &mound && other.Out(foot) < 0.85f;
        })) {
      continue;
    }
    const Vector3 level =
        Vector3Normalize(Vector3CrossProduct(out, {0.03f, 1.0f, 0.05f}));
    const Vector3 down = Vector3CrossProduct(out, level);
    const Vector3 fall = Vector3Add(Vector3Scale(down, std::cos(spin)),
                                    Vector3Scale(level, std::sin(spin)));
    // Round the mound and the bush, with dice for how much light it catches.
    const Vector3 round = Vector3Normalize(
        Vector3Add(Vector3Add(out, stirred),
                   Vector3Normalize(Vector3Subtract(foot, mounds.front().at))));
    const Vector3 along =
        Vector3Normalize(Vector3Add(fall, Vector3Scale(out, lifted)));
    grower.Leaf(foot, along, out, size, round, Grey(shade), kTinted);
    if (blooms) {
      grower.Leaf(Vector3Add(foot, Vector3Scale(along, 0.5f * size)),
                  Vector3Normalize(Vector3Add(fall, Vector3Scale(out, 1.5f))),
                  out, 0.6f * size, round, Mixed(bush.berries(), shade), 0.0f);
    }
  }
}

void GrowBush(Grower& grower, const world::Bush& bush) {
  if (bush.bare()) {
    GrowThorns(grower, bush);
    return;
  }
  const float size = grower.size();
  const int lumps = grower.far() ? 2 : 4;
  std::vector<Mound> grown;
  for (int k = 0; k < lumps; ++k) {
    const float share = k == 0 ? 1.0f : grower.Between(0.5f, 0.76f);
    const Vector3 reach{0.62f * size * share, 0.5f * size * share,
                        0.62f * size * share};
    const float turn = 2.1f * static_cast<float>(k) + grower.Between(0, 1);
    const Vector3 at = k == 0 ? Vector3{0.0f, 0.5f * size, 0.0f}
                              : Out(turn, 0.52f * size, 0.72f * reach.y);
    // What shows between the leaves lies in their shade.
    grower.Lump(at, Vector3Scale(reach, 0.8f), ColorAlpha(WHITE, 0.55f),
                kTinted + kLeaf);
    grown.push_back({.at = at, .reach = reach});
  }
  for (const Mound& mound : grown) {
    AddLeavesOf(grower, grown, mound, bush);
  }
  if (bush.berries() == 0) {
    return;
  }
  const int berries = grower.far() ? 9 : 22;
  const int sides = grower.far() ? 3 : 5;
  const float big = (grower.far() ? 0.075f : 0.042f) * size;
  for (int k = 0; k < berries; ++k) {
    const Mound& mound = grown[k % grown.size()];
    const float up = grower.Between(-0.1f, 0.9f);
    const Vector3 out =
        Out(grower.Between(0.0f, kTurn), std::sqrt(1.0f - up * up), up);
    const Vector3 on = Vector3Add(
        mound.at, Vector3Scale(Vector3Multiply(out, mound.reach), 1.12f));
    grower.Bud(on, big, 0.85f * big, grower.far() ? 0.0f : 0.85f * big, sides,
               Mixed(bush.berries(), grower.Between(0.85f, 1.1f)), kGlowing);
  }
}

void GrowMushrooms(Grower& grower, const world::Mushrooms& mushrooms) {
  const auto count = static_cast<int>(mushrooms.count());
  const float size = grower.size();
  for (int k = 0; k < count; ++k) {
    const float share = k == 0 ? 1.0f : grower.Between(0.4f, 0.8f);
    const float tall = size * share;
    const Vector3 foot =
        k == 0 ? Vector3{}
               : Out(2.4f * static_cast<float>(k),
                     0.55f * size * std::sqrt(static_cast<float>(k)), 0.0f);
    const Vector3 under = Vector3Add(
        foot, Out(grower.Between(0.0f, kTurn), 0.12f * tall, 0.62f * tall));
    const float cap = 0.46f * tall;
    const int sides = grower.far() ? 4 : 7;
    const Color stem = Mixed(mushrooms.stem(), grower.Between(0.9f, 1.05f));
    for (int side = 0; side < (grower.far() ? 2 : 4); ++side) {
      const float at = kTurn * static_cast<float>(side) / 4.0f;
      const auto ring = [&](Vector3 middle, float radius, float around) {
        return Vector3Add(middle, Out(around, radius, 0.0f));
      };
      grower.Add(ring(foot, 0.13f * tall, at),
                 ring(foot, 0.13f * tall, at + kTurn / 4.0f),
                 ring(under, 0.08f * tall, at + kTurn / 4.0f),
                 ring(under, 0.08f * tall, at),
                 Shade(stem, side % 2 == 0 ? 1.0f : 0.82f));
    }
    const Vector3 top = Vector3Add(under, {0.0f, 0.42f * tall, 0.0f});
    for (int side = 0; side < sides; ++side) {
      const float at = kTurn * static_cast<float>(side) / sides;
      const float next = at + kTurn / sides;
      const Vector3 a = Vector3Add(under, Out(at, cap, 0.0f));
      const Vector3 b = Vector3Add(under, Out(next, cap, 0.0f));
      const Vector3 c = Vector3Add(under, Out(next, 0.66f * cap, 0.27f * tall));
      const Vector3 d = Vector3Add(under, Out(at, 0.66f * cap, 0.27f * tall));
      const Color color = Grey(side % 2 == 0 ? 1.0f : 0.88f);
      if (grower.far()) {
        grower.Add(a, b, top, color, kTinted + kGlowing);
        continue;
      }
      grower.Add(a, b, c, d, Shade(color, 0.92f), kTinted + kGlowing);
      grower.Add(d, c, top, color, kTinted + kGlowing);
      grower.Add(a, Vector3Add(under, {0.0f, 0.05f * tall, 0.0f}), b,
                 Shade(stem, 0.7f), kGlowing);
      if (mushrooms.spots() != 0 && side % 2 == 0) {
        const Vector3 on =
            Vector3Lerp(Vector3Lerp(a, b, 0.5f), Vector3Lerp(d, c, 0.5f), 0.6f);
        const Vector3 off = Out(at + kTurn / (2.0f * sides), 0.012f, 0.014f);
        const float dot = 0.11f * tall;
        const Vector3 right =
            Vector3Scale(Vector3Normalize(Vector3Subtract(b, a)), dot);
        const Vector3 up =
            Vector3Scale(Vector3Normalize(Vector3Subtract(d, a)), dot);
        const Vector3 at_spot = Vector3Add(on, off);
        grower.Add(Vector3Subtract(at_spot, right),
                   Vector3Subtract(at_spot, up), Vector3Add(at_spot, right),
                   Vector3Add(at_spot, up), ColorOf(mushrooms.spots()),
                   kGlowing);
      }
    }
  }
}

// The end of a log. The bark shows as an edge round the wood, whose rings lie
// round a heart beside the middle. A burnt one glows.
void AddEnd(Grower& grower, std::span<const Vector3> rim, Vector3 middle,
            Vector3 right, Vector3 up, const world::Log& log, bool burnt) {
  constexpr float kBark = 0.11f;
  const auto toward = static_cast<std::size_t>(
      grower.Between(0.0f, static_cast<float>(rim.size()) - 0.01f));
  const Vector3 heart =
      Vector3Lerp(middle, rim[toward], grower.Between(0.05f, 0.25f));
  const float turn = grower.Between(0.0f, kTurn);
  const auto at = [&](std::size_t k) { return rim[k % rim.size()]; };
  const auto inner = [&](std::size_t k) {
    return Vector3Lerp(at(k), heart, kBark);
  };
  const auto grain = [&](Vector3 corner) {
    const Vector3 off = Vector3Subtract(corner, heart);
    return SawnGrain(Vector2Rotate(
        {Vector3DotProduct(off, right), Vector3DotProduct(off, up)}, turn));
  };
  for (std::size_t k = 0; k < rim.size(); ++k) {
    grower.Add(at(k), at(k + 1), inner(k + 1), inner(k),
               Mixed(log.bark(), 0.72f));
  }
  const Color wood = Mixed(log.wood(), grower.Between(0.82f, 0.96f));
  for (std::size_t k = 0; k < rim.size(); k += 2) {
    grower.Add(heart, inner(k), inner(k + 1), inner(k + 2), wood,
               burnt ? kGlowing : 0.0f);
    grower.Grain(grain(heart), grain(inner(k)), grain(inner(k + 1)),
                 grain(inner(k + 2)));
  }
}

void GrowLog(Grower& grower, const world::Log& log, bool burnt) {
  // Even, for AddEnd().
  constexpr int kSides = 10;
  const float size = grower.size();
  const bool standing = log.standing();
  const int rings = standing ? 3 : 7;
  const float thick = standing ? std::clamp(0.62f * size, 0.16f, 0.34f)
                               : std::clamp(0.085f * size, 0.15f, 0.27f);
  // Finer than on a trunk.
  const int grooves = GroovesOf(1.6f * thick);
  const auto wide = [&](float along) {
    const float foot = 1.0f - along;
    return thick * (standing
                        ? 1.0f + 0.75f * foot * foot
                        : 0.8f + 0.2f * foot + 0.45f * std::pow(foot, 6.0f));
  };
  // From the foot up, or from end to end.
  const auto place = [&](float along, float around, float out) {
    if (standing) {
      return Out(around, out, size * along);
    }
    const float bow = 0.07f * size * std::sin(0.5f * kTurn * along);
    return Vector3{size * (along - 0.5f),
                   0.78f * thick + out * std::sin(around),
                   bow + out * std::cos(around)};
  };
  // By ring and side, of the radius, of the length of a ring and of the moss.
  std::array<std::array<float, kSides>, 8> bumps;
  std::array<std::array<float, kSides>, 8> shifts;
  std::array<std::array<float, kSides>, 8> patches;
  // Of the length, by end and side. A burnt log ends in jags, and a sawn one in
  // a plane that leans a little.
  std::array<std::array<float, kSides>, 2> ends;
  for (int ring = 0; ring <= rings; ++ring) {
    for (int side = 0; side < kSides; ++side) {
      bumps[ring][side] = grower.Between(0.9f, 1.08f);
      shifts[ring][side] = grower.Between(-0.4f, 0.4f);
      patches[ring][side] = grower.Between(-0.45f, 0.35f);
    }
  }
  // The foot of a stump is flat on the ground.
  ends[0].fill(0.0f);
  for (std::size_t end = standing ? 1 : 0; end < ends.size(); ++end) {
    const Vector2 lean{grower.Between(-0.16f, 0.16f),
                       grower.Between(-0.16f, 0.16f)};
    const float out = wide(static_cast<float>(end)) / size;
    for (int side = 0; side < kSides; ++side) {
      const float around = kTurn * static_cast<float>(side) / kSides;
      ends[end][side] =
          burnt ? grower.Between(standing ? -0.22f : -0.05f,
                                 standing ? 0.12f : 0.03f)
                : out * bumps[end == 0 ? 0 : rings][side] *
                      (lean.x * std::cos(around) + lean.y * std::sin(around));
    }
  }
  const auto along = [&](int ring, int side) {
    const bool within = ring > 0 && ring < rings;
    return (static_cast<float>(ring) +
            (within ? shifts[ring][side % kSides] : 0.0f)) /
               static_cast<float>(rings) +
           (within ? 0.0f : ends[ring == 0 ? 0 : 1][side % kSides]);
  };
  const auto corner = [&](int ring, int side) {
    const float up = static_cast<float>(ring) / static_cast<float>(rings);
    return place(along(ring, side), kTurn * static_cast<float>(side) / kSides,
                 wide(up) * bumps[ring][side % kSides]);
  };
  for (int side = 0; side < kSides; ++side) {
    const float middle = kTurn * (static_cast<float>(side) + 0.5f) / kSides;
    for (int ring = 0; ring < rings; ++ring) {
      const float facing =
          standing ? static_cast<float>(ring + 1) / static_cast<float>(rings)
                   : std::sin(middle);
      // Thickest on top, and gone from the flanks in tatters.
      const float moss =
          log.moss() != 0
              ? std::clamp(1.5f * (facing - 0.45f) + patches[ring][side], 0.0f,
                           1.0f)
              : 0.0f;
      const float shade = grower.Between(0.78f, 1.08f);
      const Color color =
          ColorLerp(Mixed(log.bark(), shade), Mixed(log.moss(), shade), moss);
      grower.Add(corner(ring, side), corner(ring, side + 1),
                 corner(ring + 1, side + 1), corner(ring + 1, side), color);
      const auto grain = [&](int nth, float at) {
        return BarkGrain(Rind::kGrooved,
                         static_cast<float>(grooves * nth) / kSides, size * at);
      };
      grower.Grain(grain(side, along(ring, side)),
                   grain(side + 1, along(ring, side + 1)),
                   grain(side + 1, along(ring + 1, side + 1)),
                   grain(side, along(ring + 1, side)));
    }
  }
  const auto add_end = [&](int ring, Vector3 middle) {
    std::array<Vector3, kSides> rim;
    for (int side = 0; side < kSides; ++side) {
      rim[side] = corner(ring, side);
    }
    const Vector3 up{0.0f, standing ? 0.0f : 1.0f, standing ? 1.0f : 0.0f};
    const Vector3 right{standing ? 1.0f : 0.0f, 0.0f, standing ? 0.0f : 1.0f};
    AddEnd(grower, rim, middle, right, up, log, burnt);
  };
  add_end(rings, place(standing && burnt ? 0.8f : 1.0f, 0.0f, 0.0f));
  if (!standing) {
    add_end(0, place(0.0f, 0.0f, 0.0f));
  }
  if (standing) {
    const int roots = 4;
    for (int k = 0; k < roots; ++k) {
      const float turn =
          kTurn * (static_cast<float>(k) + grower.Between(-0.2f, 0.2f)) / roots;
      const Vector3 top = Out(turn, 1.1f * thick, 0.3f * size);
      const Vector3 end = Out(turn, 2.7f * thick, -0.02f);
      grower.Add(top, Out(turn - 0.45f, 1.5f * thick, 0.0f), end,
                 Mixed(log.bark(), 0.8f));
      grower.Add(top, end, Out(turn + 0.45f, 1.5f * thick, 0.0f),
                 Mixed(log.bark(), 0.95f));
    }
    return;
  }
  // A broken bough, and what's left of another.
  for (const float share : {0.3f, 0.68f}) {
    const float up = grower.Between(0.5f, 1.2f);
    const Vector3 foot = place(share, up, 0.8f * thick);
    const Vector3 tip =
        Vector3Add(foot, Vector3Scale({0.35f, std::sin(up), std::cos(up)},
                                      grower.Between(0.8f, 1.7f) * thick));
    for (int side = 0; side < 3; ++side) {
      const auto ring = [&](int k) {
        const float around = kTurn * static_cast<float>(k) / 3.0f;
        return Vector3Add(foot, {0.42f * thick * std::cos(around), 0.0f,
                                 0.42f * thick * std::sin(around)});
      };
      grower.Add(ring(side), ring(side + 1), tip,
                 Mixed(log.bark(), side == 0 ? 1.0f : 0.8f));
    }
  }
}

void GrowCrystals(Grower& grower, const world::Crystals& crystals) {
  constexpr int kSides = 5;
  const auto count = static_cast<int>(crystals.count());
  const float size = grower.size();
  for (int k = 0; k < count; ++k) {
    if (grower.far() && k > 2) {
      break;
    }
    const float share = k == 0 ? 1.0f : grower.Between(0.35f, 0.75f);
    const float tall = size * share;
    const float thick = tall * grower.Between(0.11f, 0.17f);
    const float turn = 2.4f * static_cast<float>(k) + grower.Between(0, 0.7f);
    const float leans =
        k == 0 ? grower.Between(0.0f, 0.15f) : grower.Between(0.25f, 0.6f);
    const Vector3 foot = Out(turn, k == 0 ? 0.0f : 0.2f * size, -0.2f * size);
    const Vector3 way = Vector3Normalize(Out(turn, leans, 1.0f));
    const Vector3 right =
        Vector3Normalize(Vector3CrossProduct(way, Out(turn, 1.0f, 0.0f)));
    const Vector3 ahead = Vector3CrossProduct(right, way);
    const float shoulder = grower.Between(0.66f, 0.8f);
    const auto ring = [&](float along, float out, int side) {
      const float around = kTurn * static_cast<float>(side) / kSides;
      return Vector3Add(
          Vector3Add(foot, Vector3Scale(way, along)),
          Vector3Add(Vector3Scale(right, out * std::cos(around)),
                     Vector3Scale(ahead, out * std::sin(around))));
    };
    const Vector3 tip = Vector3Add(foot, Vector3Scale(way, tall));
    for (int side = 0; side < kSides; ++side) {
      const Color color = Grey(grower.Between(0.55f, 0.9f));
      grower.Add(ring(0.0f, 0.75f * thick, side),
                 ring(0.0f, 0.75f * thick, side + 1),
                 ring(shoulder * tall, thick, side + 1),
                 ring(shoulder * tall, thick, side), color, kTinted);
      grower.Add(ring(shoulder * tall, thick, side),
                 ring(shoulder * tall, thick, side + 1), tip,
                 Grey(grower.Between(0.85f, 1.0f)), kTinted + kGlowing);
    }
  }
}

void GrowLitter(Grower& grower, const world::Litter& litter) {
  const auto count = static_cast<int>(litter.count()) / (grower.far() ? 2 : 1);
  const float size = grower.size() * (grower.far() ? 1.35f : 1.0f);
  for (int k = 0; k < count; ++k) {
    const float turn = 2.4f * static_cast<float>(k);
    const float out =
        0.5f * litter.across() *
        std::sqrt((static_cast<float>(k) + grower.Between(0.0f, 1.0f)) /
                  static_cast<float>(count));
    const Vector3 at = Out(turn, out, grower.Between(0.02f, 0.05f));
    const float facing = grower.Between(0.0f, kTurn);
    const float half = 0.5f * size * grower.Between(0.7f, 1.2f);
    const Color color = Mixed(litter.colors(k % litter.colors_size()),
                              grower.Between(0.8f, 1.12f));
    const Vector3 tip = Vector3Add(at, Out(facing, half, 0.0f));
    const Vector3 stem = Vector3Add(at, Out(facing, -half, 0.0f));
    const float curl = grower.Between(0.0f, 0.3f) * half;
    grower.Add(stem,
               Vector3Add(at, Out(facing + 0.25f * kTurn, 0.5f * half, curl)),
               tip, color, kGlowing);
    if (!grower.far()) {
      grower.Add(stem, tip,
                 Vector3Add(at, Out(facing - 0.25f * kTurn, 0.5f * half, curl)),
                 Shade(color, 0.88f), kGlowing);
    }
  }
}

void GrowCandles(Grower& grower, const world::Candles& candles) {
  const auto count = static_cast<int>(candles.count());
  const float size = grower.size();
  for (int k = 0; k < count; ++k) {
    const float tall = size * (k == 0 ? 1.0f : grower.Between(0.3f, 0.85f));
    const float wide = grower.Between(0.035f, 0.055f);
    const Vector3 foot =
        k == 0 ? Vector3{}
               : Out(2.4f * static_cast<float>(k),
                     0.11f * std::sqrt(static_cast<float>(k)) + 0.02f, 0.0f);
    const Vector3 up{0.0f, tall, 0.0f};
    const int sides = grower.far() ? 3 : 5;
    for (int side = 0; side < sides; ++side) {
      const Vector3 a = Out(kTurn * static_cast<float>(side) / sides, 1.0f, 0);
      const Vector3 b =
          Out(kTurn * static_cast<float>(side + 1) / sides, 1.0f, 0);
      const Vector3 low_a = Vector3Add(foot, Vector3Scale(a, 1.5f * wide));
      const Vector3 low_b = Vector3Add(foot, Vector3Scale(b, 1.5f * wide));
      const Vector3 high_a =
          Vector3Add(Vector3Add(foot, up), Vector3Scale(a, wide));
      const Vector3 high_b =
          Vector3Add(Vector3Add(foot, up), Vector3Scale(b, wide));
      const Color wax = Mixed(candles.wax(), side % 2 == 0 ? 1.0f : 0.84f);
      grower.Add(low_a, low_b, high_b, high_a, wax);
      grower.Add(high_a, high_b, Vector3Add(foot, {0.0f, tall - 0.01f, 0.0f}),
                 Shade(wax, 1.15f));
    }
    grower.Bud(Vector3Add(foot, {0.0f, tall + 0.035f, 0.0f}),
               grower.far() ? 0.035f : 0.022f, 0.075f, 0.03f, 3,
               ColorOf(candles.flame()), kGlowing);
  }
}

void GrowBones(Grower& grower, const world::Bones& bones) {
  const float size = grower.size();
  const auto shade = [&] {
    return Mixed(bones.color(), grower.Between(0.84f, 1.06f));
  };
  grower.Lump({0.0f, 0.3f * size, 0.0f},
              {0.3f * size, 0.28f * size, 0.24f * size}, shade(), 0.0f);
  grower.Lump({0.24f * size, 0.16f * size, 0.0f},
              {0.17f * size, 0.13f * size, 0.15f * size}, shade(), 0.0f);
  if (!grower.far()) {
    for (const float side : {-1.0f, 1.0f}) {
      grower.Bud({0.265f * size, 0.34f * size, side * 0.1f * size},
                 0.065f * size, 0.05f * size, 0.05f * size, 4,
                 Color{24, 20, 22, 255}, kGlowing);
    }
  }
  const int ribs = grower.far() ? 2 : 4;
  for (int k = 0; k < ribs; ++k) {
    const float along = -0.5f * size - 0.24f * size * static_cast<float>(k);
    const float tall = size * (0.52f - 0.07f * static_cast<float>(k));
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 foot{along, -0.02f, side * 0.34f * size};
      const Vector3 bow{along - 0.04f * size, 0.75f * tall, side * 0.4f * size};
      const Vector3 top{along - 0.02f * size, tall, side * 0.08f * size};
      grower.Blade(foot, bow, 0.032f * size, 0.5f, shade());
      grower.Blade(top, bow, 0.03f * size, 0.5f, shade());
    }
  }
}

void GrowCrack(Grower& grower, const world::Crack& crack) {
  const float size = grower.size();
  constexpr float kLow = 0.03f;
  const Color rim = ColorOf(crack.rim());
  const Color fire = ColorOf(crack.color());
  const auto seam = [&](Vector3 from, float turn, float length, float half,
                        bool opens) {
    const int bends = grower.far() ? 3 : 7;
    std::vector<Vector3> line{from};
    float way = turn;
    for (int k = 0; k < bends; ++k) {
      way = turn + 0.6f * (way - turn) + grower.Between(-0.75f, 0.75f);
      line.push_back(Vector3Add(
          line.back(),
          Out(way,
              length / static_cast<float>(bends) * grower.Between(0.7f, 1.3f),
              0.0f)));
    }
    for (const bool lit : {false, true}) {
      Vector3 left = from;
      Vector3 right = from;
      for (int k = 1; k <= bends; ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(bends);
        const float swell = opens ? std::sin(0.5f * kTurn * t) : 1.0f - t;
        const float wide =
            k == bends
                ? 0.0f
                : half * std::max(swell, 0.15f) * grower.Between(0.6f, 1.25f) +
                      (lit ? 0.0f : grower.Between(0.05f, 0.13f));
        const Vector3 along = Vector3Subtract(line[k], line[k - 1]);
        const Vector3 side =
            Vector3Scale(Vector3Normalize({-along.z, 0.0f, along.x}), wide);
        const Vector3 up{0.0f, lit ? 0.014f : 0.0f, 0.0f};
        const Vector3 next_left = Vector3Add(Vector3Add(line[k], side), up);
        const Vector3 next_right =
            Vector3Add(Vector3Subtract(line[k], side), up);
        grower.Add(left, next_left, next_right, right, lit ? fire : rim,
                   lit ? kGlowing : 0.0f);
        left = next_left;
        right = next_right;
      }
    }
    return line[bends / 2];
  };
  const float half = 0.022f + 0.013f * size;
  const Vector3 fork = seam({-0.5f * size, kLow, 0.0f}, 0.0f, size, half, true);
  if (!grower.far()) {
    seam(fork, grower.Between(0.7f, 1.4f), 0.4f * size, 0.6f * half, false);
    seam(fork, grower.Between(-2.2f, -0.9f), 0.3f * size, 0.5f * half, false);
  }
}

}  // namespace

std::vector<PlantCorner> GrowPlant(const world::Plant& plant, uint32_t seed,
                                   bool far) {
  Grower grower(seed, UsualSize(plant), far);
  switch (plant.shape_case()) {
    case world::Plant::kFlower:
      GrowFlower(grower, plant.flower());
      break;
    case world::Plant::kFern:
      GrowFern(grower, plant.fern());
      break;
    case world::Plant::kReeds:
      GrowReeds(grower, plant.reeds());
      break;
    case world::Plant::kBush:
      GrowBush(grower, plant.bush());
      break;
    case world::Plant::kMushrooms:
      GrowMushrooms(grower, plant.mushrooms());
      break;
    case world::Plant::kLog:
      GrowLog(grower, plant.log(), plant.glow() > 0.0f);
      break;
    case world::Plant::kCrystals:
      GrowCrystals(grower, plant.crystals());
      break;
    case world::Plant::kLitter:
      GrowLitter(grower, plant.litter());
      break;
    case world::Plant::kCandles:
      GrowCandles(grower, plant.candles());
      break;
    case world::Plant::kBones:
      GrowBones(grower, plant.bones());
      break;
    case world::Plant::kCrack:
      GrowCrack(grower, plant.crack());
      break;
    case world::Plant::SHAPE_NOT_SET:
      break;
  }
  return grower.Take();
}

std::vector<Color> PlantColors(const world::Plant& plant) {
  std::vector<Color> colors;
  const auto take = [&](const auto& given) {
    for (const uint32_t color : given) {
      colors.push_back(ColorOf(color));
    }
  };
  take(plant.flower().colors());
  take(plant.bush().colors());
  take(plant.mushrooms().caps());
  take(plant.crystals().colors());
  return colors;
}

Color PlantColor(const world::Plant& plant) {
  std::vector<Color> colors = PlantColors(plant);
  for (const uint32_t color : plant.litter().colors()) {
    colors.push_back(ColorOf(color));
  }
  if (plant.has_fern()) {
    colors.push_back(ColorOf(plant.fern().color()));
  } else if (plant.has_reeds()) {
    colors.push_back(ColorOf(plant.reeds().color()));
  } else if (plant.has_crack()) {
    colors.push_back(ColorOf(plant.crack().rim()));
  }
  if (colors.empty()) {
    return WHITE;
  }
  Vector3 sum{};
  for (const Color& color : colors) {
    sum = Vector3Add(sum,
                     {static_cast<float>(color.r), static_cast<float>(color.g),
                      static_cast<float>(color.b)});
  }
  sum = Vector3Scale(sum, 1.0f / static_cast<float>(colors.size()));
  return {static_cast<unsigned char>(sum.x), static_cast<unsigned char>(sum.y),
          static_cast<unsigned char>(sum.z), 255};
}

bool Bends(const world::Plant& plant) {
  return plant.has_flower() || plant.has_fern() || plant.has_reeds() ||
         plant.has_bush();
}

}  // namespace nanommo
