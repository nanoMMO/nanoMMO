#include "client/scenery/footbridge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/steps.h"
#include "client/scenery/rocks.h"
#include "client/scenery/rolls.h"
#include "client/scenery/shapes.h"
#include "common/content/roads.h"
#include "common/terrain/bridges.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

constexpr Color kPlainWood = {142, 104, 68, 255};
constexpr Color kNewWood = {186, 146, 98, 255};
constexpr Color kIron = {58, 54, 56, 255};
constexpr Color kGlass = {255, 196, 106, 255};
constexpr Color kMossy = {92, 118, 58, 255};
constexpr Color kSlime = {58, 74, 48, 255};
constexpr std::array<Color, 3> kIvy = {Color{50, 94, 48, kCreeping},
                                       {72, 122, 58, kCreeping},
                                       {104, 146, 70, kCreeping}};

// The alpha that world.frag draws a vertical grain for.
constexpr unsigned char kGrain = 254;

// Meters.
constexpr float kPlankThick = 0.07f;
constexpr float kBeamDeep = 0.26f;
constexpr float kBeamHalf = 0.1f;
constexpr float kPostHalf = 0.055f;
constexpr float kNewelHalf = 0.085f;
constexpr float kBay = 1.9f;
constexpr float kLanternUp = 2.05f;
constexpr float kLanternArm = 0.42f;

Color Between(Color from, Color to, float share) {
  Color mixed = ColorLerp(from, to, std::clamp(share, 0.0f, 1.0f));
  mixed.a = from.a;
  return mixed;
}

Color Grained(Color color) {
  color.a = kGrain;
  return color;
}

uint32_t SeedOf(const Terrain& terrain, const Bridge& bridge) {
  const auto [x, z] = terrain.Local(bridge.from_x, bridge.from_z);
  return Hash(7101, static_cast<int32_t>(x), static_cast<int32_t>(z));
}

// The end that has its lantern on the right looks from the start.
float LanternSide(bool far_end) { return far_end ? 1.0f : -1.0f; }

class Builder {
 public:
  Builder(const Terrain& terrain, const Bridge& bridge,
          const world::Bridge& given, const Stones& stones, Footbridge& built)
      : terrain_(terrain),
        bridge_(bridge),
        given_(given),
        stones_(stones),
        built_(built),
        length_(bridge.length()),
        half_(bridge.width / 2.0f),
        seed_(SeedOf(terrain, bridge)),
        wood_(ColorOf(given.wood(), kPlainWood)) {
    const auto [x, z] = bridge.At(length_ / 2.0f, 0.0f);
    built.at = {x, bridge.Height(length_ / 2.0f), z};
    const auto [ax, az] = bridge.At(1.0f, 0.0f);
    const auto [bx, bz] = bridge.At(0.0f, 0.0f);
    along_ = {ax - bx, 0.0f, az - bz};
    right_ = {-along_.z, 0.0f, along_.x};
  }

  void Build() {
    Beams();
    Planks();
    Piles();
    for (const float side : {-1.0f, 1.0f}) {
      Rail(side);
    }
    EndStones();
    if (given_.lanterns()) {
      Lanterns();
    }
    Ivy();
  }

 private:
  static Color ColorOf(uint32_t rgba, Color fallback) {
    return rgba == 0 ? fallback : nanommo::ColorOf(rgba, 255);
  }

  // `up` is from the deck. The whole bridge bows a little to one side.
  Vector3 At(float along, float across, float up) const {
    const float bow = 0.04f * std::sin(kTurn * along / length_ + 0.7f);
    const auto [x, z] = bridge_.At(along, across + bow);
    return {x, bridge_.Height(along) + up, z};
  }

  float GroundAt(float along, float across) const {
    const auto [x, z] = bridge_.At(along, across);
    return terrain_.Height(x, z);
  }

  using Ring = std::vector<Vector3>;

  // Rectangle across the bridge.
  Ring Section(float along, float across, float up, float half,
               float deep) const {
    return {At(along, across - half, up - deep),
            At(along, across + half, up - deep), At(along, across + half, up),
            At(along, across - half, up)};
  }

