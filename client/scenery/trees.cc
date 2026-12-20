#include "client/scenery/trees.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/firs.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// So that the trunk doesn't float over a slope.
constexpr float kSunk = 0.15f;

// How much taller than wide a tree stands, as a tree's height grows faster
// than its girth.
constexpr float kStretch = 1.2f;

// The lowest leaves are this high, in metres, over the line from the camera
// behind a player, which looks down from about 9 m, to the player.
constexpr float kClear = 10.0f;

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// The bark, a plain brown, and the leaves, which each land's look tints. Their
// alphas mark them as bark and as leaves, which the shader gives a rim of
// light.
constexpr Color kBark{124, 88, 76, 253};
constexpr unsigned char kLeafy = 252;

// The leaves a tree grows, in three colours that its clouds of leaves take in
// turn, the greens the trees had before, a deeper green, a yellow green, the
// straw and orange of autumn, or a russet, with the share of trees that grow
// them.
struct Leaves {
  std::array<Color, 3> colors;
  float share;
};
constexpr std::array<Leaves, 5> kLeaves{{
    {{{{93, 108, 58, kLeafy}, {143, 160, 81, kLeafy}, {118, 136, 68, kLeafy}}},
     0.46f},
    {{{{68, 98, 58, kLeafy}, {104, 138, 74, kLeafy}, {86, 120, 64, kLeafy}}},
     0.24f},
    {{{{132, 142, 62, kLeafy}, {180, 184, 94, kLeafy}, {154, 162, 76, kLeafy}}},
     0.16f},
    {{{{214, 196, 140, kLeafy},
       {200, 142, 92, kLeafy},
       {222, 178, 110, kLeafy}}},
     0.08f},
    {{{{168, 92, 62, kLeafy}, {206, 136, 82, kLeafy}, {184, 112, 70, kLeafy}}},
     0.06f},
}};

// How many sides the trunk, a bough, a twig and a root have round.
constexpr int kTrunkSides = 7;
constexpr int kBoughSides = 5;
constexpr int kTwigSides = 4;

// Numbers from a seed, the same on each computer, by splitmix32.
class Dice {
 public:
  explicit Dice(uint32_t seed) : state_(seed) {}

  float Between(float low, float high) {
    state_ += 0x9E3779B9u;
    uint32_t z = state_;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    z ^= z >> 16;
    return low + (high - low) * static_cast<float>(z >> 8) / 16777216.0f;
  }

 private:
  uint32_t state_;
};

// A trunk, a bough or a root along the path, as thick as the radii at its
// points, of `sides` sides round, closed in a point at its end.
void AddLimb(std::vector<Face>& faces, const std::vector<Vector3>& path,
             const std::vector<float>& radii, float turn, int sides) {
  const auto along = [&](std::size_t k) {
    const std::size_t from = k == 0 ? 0 : k - 1;
    const std::size_t to = std::min(k + 1, path.size() - 1);
    return Vector3Normalize(Vector3Subtract(path[to], path[from]));
  };
  // Each ring square to the limb where it is, turned as little as it can be
  // from the one before, which keeps its sides from twisting.
  Vector3 side = Vector3CrossProduct(along(0), {0.0f, 1.0f, 0.0f});
  if (Vector3Length(side) < 0.1f) {
    side = Vector3CrossProduct(along(0), {1.0f, 0.0f, 0.0f});
  }
  side = Vector3RotateByAxisAngle(Vector3Normalize(side), along(0), turn);
  std::vector<std::vector<Vector3>> rings;
  for (std::size_t k = 0; k < path.size(); ++k) {
    const Vector3 forward = along(k);
    side = Vector3Normalize(Vector3Subtract(
        side, Vector3Scale(forward, Vector3DotProduct(side, forward))));
    const Vector3 other = Vector3CrossProduct(forward, side);
    std::vector<Vector3> ring(sides);
    for (int s = 0; s < sides; ++s) {
      const float angle =
          kTurn * static_cast<float>(s) / static_cast<float>(sides);
      ring[s] = Vector3Add(
          path[k], Vector3Add(Vector3Scale(side, std::cos(angle) * radii[k]),
                              Vector3Scale(other, std::sin(angle) * radii[k])));
    }
    rings.push_back(std::move(ring));
  }
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = Vector3Lerp(path[k], path[k + 1], 0.5f);
    for (int s = 0; s < sides; ++s) {
      const int next = (s + 1) % sides;
      AddFacing(faces, rings[k][s], rings[k][next], rings[k + 1][next], inside,
                kBark);
      AddFacing(faces, rings[k][s], rings[k + 1][next], rings[k + 1][s], inside,
                kBark);
    }
  }
  const Vector3 tip = Vector3Add(
      path.back(), Vector3Scale(along(path.size() - 1), radii.back()));
  for (int s = 0; s < sides; ++s) {
    AddFacing(faces, rings.back()[s], rings.back()[(s + 1) % sides], tip,
              path.back(), kBark);
  }
}