  // A hewn log between two places, thicker at its foot.
  void Log(std::vector<Face>& faces, Vector3 foot, Vector3 head, float radius,
           Color color, int sides, Rolls& rolls) const {
    const float phase = rolls.Between(0.0f, 1.0f);
    std::vector<float> rough;
    rough.reserve(sides);
    for (int k = 0; k < sides; ++k) {
      rough.push_back(rolls.Between(0.88f, 1.1f));
    }
    const auto ring = [&](Vector3 at, float grow) {
      Ring corners;
      for (int k = 0; k < sides; ++k) {
        const float angle =
            kTurn * (static_cast<float>(k) + phase) / static_cast<float>(sides);
        const float reach = radius * grow * rough[k];
        corners.push_back({at.x + reach * std::cos(angle), at.y,
                           at.z + reach * std::sin(angle)});
      }
      return corners;
    };
    AddSolid(faces, ring(foot, 1.1f), ring(head, 0.94f), color,
             Shade(color, 1.15f));
  }

  void Beams() {
    const int pieces = std::max(static_cast<int>(length_ / 1.0f), 4);
    int nth = 0;
    for (const float across : {-half_ + 0.34f, half_ - 0.34f}) {
      Rolls rolls(seed_, 100 + nth++);
      const Color color = Shade(wood_, 0.74f);
      Ring before;
      for (int k = 0; k <= pieces; ++k) {
        const float along =
            length_ * static_cast<float>(k) / static_cast<float>(pieces);
        const Ring ring =
            Section(along, across + rolls.Between(-0.012f, 0.012f),
                    -kPlankThick + 0.01f, kBeamHalf * rolls.Between(0.9f, 1.1f),
                    kBeamDeep * rolls.Between(0.9f, 1.12f));
        if (k > 0) {
          AddSolid(built_.parts.solid, before, ring,
                   Shade(color, rolls.Between(0.95f, 1.05f)), color);
        }
        before = ring;
      }
    }
  }

  void Planks() {
    Rolls picks(seed_ + 3, 0);
    const std::array<float, 2> newer = {length_ * picks.Between(0.18f, 0.45f),
                                        length_ * picks.Between(0.55f, 0.88f)};
    const std::array<float, 2> wet = {length_ * picks.Between(0.12f, 0.4f),
                                      length_ * picks.Between(0.6f, 0.88f)};
    int nth = 0;
    for (float along = 0.02f; along < length_ - 0.1f; ++nth) {
      Rolls rolls(seed_ + 1, nth);
      float wide = rolls.Between(0.17f, 0.33f);
      if (length_ - along < wide + 0.14f) {
        wide = length_ - along - 0.02f;
      }
      const float gap = rolls.Between(0.012f, 0.06f);
      const float left = -half_ - rolls.Between(0.05f, 0.27f);
      const float right = half_ + rolls.Between(0.05f, 0.27f);
      const float slew = rolls.Between(-0.016f, 0.016f);
      const float up = rolls.Between(-0.004f, 0.012f);
      const float tip = rolls.Between(-0.014f, 0.014f);
      const float lean = rolls.Between(-0.008f, 0.008f);
      const float narrow = rolls.Between(-0.012f, 0.012f);
      const auto corners = [&](float over) {
        return Ring{At(along - slew, left, over - tip - lean),
                    At(along + slew, right, over + tip - lean),
                    At(along + wide + slew + narrow, right, over + tip + lean),
                    At(along + wide - slew - narrow, left, over - tip + lean)};
      };
      Color color = Shade(wood_, rolls.Between(0.86f, 1.16f));
      const bool fresh = std::ranges::any_of(newer, [&](float at) {
        return at >= along && at < along + wide + gap;
      });
      if (fresh) {
        color = Between(color, kNewWood, 0.8f);
      }
      AddSolid(built_.parts.solid, corners(up - kPlankThick), corners(up),
               Shade(color, 0.82f), color);
      Detail(rolls, along, wide, up + 0.004f, color);
      if (!fresh) {
        float damp = Fractal(seed_ + 3, along / 2.3f, 0.5f, 2);
        for (const float at : wet) {
          damp = std::max(damp, 0.5f - 0.3f * std::abs(at - along));
        }
        Overgrow(rolls, damp, along, wide, gap, corners(up + 0.004f));
      }
      along += wide + gap;
    }
  }

  // Moss that creeps in from the ends of a plank and along its seam, more with
  // a higher `damp`, from -1 to 1. `top` is from Planks().
  void Overgrow(Rolls& rolls, float damp, float along, float wide, float gap,
                const Ring& top) {
    const float length = Vector3Distance(top[0], top[1]);
    for (const bool right : {false, true}) {
      if (!rolls.Chance(0.16f + 1.1f * damp)) {
        continue;
      }
      const Vector3 near = right ? top[1] : top[0];
      const Vector3 far = right ? top[2] : top[3];
      const Vector3 near_way = right ? top[0] : top[1];
      const Vector3 far_way = right ? top[3] : top[2];
      const float in = rolls.Between(0.3f, 0.62f) / length;
      const float further = in * rolls.Between(0.45f, 1.0f);
      const Color color = Shade(kMossy, rolls.Between(0.86f, 1.1f));
      // Long and short lobes in turn, for a ragged edge.
      constexpr int kLobes = 5;
      Rolls lobes(seed_ + 5,
                  static_cast<int>(100.0f * along) + (right ? 1 : 0));
      Vector3 rim = near;
      Vector3 inner =
          Vector3Lerp(near, near_way, in * lobes.Between(0.3f, 0.7f));
      for (int k = 1; k <= kLobes; ++k) {
        const float share = static_cast<float>(k) / static_cast<float>(kLobes);
        const float reach = Lerp(in, further, share) *
                            (k % 2 == 1 ? lobes.Between(0.85f, 1.25f)
                                        : lobes.Between(0.35f, 0.75f));
        const Vector3 next = Vector3Lerp(near, far, share);
        const Vector3 next_inner =
            Vector3Lerp(next, Vector3Lerp(near_way, far_way, share), reach);
        AddPanel(built_.parts.fine, rim, next, next_inner, inner,
                 {0.0f, 1.0f, 0.0f}, color);
        rim = next;
        inner = next_inner;
      }
    }
    if (!rolls.Chance(0.12f + 0.9f * damp)) {
      return;
    }
    const float side = rolls.Chance(0.5f) ? -1.0f : 1.0f;
    float across = half_ - rolls.Between(0.0f, 0.2f);
    const int tufts = static_cast<int>(rolls.Between(2.0f, 5.99f));
    for (int k = 0; k < tufts; ++k) {
      Moss(At(along + wide + gap / 2.0f, side * across, -0.004f),
           rolls.Between(0.05f, 0.11f), rolls);
      across -= rolls.Between(0.1f, 0.24f);
    }
  }

  // Nails over the beams and a crack along the grain.
  void Detail(Rolls& rolls, float along, float wide, float up, Color color) {
    std::vector<Face>& fine = built_.parts.fine;
    const Vector3 sky{0.0f, 1.0f, 0.0f};
    const auto patch = [&](float a, float b, float left, float right,
                           Color own) {
      AddPanel(fine, At(a, left, up), At(b, left, up), At(b, right, up),
               At(a, right, up), sky, own);
    };
    for (const float side : {-1.0f, 1.0f}) {
      const float across =
          side * (half_ - 0.34f) + rolls.Between(-0.03f, 0.03f);
      const float at = along + wide * rolls.Between(0.25f, 0.75f);
      patch(at - 0.014f, at + 0.014f, across - 0.014f, across + 0.014f, kIron);
    }
    if (rolls.Chance(0.6f)) {
      const float at = along + wide * rolls.Between(0.2f, 0.8f);
      const float from = rolls.Between(-half_, 0.4f * half_);
      patch(at, at + rolls.Between(0.006f, 0.014f), from,
            from + rolls.Between(0.3f, 1.1f), Shade(color, 0.6f));
    }
  }

  void Moss(Vector3 at, float reach, Rolls& rolls) {
    constexpr int kSides = 6;
    const float phase = rolls.Between(0.0f, 1.0f);
    const Color color = Shade(kMossy, rolls.Between(0.85f, 1.2f));
    std::array<Vector3, kSides> rim;
    for (int k = 0; k < kSides; ++k) {
      const float angle = kTurn * (static_cast<float>(k) + phase) / kSides;
      const float out = reach * rolls.Between(0.6f, 1.1f);
      // Longer across the planks' seams.
      rim[k] = Vector3Add(
          at, Vector3Add(Vector3Scale(along_, 0.7f * out * std::cos(angle)),
                         Vector3Scale(right_, 1.2f * out * std::sin(angle))));
      rim[k].y += 0.002f;
    }
    const Vector3 top = Vector3Add(at, {0.0f, 0.2f * reach + 0.012f, 0.0f});
    const Vector3 under = Vector3Add(at, {0.0f, -1.0f, 0.0f});
    for (int k = 0; k < kSides; ++k) {
      AddFacing(built_.parts.fine, rim[k], rim[(k + 1) % kSides], top, under,
                Shade(color, k % 2 == 0 ? 0.94f : 1.05f));
    }
  }