// The path of a limb that sets off from `from` along `way` and bends toward
// `toward` as it grows, by `bend` of the way there over its whole length, in
// `pieces` pieces.
std::vector<Vector3> Grow(Vector3 from, Vector3 way, Vector3 toward, float bend,
                          float length, int pieces) {
  std::vector<Vector3> path{from};
  Vector3 heading = Vector3Normalize(way);
  const float step = length / static_cast<float>(pieces);
  for (int k = 0; k < pieces; ++k) {
    heading = Vector3Normalize(
        Vector3Lerp(heading, toward, bend / static_cast<float>(pieces)));
    path.push_back(Vector3Add(path.back(), Vector3Scale(heading, step)));
  }
  return path;
}

// The place a share of the way along the path, from 0 at its start to 1 at
// its end, by the count of its pieces.
Vector3 Along(const std::vector<Vector3>& path, float share) {
  const float at = share * static_cast<float>(path.size() - 1);
  const auto k = std::min(static_cast<std::size_t>(at), path.size() - 2);
  return Vector3Lerp(path[k], path[k + 1], at - static_cast<float>(k));
}

// A lump of leaves, a ball of twenty faces, knobbly, wider than it's tall,
// longer one way than the other, and flattened underneath.
void AddLump(std::vector<Face>& faces, Dice& dice, Vector3 centre, float radius,
             Color color) {
  constexpr float kPhi = std::numbers::phi_v<float>;
  static constexpr std::array<Vector3, 12> kCorners{{
      {-1.0f, kPhi, 0.0f},
      {1.0f, kPhi, 0.0f},
      {-1.0f, -kPhi, 0.0f},
      {1.0f, -kPhi, 0.0f},
      {0.0f, -1.0f, kPhi},
      {0.0f, 1.0f, kPhi},
      {0.0f, -1.0f, -kPhi},
      {0.0f, 1.0f, -kPhi},
      {kPhi, 0.0f, -1.0f},
      {kPhi, 0.0f, 1.0f},
      {-kPhi, 0.0f, -1.0f},
      {-kPhi, 0.0f, 1.0f},
  }};
  static constexpr std::array<std::array<int, 3>, 20> kFaces{{
      {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
      {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
      {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
      {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1},
  }};
  const float long_way = dice.Between(1.1f, 1.4f);
  const float short_way = dice.Between(0.95f, 1.15f);
  const float tall = dice.Between(0.72f, 0.88f);
  const float turn = dice.Between(0.0f, kTurn);
  std::array<Vector3, 12> corners{};
  for (std::size_t i = 0; i < kCorners.size(); ++i) {
    Vector3 at = Vector3Scale(Vector3Normalize(kCorners[i]),
                              radius * dice.Between(0.86f, 1.12f));
    // The lower half pressed nearly flat, as a cloud's foot is.
    const float y = at.y < 0.0f ? at.y * 0.32f : at.y * tall;
    at = Vector3RotateByAxisAngle({at.x * long_way, y, at.z * short_way},
                                  {0.0f, 1.0f, 0.0f}, turn);
    corners[i] = Vector3Add(centre, at);
  }
  for (const auto& [a, b, c] : kFaces) {
    AddFacing(faces, corners[a], corners[b], corners[c], centre, color);
  }
}

// A cloud of leaves over the end of a bough, a big lump with one or two
// smaller ones heaped beside it and a little higher, each a little lighter or
// darker.
void AddCloud(std::vector<Face>& faces, Dice& dice, Vector3 centre,
              float radius, Color color) {
  AddLump(faces, dice, centre, radius, color);
  const int more = dice.Between(0.0f, 1.0f) < 0.55f ? 2 : 1;
  float way = dice.Between(0.0f, kTurn);
  for (int k = 0; k < more; ++k) {
    const float off = radius * dice.Between(0.45f, 0.7f);
    const Vector3 at = Vector3Add(
        centre, {std::cos(way) * off, radius * dice.Between(0.0f, 0.3f),
                 std::sin(way) * off});
    const float shade = dice.Between(0.9f, 1.1f);
    AddLump(faces, dice, at, radius * dice.Between(0.55f, 0.72f),
            {static_cast<unsigned char>(std::min(255.0f, color.r * shade)),
             static_cast<unsigned char>(std::min(255.0f, color.g * shade)),
             static_cast<unsigned char>(std::min(255.0f, color.b * shade)),
             color.a});
    way += kTurn / 2.0f + dice.Between(-0.9f, 0.9f);
  }
}

// How a tree grows. A forked tree's trunk splits at its top into two or three
// leaders, with a bough or two lower down, as the low-poly autumn tree's does,
// a spreading tree is short, with boughs reaching out wide and low, and a tall
// tree's long trunk splits near its top into leaders that keep close
// together.
enum class Habit { kForked, kSpreading, kTall };

// The end of a bough or of a twig, where a cloud of leaves sits, and how big.
struct Tip {
  Vector3 at;
  float size;
};

// How thick the trunk is up its height, from 0 at its foot to 1 at its top,
// as a share of its thickness at the foot above the flare, wide at the foot,
// where it flares, and thinning upward.
float Taper(float up) {
  return (1.0f - 0.62f * std::pow(std::clamp(up, 0.0f, 1.0f), 0.9f)) *
         (1.0f + 0.6f * std::exp(-up * 20.0f));
}

}  // namespace

std::vector<Face> GrowTree(uint32_t seed, float metres) {
  Dice dice(seed);
  std::vector<Face> faces;
  const Vector3 up{0.0f, 1.0f, 0.0f};
  // 0 for a tree of the usual size, up to 1 for the tallest giants, whose
  // trunks are longer and thicker for their height, with more boughs, and
  // more clouds of leaves, each smaller for its height.
  const float big = std::clamp((metres - 7.0f) / 23.0f, 0.0f, 1.0f);

  const float habit_roll = dice.Between(0.0f, 1.0f);
  const Habit habit = habit_roll < 0.5f    ? Habit::kForked
                      : habit_roll < 0.78f ? Habit::kSpreading
                                           : Habit::kTall;
  float leaves_roll = dice.Between(0.0f, 1.0f);
  const Leaves* leaves = &kLeaves.back();
  for (const Leaves& kind : kLeaves) {
    if (leaves_roll < kind.share) {
      leaves = &kind;
      break;
    }
    leaves_roll -= kind.share;
  }
  int cloud = static_cast<int>(dice.Between(0.0f, 3.0f));
  const auto next_color = [&] { return leaves->colors[cloud++ % 3]; };

  // The trunk, which leans a little, more so toward its top, and wobbles.
  const float lean_way = dice.Between(0.0f, kTurn);
  const Vector3 lean =
      Vector3Scale({std::cos(lean_way), 0.0f, std::sin(lean_way)},
                   dice.Between(0.02f, 0.07f));
  const float height = (habit == Habit::kSpreading ? dice.Between(0.36f, 0.44f)
                        : habit == Habit::kTall    ? dice.Between(0.6f, 0.68f)
                                                : dice.Between(0.46f, 0.54f)) +
                       0.06f * big;
  const std::array<float, 2> wobbles = {dice.Between(-0.015f, 0.015f),
                                        dice.Between(-0.015f, 0.015f)};
  // How it bends, from dice of its own. Most sweep over gently as they lean,
  // some kink one way low down and grow back the other, and a few bend out
  // hard at the foot, as on a slope, and then grow straight up. Big trees
  // bend less.
  Dice bends(seed * 2654435761u + 17u);
  const float bend = 1.0f - 0.5f * big;
  const float kind = bends.Between(0.0f, 1.0f);
  const float kink_way = lean_way + kTurn / 2.0f + bends.Between(-0.8f, 0.8f);
  const Vector3 kink_out{std::cos(kink_way), 0.0f, std::sin(kink_way)};
  const float sweep = bends.Between(0.6f, 1.6f);
  const float kink = kind < 0.55f ? 0.0f : bends.Between(0.03f, 0.06f);
  const float foot = kind < 0.85f ? 0.0f : bends.Between(0.05f, 0.1f);
  const Vector3 lean_out = Vector3Normalize({lean.x + 1e-6f, 0.0f, lean.z});
  // Closer together near the foot, where it flares, and the first piece
  // straight up, which keeps the foot level on the ground.
  constexpr std::array<float, 9> kUp = {0.0f,  0.04f, 0.12f, 0.25f, 0.4f,
                                        0.55f, 0.7f,  0.85f, 1.0f};
  std::vector<Vector3> trunk;
  for (std::size_t k = 0; k < kUp.size(); ++k) {
    const float t = kUp[k];
    if (k < 2) {
      trunk.push_back({0.0f, height * t, 0.0f});
      continue;
    }
    const float wobble = wobbles[0] * std::sin(PI * std::min(t * 1.5f, 1.0f)) +
                         wobbles[1] * std::sin(PI * t) * t;
    Vector3 at{sweep * lean.x * t * t + wobble, height * t,
               sweep * lean.z * t * t - wobble};
    at = Vector3Add(at, Vector3Scale(kink_out, bend * kink * std::sin(PI * t)));
    const float out = 1.0f - std::pow(1.0f - t, 4.0f);
    at = Vector3Add(at, Vector3Scale(lean_out, bend * foot * out));
    trunk.push_back(at);
  }
  const float base = dice.Between(0.034f, 0.046f) + 0.012f * big;
  const float trunk_turn = dice.Between(0.0f, kTurn);
  const Vector3 top = trunk.back();

  std::vector<Tip> tips;
  float way = dice.Between(0.0f, kTurn);
  // A bough from the trunk, `t` of the way up it, which sets off `tilt`
  // radians from straight up and bends upward, and now and then forks into a
  // twig, which carries a cloud of its own.
  const auto bough = [&](float t, float tilt, float length, float curl,
                         float tip, float twig_chance) {
    const Vector3 out{std::cos(way), 0.0f, std::sin(way)};
    const Vector3 setting = Vector3Add(Vector3Scale(up, std::cos(tilt)),
                                       Vector3Scale(out, std::sin(tilt)));
    const std::vector<Vector3> path =
        Grow(Along(trunk, t), setting, up, curl, length, 4);
    const float thick = base * Taper(t) * dice.Between(0.5f, 0.62f);
    const std::vector<float> radii = {thick, thick * 0.78f, thick * 0.6f,
                                      thick * 0.45f, thick * 0.32f};
    AddLimb(faces, path, radii, dice.Between(0.0f, kTurn), kBoughSides);
    tips.push_back({path.back(), tip});
    if (dice.Between(0.0f, 1.0f) < twig_chance) {
      const float fork = dice.Between(0.4f, 0.62f);
      const Vector3 from = Along(path, fork);
      const Vector3 heading =
          Vector3Normalize(Vector3Subtract(Along(path, fork + 0.1f), from));
      const float side = dice.Between(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
      const Vector3 across = Vector3CrossProduct(heading, up);
      const Vector3 twig_way =
          Vector3Add(Vector3Add(heading, Vector3Scale(up, 0.9f)),
                     Vector3Scale(across, side * dice.Between(0.5f, 0.9f)));
      const std::vector<Vector3> twig =
          Grow(from, twig_way, up, 0.3f, length * dice.Between(0.38f, 0.5f), 2);
      const float twig_thick = thick * (1.0f - 0.55f * fork) * 0.62f;
      AddLimb(faces, twig, {twig_thick, twig_thick * 0.65f, twig_thick * 0.35f},
              dice.Between(0.0f, kTurn), kTwigSides);
      tips.push_back({twig.back(), tip * dice.Between(0.62f, 0.78f)});
    }
    way += dice.Between(1.7f, 2.6f);
  };
  // A leader from the top of the trunk, which splits there, up and out.
  const auto leader = [&](float tilt, float length, float tip) {
    const Vector3 out{std::cos(way), 0.0f, std::sin(way)};
    const Vector3 setting = Vector3Add(Vector3Scale(up, std::cos(tilt)),
                                       Vector3Scale(out, std::sin(tilt)));
    const std::vector<Vector3> path = Grow(top, setting, up, 0.35f, length, 3);
    const float thick = base * Taper(1.0f) * dice.Between(0.78f, 0.9f);
    AddLimb(faces, path, {thick, thick * 0.72f, thick * 0.48f, thick * 0.28f},
            dice.Between(0.0f, kTurn), kBoughSides);
    tips.push_back({path.back(), tip});
  };

  const int more = static_cast<int>(std::lround(3.0f * big));
  const float leafy = 1.0f - 0.3f * big;
  switch (habit) {
    case Habit::kForked: {
      const int leaders = dice.Between(0.0f, 1.0f) < 0.65f ? 2 : 3;
      for (int k = 0; k < leaders; ++k) {
        leader(dice.Between(0.32f, 0.6f), dice.Between(0.16f, 0.24f),
               dice.Between(0.14f, 0.18f) * leafy);
        way += kTurn / static_cast<float>(leaders) + dice.Between(-0.4f, 0.4f) -
               dice.Between(1.7f, 2.6f) * 0.0f;
      }
      const int boughs = (dice.Between(0.0f, 1.0f) < 0.6f ? 1 : 2) + more;
      for (int k = 0; k < boughs; ++k) {
        bough(dice.Between(0.38f, 0.7f), dice.Between(0.9f, 1.15f),
              dice.Between(0.22f, 0.3f), 0.55f,
              dice.Between(0.11f, 0.14f) * leafy, 0.8f);
      }
      break;
    }
    case Habit::kSpreading: {
      leader(dice.Between(0.0f, 0.2f), dice.Between(0.08f, 0.12f),
             dice.Between(0.15f, 0.19f) * leafy);
      const int boughs = (dice.Between(0.0f, 1.0f) < 0.5f ? 3 : 4) + more;
      for (int k = 0; k < boughs; ++k) {
        bough(dice.Between(0.6f, 0.95f), dice.Between(0.95f, 1.2f),
              dice.Between(0.26f, 0.34f), 0.6f,
              dice.Between(0.13f, 0.17f) * leafy, 0.55f);
      }
      break;
    }
    case Habit::kTall: {
      const int leaders = dice.Between(0.0f, 1.0f) < 0.5f ? 2 : 3;
      for (int k = 0; k < leaders; ++k) {
        leader(dice.Between(0.2f, 0.38f), dice.Between(0.13f, 0.18f),
               dice.Between(0.13f, 0.16f) * leafy);
        way += kTurn / static_cast<float>(leaders) + dice.Between(-0.4f, 0.4f);
      }
      for (int k = 0; k < 1 + more; ++k) {
        bough(dice.Between(0.72f, 0.88f), dice.Between(0.85f, 1.05f),
              dice.Between(0.16f, 0.22f), 0.5f,
              dice.Between(0.1f, 0.13f) * leafy, 0.5f);
      }
      break;
    }
  }
  // The clouds of leaves sit over the ends, which reach into them from
  // below.
  for (const Tip& tip : tips) {
    AddCloud(faces, dice, Vector3Add(tip.at, {0.0f, tip.size * 0.35f, 0.0f}),
             tip.size, next_color());
  }

  // On the ground and a metre tall with its trunk, which stands on y = 0.
  float lowest = 0.0f;
  float tallest = top.y;
  for (const Face& face : faces) {
    lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
    tallest = std::max({tallest, face.a.y, face.b.y, face.c.y});
  }
  const float span = tallest - lowest;
  const float scale = 1.0f / span;
  const auto stand = [&](Vector3 at) {
    return Vector3{at.x / span, (at.y - lowest) / span, at.z / span};
  };
  // A tree whose leaves come lower than kClear grows bigger, up to twice its
  // size, and stands on a bare trunk of the rest, which makes it taller than
  // a metre, while its trunk grows as much thicker as it grew bigger.
  float lowest_leaves = 1.0f;
  for (Face& face : faces) {
    face = {.a = stand(face.a),
            .b = stand(face.b),
            .c = stand(face.c),
            .color = face.color};
    if (face.color.a != kBark.a) {
      lowest_leaves = std::min({lowest_leaves, face.a.y, face.b.y, face.c.y});
    }
  }
  const float clear = kClear / (kStretch * metres);
  const float grow =
      std::clamp(1.0f + 0.8f * (clear - lowest_leaves), 1.0f, 2.0f);
  const float lift = std::max(0.0f, clear - grow * lowest_leaves);
  for (Face& face : faces) {
    for (Vector3* at : {&face.a, &face.b, &face.c}) {
      *at = Vector3Scale(*at, grow);
      at->y += lift;
    }
  }

  // The trunk, from the ground, which flares at its foot, up to where the
  // boughs and the leaders leave it, and its roots.
  std::vector<Vector3> stem;
  if (lift > 0.0f) {
    for (const float share : {0.0f, 0.04f, 0.2f, 0.5f, 0.8f}) {
      stem.push_back({0.0f, lift * share, 0.0f});
    }
  }
  for (const Vector3& at : trunk) {
    const Vector3 placed = Vector3Scale(stand(at), grow);
    stem.push_back({placed.x, placed.y + lift, placed.z});
  }
  const float girth = base * scale * grow;
  const float stem_top = stem.back().y;
  std::vector<float> radii;
  radii.reserve(stem.size());
  for (const Vector3& at : stem) {
    radii.push_back(girth * Taper(at.y / stem_top));
  }
  std::vector<Face> wood;
  AddLimb(wood, stem, radii, trunk_turn, kTrunkSides);
  // Roots, three to five, which leave the foot of the trunk round it, arch
  // out and dive into the ground.
  const int roots = 3 + static_cast<int>(dice.Between(0.0f, 2.99f));
  float root_way = dice.Between(0.0f, kTurn);
  for (int k = 0; k < roots; ++k) {
    const Vector3 out{std::cos(root_way), 0.0f, std::sin(root_way)};
    const float reach = girth * dice.Between(2.0f, 2.8f);
    const float rise = girth * dice.Between(1.2f, 1.8f);
    const std::vector<Vector3> root = {
        Vector3Add(Vector3Scale(out, girth * 0.3f), {0.0f, rise, 0.0f}),
        Vector3Add(Vector3Scale(out, reach * 0.55f), {0.0f, rise * 0.4f, 0.0f}),
        Vector3Add(Vector3Scale(out, reach), {0.0f, -girth * 0.1f, 0.0f})};
    AddLimb(wood, root, {girth * 0.55f, girth * 0.36f, girth * 0.14f},
            dice.Between(0.0f, kTurn), kTwigSides);
    root_way += kTurn / static_cast<float>(roots) + dice.Between(-0.5f, 0.5f);
  }
  // What reaches under the ground is cut off at it.
  for (Face& face : wood) {
    face.a.y = std::max(face.a.y, 0.0f);
    face.b.y = std::max(face.b.y, 0.0f);
    face.c.y = std::max(face.c.y, 0.0f);
  }
  faces.insert(faces.begin(), wood.begin(), wood.end());
  return faces;
}

uint32_t TreeSeed(const Tree& tree) {
  return (std::bit_cast<uint32_t>(tree.x) * 73856093u) ^
         (std::bit_cast<uint32_t>(tree.z) * 19349663u);
}

Matrix TreeTransform(const Tree& tree, const Terrain& terrain, float metres) {
  return TreeTransformAt({tree.x, terrain.Height(tree.x, tree.z), tree.z},
                         tree.yaw, metres);
}

Matrix TreeTransformAt(Vector3 foot, float yaw, float metres) {
  return MatrixMultiply(
      MatrixMultiply(MatrixScale(metres, kStretch * metres, metres),
                     MatrixRotateY(yaw)),
      MatrixTranslate(foot.x, foot.y - kSunk, foot.z));
}

void AddWildFir(std::vector<Face>& faces, const world::Fir& fir,
                const Tree& tree, const Terrain& terrain) {
  world::Fir sized = fir;
  sized.set_height(fir.height() * tree.scale);
  sized.set_radius(fir.radius() * tree.scale);
  sized.set_bare(fir.bare() * tree.scale);
  const Frame frame = FrameAt(
      {tree.x, terrain.Height(tree.x, tree.z) - kSunk, tree.z}, tree.yaw);
  AddFir(faces, sized, frame, kSunk, TreeSeed(tree),
         std::max(0.0f, kClear - sized.bare()));
}

void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint) {
  for (const Face& face : faces) {
    triangles.Add(Vector3Transform(face.a, transform),
                  Vector3Transform(face.b, transform),
                  Vector3Transform(face.c, transform),
                  ColorTint(face.color, tint));
  }
}

}  // namespace nanommo