  void Piles() {
    std::vector<Face>& solid = built_.parts.solid;
    int nth = 0;
    for (const float along : bridge_.piles) {
      Rolls rolls(seed_ + 4, nth++);
      const Color color = Grained(Shade(wood_, rolls.Between(0.68f, 0.8f)));
      const float under = -kPlankThick - kBeamDeep;
      std::array<Vector3, 2> feet;
      std::array<Vector3, 2> heads;
      for (int k = 0; k < 2; ++k) {
        const float side = k == 0 ? -1.0f : 1.0f;
        const float floor = GroundAt(along, side * half_);
        Vector3 foot = At(along + rolls.Between(-0.05f, 0.05f),
                          side * (half_ + rolls.Between(0.02f, 0.09f)), 0.0f);
        foot.y = floor - 0.6f;
        const Vector3 head = At(
            along, side * (half_ - rolls.Between(0.0f, 0.03f)), under + 0.05f);
        feet.at(k) = foot;
        heads.at(k) = head;
        // Darker and green up to the waterline.
        const float wet = 0.16f + rolls.Between(0.0f, 0.1f);
        const float share =
            std::clamp((wet - foot.y) / (head.y - foot.y), 0.0f, 1.0f);
        const Vector3 line = Vector3Lerp(foot, head, share);
        const float radius = Bridge::kPile * rolls.Between(0.86f, 1.0f);
        if (floor < 0.0f && share > 0.05f && share < 0.95f) {
          Log(solid, foot, line, 1.04f * radius,
              Grained(Between(Shade(color, 0.62f), kSlime, 0.6f)), 7, rolls);
          Log(solid, line, head, radius, color, 7, rolls);
        } else {
          Log(solid, foot, head, radius, color, 7, rolls);
        }
      }
      // A beam across the heads, and an X between the piles.
      AddSolid(solid,
               Across(along - 0.1f, -half_ - rolls.Between(0.16f, 0.3f), under),
               Across(along - 0.1f, half_ + rolls.Between(0.16f, 0.3f), under),
               Shade(wood_, 0.78f), Shade(wood_, 0.9f));
      const float low = std::max(std::max(feet[0].y, feet[1].y) + 0.75f, 0.22f);
      const float high = std::min(heads[0].y, heads[1].y) - 0.16f;
      if (high - low > 0.5f) {
        const auto on = [&](int k, float y) {
          return Vector3Lerp(
              feet.at(k), heads.at(k),
              (y - feet.at(k).y) / (heads.at(k).y - feet.at(k).y));
        };
        const Vector3 aside = Vector3Scale(along_, 0.13f);
        for (const int k : {0, 1}) {
          const Vector3 off = k == 0 ? aside : Vector3Negate(aside);
          AddBar(
              solid, Vector3Add(on(k, low + rolls.Between(-0.06f, 0.06f)), off),
              Vector3Add(on(1 - k, high + rolls.Between(-0.06f, 0.06f)), off),
              0.042f, Shade(wood_, rolls.Between(0.8f, 0.95f)));
        }
        // Struts up to the beams.
        for (const float way : {-1.0f, 1.0f}) {
          for (const int k : {0, 1}) {
            const float side = k == 0 ? -1.0f : 1.0f;
            const float reach = along + way * rolls.Between(0.7f, 0.85f);
            if (reach < 0.4f || reach > length_ - 0.4f) {
              continue;
            }
            AddBar(solid, on(k, high - rolls.Between(0.35f, 0.5f)),
                   At(reach, side * (half_ - 0.3f), under + 0.02f), 0.045f,
                   Shade(wood_, rolls.Between(0.78f, 0.9f)));
          }
        }
      }
    }
  }

  // End of a beam that lies across the bridge.
  Ring Across(float along, float across, float up) const {
    constexpr float kHalf = 0.1f;
    return {At(along, across, up - 0.14f),
            At(along + 2.0f * kHalf, across, up - 0.14f),
            At(along + 2.0f * kHalf, across, up + 0.06f),
            At(along, across, up + 0.06f)};
  }

  // `out` and `ahead` move the head from over the foot.
  void Post(float along, float across, float up, float half, float out,
            float ahead, Color color) {
    const auto ring = [&](float height, float grow, float share) {
      const float half_here = half * grow;
      const float s = along + share * ahead;
      const float a = across + share * out;
      // Level, since a post stands upright on the slope.
      const float y = bridge_.Height(along) + height;
      Ring corners = {At(s - half_here, a - half_here, 0.0f),
                      At(s + half_here, a - half_here, 0.0f),
                      At(s + half_here, a + half_here, 0.0f),
                      At(s - half_here, a + half_here, 0.0f)};
      for (Vector3& corner : corners) {
        corner.y = y;
      }
      return corners;
    };
    std::vector<Face>& solid = built_.parts.solid;
    AddSolid(solid, ring(-0.4f, 1.06f, 0.0f), ring(up - 0.05f, 0.96f, 1.0f),
             color, color);
    AddSolid(solid, ring(up - 0.05f, 0.96f, 1.0f), ring(up, 0.5f, 1.0f),
             Shade(color, 1.05f), Shade(color, 1.18f));
  }

  std::vector<float> PostsAlong() const {
    const int bays = std::max(static_cast<int>(std::lround(length_ / kBay)), 3);
    std::vector<float> posts;
    for (int k = 0; k <= bays; ++k) {
      posts.push_back(
          std::clamp(length_ * static_cast<float>(k) / static_cast<float>(bays),
                     0.12f, length_ - 0.12f));
    }
    return posts;
  }

  void Rail(float side) {
    std::vector<Face>& solid = built_.parts.solid;
    const std::vector<float> posts = PostsAlong();
    const float across = side * half_;
    const int hand = side > 0.0f ? 500 : 0;
    // The rail's height at the posts, which it dips a little between.
    std::vector<float> tops;
    for (std::size_t k = 0; k < posts.size(); ++k) {
      Rolls rolls(seed_ + 5, hand + static_cast<int>(k));
      const bool last = k + 1 == posts.size();
      const bool end = k == 0 || last;
      const bool lit = given_.lanterns() && end && side == LanternSide(last);
      const float up = (end ? 1.16f : 1.02f) + rolls.Between(-0.03f, 0.04f);
      const Color color = Grained(Shade(wood_, rolls.Between(0.8f, 1.0f)));
      if (!lit) {
        Post(posts[k], across, up, end ? kNewelHalf : kPostHalf,
             rolls.Between(-0.03f, 0.04f), rolls.Between(-0.045f, 0.045f),
             color);
      }
      tops.push_back(0.93f + rolls.Between(-0.025f, 0.025f));
      if (rolls.Chance(0.3f) && !lit) {
        Moss(At(posts[k], across, up), rolls.Between(0.05f, 0.08f), rolls);
      }
    }
    for (std::size_t k = 0; k + 1 < posts.size(); ++k) {
      Rolls rolls(seed_ + 6, hand + static_cast<int>(k));
      const Color color = Shade(wood_, rolls.Between(0.92f, 1.14f));
      const float sag = rolls.Between(0.01f, 0.05f);
      const float past = 0.09f;
      constexpr int kPieces = 3;
      const auto along = [&](float t) {
        return std::clamp(std::lerp(posts[k] - past, posts[k + 1] + past, t),
                          0.0f, length_);
      };
      // Lies on the inside of the posts, a rail over the next in turn.
      const float inside =
          across - side * (kPostHalf + (k % 2 == 0 ? 0.03f : 0.045f));
      const auto section = [&](float t, float up, float half, float deep) {
        const float bow = 4.0f * t * (1.0f - t);
        return Section(along(t), inside + side * 0.02f * bow,
                       up + std::lerp(tops[k], tops[k + 1], t) - sag * bow,
                       half, deep);
      };
      for (int piece = 0; piece < kPieces; ++piece) {
        const float from = static_cast<float>(piece) / kPieces;
        const float to = static_cast<float>(piece + 1) / kPieces;
        AddSolid(solid, section(from, 0.045f, 0.05f, 0.09f),
                 section(to, 0.045f, 0.05f, 0.09f), Shade(color, 0.9f), color);
      }
      AddSolid(solid, section(0.0f, -0.44f, 0.028f, 0.09f),
               section(1.0f, -0.44f, 0.028f, 0.09f), Shade(color, 0.86f),
               Shade(color, 0.95f));
      const auto brace = [&](float from_up, float to_up) {
        AddBar(solid, At(posts[k] + 0.06f, across, from_up),
               At(posts[k + 1] - 0.06f, across, to_up), 0.026f,
               Shade(color, 0.84f));
      };
      const float kind = rolls.Between(0.0f, 1.0f);
      if (kind < 0.72f) {
        brace(0.08f, 0.86f);
      }
      if (kind < 0.5f || kind > 0.86f) {
        brace(0.86f, 0.08f);
      }
    }
  }

  // Shores up the bank beside both ends of the deck.
  void EndStones() {
    int nth = 0;
    for (const float along : {0.15f, length_ - 0.15f}) {
      const float in = along < length_ / 2.0f ? 1.0f : -1.0f;
      for (const float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 4; ++k) {
          Rolls rolls(seed_ + 8, nth++);
          const float size = rolls.Between(0.34f, 0.62f);
          const float s = along + in * (0.42f * static_cast<float>(k) - 0.35f +
                                        rolls.Between(-0.1f, 0.1f));
          const auto [x, z] = bridge_.At(
              s, side * (half_ + 0.3f + rolls.Between(-0.06f, 0.16f)));
          const Rock rock{.x = x,
                          .z = z,
                          .size = size,
                          .yaw = kTurn * rolls.Between(0.0f, 1.0f),
                          .seed = Hash(seed_, nth, 12)};
          const Matrix transform = RockTransform(rock, terrain_);
          for (Face face : GrowRock(rock.seed, size, stones_)) {
            for (Vector3* corner : {&face.a, &face.b, &face.c}) {
              *corner = Vector3Transform(*corner, transform);
            }
            built_.parts.solid.push_back(face);
          }
        }
      }
    }
  }

  void Lanterns() {
    for (const bool far_end : {false, true}) {
      Rolls rolls(seed_ + 9, far_end ? 1 : 0);
      const float side = LanternSide(far_end);
      const float along = far_end ? length_ - 0.12f : 0.12f;
      const Color color = Grained(Shade(wood_, 0.84f));
      Post(along, side * half_, 2.42f, kNewelHalf, 0.03f * side, 0.0f, color);
      const Vector3 head = At(along, side * (half_ + 0.08f), 2.26f);
      const Vector3 arm = At(along, side * (half_ - kLanternArm - 0.1f), 2.32f);
      std::vector<Face>& trim = built_.parts.trim;
      AddBar(trim, head, arm, 0.034f, Shade(wood_, 0.9f));
      AddBar(trim, At(along, side * half_, 1.9f),
             At(along, side * (half_ - 0.3f), 2.28f), 0.026f,
             Shade(wood_, 0.85f));
      const Vector3 flame = At(along, side * (half_ - kLanternArm), kLanternUp);
      const Frame frame{.origin = {flame.x, flame.y, flame.z},
                        .right = right_,
                        .ahead = along_};
      Carpenter smith(frame, seed_ + (far_end ? 31 : 30), 0.0f, 0.0f,
                      built_.parts);
      smith.Lantern({0.0f, 0.0f, 0.0f}, 0.25f, kIron, kGlass, 0.0f, 0.0f,
                    arm.y - flame.y);
    }
  }

  // Up the outside of two posts and along the rail beside them.
  void Ivy() {
    const std::vector<float> posts = PostsAlong();
    const std::size_t last = posts.size() - 1;
    struct Plant {
      float along;
      float side;
      float reach;
    };
    for (const Plant& plant :
         {Plant{posts[0], 1.0f, 2.6f}, Plant{posts[last], -1.0f, 1.7f},
          Plant{posts[last / 3], -1.0f, 0.9f}}) {
      Rolls rolls(seed_ + 10, static_cast<int>(17.0f * plant.along));
      const float in = plant.along < length_ / 2.0f ? 1.0f : -1.0f;
      constexpr float kEach = 0.045f;
      const float across = plant.side * half_;
      for (const float up : Steps(-0.35f, 1.05f, kEach)) {
        for (int k = 0; k < 2; ++k) {
          const float turn = kTurn * rolls.Between(0.0f, 1.0f);
          Grow(rolls, plant.along + 0.11f * std::cos(turn),
               across + 0.11f * std::sin(turn), up,
               {std::cos(turn), std::sin(turn)}, 1.0f);
        }
      }
      for (const float gone : Steps(0.0f, plant.reach, 0.6f * kEach)) {
        const float t = gone / plant.reach;
        const float along = plant.along + in * gone;
        const float hang = rolls.Chance(0.4f)
                               ? rolls.Between(0.0f, 0.42f) * (1.0f - t)
                               : rolls.Between(0.0f, 0.12f);
        const float out = rolls.Chance(0.7f) ? 1.0f : -1.0f;
        Grow(rolls, along,
             across - plant.side * 0.08f + plant.side * out * 0.07f,
             0.97f - hang, {0.0f, plant.side * out}, 1.0f - 0.5f * t);
      }
    }
  }

  // `facing` is along and across.
  void Grow(Rolls& rolls, float along, float across, float up, Vector2 facing,
            float scale) {
    const float size = 0.13f * scale * rolls.Between(0.7f, 1.3f);
    const Vector3 out =
        Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(along_, facing.x),
                                               Vector3Scale(right_, facing.y)),
                                    {0.0f, 0.35f, 0.0f}));
    const Vector3 level =
        Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, out));
    const float turn = rolls.Between(-0.9f, 0.9f);
    const Vector3 down{0.0f, -1.0f, 0.0f};
    const auto point = [&](float side, float ahead, float lift) {
      const float s = side * std::cos(turn) + ahead * std::sin(turn);
      const float d = ahead * std::cos(turn) - side * std::sin(turn);
      return Vector3Add(At(along, across, up),
                        Vector3Add(Vector3Add(Vector3Scale(level, size * s),
                                              Vector3Scale(down, size * d)),
                                   Vector3Scale(out, size * lift)));
    };
    const Vector3 root = point(0.0f, 0.0f, 0.1f);
    const Vector3 tip = point(0.0f, 1.0f, 0.35f);
    const Color color =
        Shade(kIvy.at(static_cast<std::size_t>(rolls.Between(0.0f, 2.999f))),
              rolls.Between(0.9f, 1.1f));
    const auto add = [&](Vector3 a, Vector3 b, float shade) {
      std::array<Vector3, 3> at = {root, a, b};
      if (Vector3DotProduct(FaceNormal(at[0], at[1], at[2]), out) < 0.0f) {
        std::swap(at[1], at[2]);
      }
      built_.leaves.push_back(
          {.face = {at[0], at[1], at[2], Shade(color, shade)},
           .normal = out,
           .sway = {0.004f, 0.008f, 0.008f}});
    };
    add(point(-0.42f, 0.36f, 0.2f), tip, 0.93f);
    add(tip, point(0.42f, 0.36f, 0.2f), 1.05f);
  }

  const Terrain& terrain_;
  const Bridge& bridge_;
  const world::Bridge& given_;
  const Stones& stones_;
  Footbridge& built_;
  float length_;
  float half_;
  uint32_t seed_;
  Color wood_;
  // Unit vectors, level.
  Vector3 along_{};
  Vector3 right_{};
};

}  // namespace

std::vector<Footbridge> BuildFootbridges(const Terrain& terrain,
                                         const world::Land& own) {
  const std::vector<RoadBridge> given = BridgesOf(own);
  // A terrain made without bridges has fewer than the land's roads.
  std::vector<Footbridge> built(
      std::min(given.size(), terrain.bridges().size()));
  const Stones stones = StonesOf(own.stones());
  for (std::size_t k = 0; k < built.size(); ++k) {
    Builder(terrain, terrain.bridges()[k], own.roads(given[k].road).bridge(),
            stones, built[k])
        .Build();
  }
  return built;
}

std::vector<Lantern> BridgeLanterns(const Terrain& terrain,
                                    const world::Land& own) {
  std::vector<Lantern> lanterns;
  const std::vector<RoadBridge> given = BridgesOf(own);
  const std::size_t built = std::min(given.size(), terrain.bridges().size());
  for (std::size_t k = 0; k < built; ++k) {
    if (!own.roads(given[k].road).bridge().lanterns()) {
      continue;
    }
    const Bridge& bridge = terrain.bridges()[k];
    for (const bool far_end : {false, true}) {
      const float side = LanternSide(far_end);
      const float along = far_end ? bridge.length() - 0.12f : 0.12f;
      const auto [x, z] = bridge.At(along, side * bridge.width / 2.0f);
      const auto [fx, fz] =
          bridge.At(along, side * (bridge.width / 2.0f - kLanternArm));
      const float deck = bridge.Height(along);
      lanterns.push_back({.foot = {x, deck, z},
                          .flame = {fx, deck + kLanternUp, fz},
                          .arm = Vector2Normalize({fx - x, fz - z})});
    }
  }
  return lanterns;
}

}  // namespace nanommo
