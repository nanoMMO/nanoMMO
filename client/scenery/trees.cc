#include "client/scenery/trees.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/firs.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// In meters, how far down the trunk goes.
constexpr float kSunk = 0.3f;

constexpr float kStretch = 1.2f;

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// The alphas world.frag reads as bark and as leaves.
constexpr Color kBark{124, 88, 76, 253};
constexpr unsigned char kLeafy = 252;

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

constexpr int kTrunkSides = 7;
constexpr int kBoughSides = 5;
constexpr int kTwigSides = 4;

// splitmix32, the same on each computer.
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

struct Wood {
  Color color = kBark;
  Rind rind = Rind::kGrooved;
  int grooves = 4;
  // What the bark's lines are placed by at the start of the limb.
  float from = 0.0f;
};

void AddLimb(std::vector<Face>& faces, const std::vector<Vector3>& path,
             const std::vector<float>& radii, float turn, int sides,
             const Wood& wood) {
  const auto along = [&](std::size_t k) {
    const std::size_t from = k == 0 ? 0 : k - 1;
    const std::size_t to = std::min(k + 1, path.size() - 1);
    return Vector3Normalize(Vector3Subtract(path[to], path[from]));
  };
  // Turned as little as it can be, which keeps the sides from twisting.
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
  const auto grain = [&](int s, float at) {
    return BarkGrain(
        wood.rind,
        static_cast<float>(wood.grooves * s) / static_cast<float>(sides), at);
  };
  float low = wood.from;
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = Vector3Lerp(path[k], path[k + 1], 0.5f);
    const float high = low + Vector3Distance(path[k], path[k + 1]);
    for (int s = 0; s < sides; ++s) {
      const int next = (s + 1) % sides;
      AddFacing(faces, rings[k][s], rings[k][next], rings[k + 1][next], inside,
                wood.color,
                {grain(s, low), grain(s + 1, low), grain(s + 1, high)});
      AddFacing(faces, rings[k][s], rings[k + 1][next], rings[k + 1][s], inside,
                wood.color,
                {grain(s, low), grain(s + 1, high), grain(s, high)});
    }
    low = high;
  }
  const Vector3 tip = Vector3Add(
      path.back(), Vector3Scale(along(path.size() - 1), radii.back()));
  for (int s = 0; s < sides; ++s) {
    AddFacing(faces, rings.back()[s], rings.back()[(s + 1) % sides], tip,
              path.back(), wood.color,
              {grain(s, low), grain(s + 1, low), grain(s, low + radii.back())});
  }
}

// The bend is the share of the way toward it over the whole length.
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

Vector3 Along(const std::vector<Vector3>& path, float share) {
  const float at = share * static_cast<float>(path.size() - 1);
  const auto k = std::min(static_cast<std::size_t>(at), path.size() - 2);
  return Vector3Lerp(path[k], path[k + 1], at - static_cast<float>(k));
}

// Of a lump of leaves, as shares of the radius.
struct Build {
  float tall_least = 0.72f;
  float tall_most = 0.88f;
  // Below the middle.
  float belly = 0.32f;
  // Along, for 1 across.
  float long_most = 1.4f;
};

// The faces of a crown and the clumps that they're of.
struct Leafy {
  std::vector<Face>& faces;
  std::vector<LeafClump>& clumps;
};

void AddLump(const Leafy& crown, Dice& dice, Vector3 centre, float radius,
             Color color, const Build& build = {}) {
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
  // For Face::grain, 1 for the corners of the widest ring.
  static constexpr std::array<float, 12> kHems{
      0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  const float long_way = dice.Between(1.1f, build.long_most);
  const float short_way = dice.Between(0.95f, 1.15f);
  const float tall = dice.Between(build.tall_least, build.tall_most);
  const float turn = dice.Between(0.0f, kTurn);
  std::array<Vector3, 12> corners{};
  for (std::size_t i = 0; i < kCorners.size(); ++i) {
    Vector3 at = Vector3Scale(Vector3Normalize(kCorners[i]),
                              radius * dice.Between(0.82f, 1.02f));
    const float y = at.y < 0.0f ? at.y * build.belly : at.y * tall;
    at = Vector3RotateByAxisAngle({at.x * long_way, y, at.z * short_way},
                                  {0.0f, 1.0f, 0.0f}, turn);
    corners[i] = Vector3Add(centre, at);
  }
  for (const auto& [a, b, c] : kFaces) {
    AddFacing(crown.faces, corners[a], corners[b], corners[c], centre, color,
              {Vector2{kHems[a], 0.0f}, Vector2{kHems[b], 0.0f},
               Vector2{kHems[c], 0.0f}});
  }
  crown.clumps.push_back(
      {.middle = centre,
       .reach = {radius * long_way, radius * tall, radius * short_way},
       .belly = radius * build.belly,
       .turn = turn,
       .color = color});
}

void AddCloud(const Leafy& crown, Dice& dice, Vector3 centre, float radius,
              Color color) {
  AddLump(crown, dice, centre, radius, color);
  const int more = dice.Between(0.0f, 1.0f) < 0.55f ? 2 : 1;
  float way = dice.Between(0.0f, kTurn);
  for (int k = 0; k < more; ++k) {
    const float off = radius * dice.Between(0.45f, 0.7f);
    const Vector3 at = Vector3Add(
        centre, {std::cos(way) * off, radius * dice.Between(0.0f, 0.3f),
                 std::sin(way) * off});
    const float shade = dice.Between(0.9f, 1.1f);
    AddLump(crown, dice, at, radius * dice.Between(0.55f, 0.72f),
            {static_cast<unsigned char>(std::min(255.0f, color.r * shade)),
             static_cast<unsigned char>(std::min(255.0f, color.g * shade)),
             static_cast<unsigned char>(std::min(255.0f, color.b * shade)),
             color.a});
    way += kTurn / 2.0f + dice.Between(-0.9f, 0.9f);
  }
}

enum class Habit { kForked, kSpreading, kTall, kAiry };

// A species with a crown of a shape has the limbs that carry it.
Habit HabitOf(float roll, world::Broadleaf::Crown crown) {
  switch (crown) {
    case world::Broadleaf::DOME:
      return Habit::kSpreading;
    case world::Broadleaf::COLUMN:
      return Habit::kTall;
    case world::Broadleaf::SPRAYS:
      return Habit::kAiry;
    default:
      return roll < 0.5f    ? Habit::kForked
             : roll < 0.78f ? Habit::kSpreading
                            : Habit::kTall;
  }
}

const Leaves& LeavesOf(float roll) {
  for (const Leaves& kind : kLeaves) {
    if (roll < kind.share) {
      return kind;
    }
    roll -= kind.share;
  }
  return kLeaves.back();
}

struct Tip {
  Vector3 at;
  float size;
};

// From 0 at the foot to 1 at the top.
float Taper(float up) {
  return 1.0f - 0.62f * std::pow(std::clamp(up, 0.0f, 1.0f), 0.9f);
}

// In the units of the model until StandUp().
struct Trunk {
  std::vector<Vector3> path;
  // Radius of the foot.
  float base = 0.0f;
  float turn = 0.0f;
};

// `big` is 0 for a tree of the usual size, up to 1 for the tallest giants.
Trunk GrowTrunk(uint32_t seed, Dice& dice, Habit habit, float big) {
  const float lean_way = dice.Between(0.0f, kTurn);
  const Vector3 lean =
      Vector3Scale({std::cos(lean_way), 0.0f, std::sin(lean_way)},
                   dice.Between(0.02f, 0.07f));
  const float height = (habit == Habit::kSpreading ? dice.Between(0.36f, 0.44f)
                        : habit == Habit::kTall || habit == Habit::kAiry
                            ? dice.Between(0.6f, 0.68f)
                            : dice.Between(0.46f, 0.54f)) +
                       0.06f * big;
  const std::array<float, 2> wobbles = {dice.Between(-0.015f, 0.015f),
                                        dice.Between(-0.015f, 0.015f)};
  Dice bends(seed * 2654435761u + 17u);
  const float bend = 1.0f - 0.5f * big;
  const float shape = bends.Between(0.0f, 1.0f);
  const float kink_way = lean_way + kTurn / 2.0f + bends.Between(-0.8f, 0.8f);
  const Vector3 kink_out{std::cos(kink_way), 0.0f, std::sin(kink_way)};
  const float sweep = bends.Between(0.6f, 1.6f);
  const float kink = shape < 0.55f ? 0.0f : bends.Between(0.03f, 0.06f);
  const float foot = shape < 0.85f ? 0.0f : bends.Between(0.05f, 0.1f);
  const Vector3 lean_out = Vector3Normalize({lean.x + 1e-6f, 0.0f, lean.z});
  constexpr std::array<float, 9> kUp = {0.0f,  0.04f, 0.12f, 0.25f, 0.4f,
                                        0.55f, 0.7f,  0.85f, 1.0f};
  std::vector<Vector3> path;
  for (std::size_t k = 0; k < kUp.size(); ++k) {
    const float t = kUp[k];
    if (k < 2) {
      path.push_back({0.0f, height * t, 0.0f});
      continue;
    }
    const float wobble = wobbles[0] * std::sin(PI * std::min(t * 1.5f, 1.0f)) +
                         wobbles[1] * std::sin(PI * t) * t;
    Vector3 at{sweep * lean.x * t * t + wobble, height * t,
               sweep * lean.z * t * t - wobble};
    at = Vector3Add(at, Vector3Scale(kink_out, bend * kink * std::sin(PI * t)));
    const float out = 1.0f - std::pow(1.0f - t, 4.0f);
    at = Vector3Add(at, Vector3Scale(lean_out, bend * foot * out));
    path.push_back(at);
  }
  const float base = (dice.Between(0.034f, 0.046f) + 0.012f * big) *
                     (habit == Habit::kAiry ? 0.72f : 1.0f);
  return {
      .path = std::move(path), .base = base, .turn = dice.Between(0.0f, kTurn)};
}

// Adds the limbs of a tree to the trunk, one after another round it, and keeps
// where they end for the leaves.
class Crown {
 public:
  Crown(Dice& dice, const Trunk& trunk, const Wood& bark, float metres,
        std::vector<Face>& faces)
      : dice_(dice),
        trunk_(trunk),
        bark_(bark),
        metres_(metres),
        faces_(faces),
        way_(dice.Between(0.0f, kTurn)) {}

  // t is the share of the way up, and tilt is in radians from straight up.
  void Bough(float t, float tilt, float length, float curl, float tip,
             float twig_chance) {
    const Vector3 out{std::cos(way_), 0.0f, std::sin(way_)};
    const Vector3 setting = Vector3Add(Vector3Scale(kUp, std::cos(tilt)),
                                       Vector3Scale(out, std::sin(tilt)));
    const std::vector<Vector3> path =
        Grow(Along(trunk_.path, t), setting, kUp, curl, length, 4);
    const float thick = trunk_.base * Taper(t) * dice_.Between(0.5f, 0.62f);
    const std::vector<float> radii = {thick, thick * 0.78f, thick * 0.6f,
                                      thick * 0.45f, thick * 0.32f};
    AddLimb(faces_, path, radii, dice_.Between(0.0f, kTurn), kBoughSides,
            WoodOf(thick));
    tips_.push_back({path.back(), tip});
    if (dice_.Between(0.0f, 1.0f) < twig_chance) {
      const float fork = dice_.Between(0.4f, 0.62f);
      const Vector3 from = Along(path, fork);
      const Vector3 heading =
          Vector3Normalize(Vector3Subtract(Along(path, fork + 0.1f), from));
      const float side = dice_.Between(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
      const Vector3 across = Vector3CrossProduct(heading, kUp);
      const Vector3 twig_way =
          Vector3Add(Vector3Add(heading, Vector3Scale(kUp, 0.9f)),
                     Vector3Scale(across, side * dice_.Between(0.5f, 0.9f)));
      const std::vector<Vector3> twig = Grow(
          from, twig_way, kUp, 0.3f, length * dice_.Between(0.38f, 0.5f), 2);
      const float twig_thick = thick * (1.0f - 0.55f * fork) * 0.62f;
      AddLimb(faces_, twig,
              {twig_thick, twig_thick * 0.65f, twig_thick * 0.35f},
              dice_.Between(0.0f, kTurn), kTwigSides, WoodOf(twig_thick));
      tips_.push_back({twig.back(), tip * dice_.Between(0.62f, 0.78f)});
    }
    way_ += dice_.Between(1.7f, 2.6f);
  }

  // Goes on from the top of the trunk.
  void Leader(float tilt, float length, float tip) {
    const Vector3 out{std::cos(way_), 0.0f, std::sin(way_)};
    const Vector3 setting = Vector3Add(Vector3Scale(kUp, std::cos(tilt)),
                                       Vector3Scale(out, std::sin(tilt)));
    const std::vector<Vector3> path =
        Grow(trunk_.path.back(), setting, kUp, 0.35f, length, 3);
    const float thick = trunk_.base * Taper(1.0f) * dice_.Between(0.78f, 0.9f);
    AddLimb(faces_, path, {thick, thick * 0.72f, thick * 0.48f, thick * 0.28f},
            dice_.Between(0.0f, kTurn), kBoughSides, WoodOf(thick));
    tips_.push_back({path.back(), tip});
  }

  void Turn(float by) { way_ += by; }

  const std::vector<Tip>& tips() const { return tips_; }

 private:
  static constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};

  // Limbs start far enough along the bark for the moss of the trunk's foot to
  // stay off them.
  const Wood& WoodOf(float thick) {
    constexpr float kOff = 12.0f;
    bark_.grooves = GroovesOf(thick * metres_);
    bark_.from += kOff / metres_;
    return bark_;
  }

  Dice& dice_;
  const Trunk& trunk_;
  Wood bark_;
  float metres_;
  std::vector<Face>& faces_;
  float way_;
  std::vector<Tip> tips_;
};

void GrowCrown(Crown& crown, Dice& dice, Habit habit, float big) {
  const int more = static_cast<int>(std::lround(3.0f * big));
  const float leafy = 1.0f - 0.3f * big;
  switch (habit) {
    case Habit::kForked: {
      const int leaders = dice.Between(0.0f, 1.0f) < 0.65f ? 2 : 3;
      for (int k = 0; k < leaders; ++k) {
        crown.Leader(dice.Between(0.32f, 0.6f), dice.Between(0.16f, 0.24f),
                     dice.Between(0.14f, 0.18f) * leafy);
        crown.Turn(kTurn / static_cast<float>(leaders) +
                   dice.Between(-0.4f, 0.4f) - dice.Between(1.7f, 2.6f) * 0.0f);
      }
      const int boughs = (dice.Between(0.0f, 1.0f) < 0.6f ? 1 : 2) + more;
      for (int k = 0; k < boughs; ++k) {
        crown.Bough(dice.Between(0.38f, 0.7f), dice.Between(0.9f, 1.15f),
                    dice.Between(0.22f, 0.3f), 0.55f,
                    dice.Between(0.11f, 0.14f) * leafy, 0.8f);
      }
      break;
    }
    case Habit::kSpreading: {
      crown.Leader(dice.Between(0.0f, 0.2f), dice.Between(0.08f, 0.12f),
                   dice.Between(0.15f, 0.19f) * leafy);
      const int boughs = (dice.Between(0.0f, 1.0f) < 0.5f ? 3 : 4) + more;
      for (int k = 0; k < boughs; ++k) {
        crown.Bough(dice.Between(0.6f, 0.95f), dice.Between(0.95f, 1.2f),
                    dice.Between(0.26f, 0.34f), 0.6f,
                    dice.Between(0.13f, 0.17f) * leafy, 0.55f);
      }
      break;
    }
    case Habit::kTall: {
      const int leaders = dice.Between(0.0f, 1.0f) < 0.5f ? 2 : 3;
      for (int k = 0; k < leaders; ++k) {
        crown.Leader(dice.Between(0.2f, 0.38f), dice.Between(0.13f, 0.18f),
                     dice.Between(0.13f, 0.16f) * leafy);
        crown.Turn(kTurn / static_cast<float>(leaders) +
                   dice.Between(-0.4f, 0.4f));
      }
      for (int k = 0; k < 1 + more; ++k) {
        crown.Bough(dice.Between(0.72f, 0.88f), dice.Between(0.85f, 1.05f),
                    dice.Between(0.16f, 0.22f), 0.5f,
                    dice.Between(0.1f, 0.13f) * leafy, 0.5f);
      }
      break;
    }
    case Habit::kAiry: {
      crown.Leader(dice.Between(0.0f, 0.12f), dice.Between(0.2f, 0.28f),
                   dice.Between(0.1f, 0.12f) * leafy);
      const int boughs = 5 + more;
      for (int k = 0; k < boughs; ++k) {
        const float up = static_cast<float>(k) / static_cast<float>(boughs - 1);
        crown.Bough(std::lerp(0.5f, 0.98f, up), dice.Between(0.6f, 0.85f),
                    std::lerp(0.26f, 0.17f, up) * dice.Between(0.9f, 1.1f),
                    0.25f, dice.Between(0.1f, 0.13f) * leafy, 0.35f);
      }
      break;
    }
  }
}

// Lumps round a middle over the limbs, in two rings with one on top.
void AddDome(const Leafy& crown, Dice& dice, const std::vector<Tip>& tips,
             const std::function<Color()>& color) {
  constexpr Build kRound{
      .tall_least = 0.85f, .tall_most = 1.0f, .belly = 0.4f, .long_most = 1.2f};
  Vector3 middle{};
  float across = 0.0f;
  for (const Tip& tip : tips) {
    middle = Vector3Add(middle, Vector3Scale(tip.at, 1.0f / tips.size()));
  }
  for (const Tip& tip : tips) {
    across =
        std::max(across, std::hypot(tip.at.x - middle.x, tip.at.z - middle.z));
    AddLump(crown, dice, tip.at, tip.size * dice.Between(1.0f, 1.2f), color(),
            kRound);
  }
  across = std::clamp(across, 0.2f, 0.34f);
  float way = dice.Between(0.0f, kTurn);
  constexpr int kLow = 5;
  constexpr int kHigh = 3;
  for (int k = 0; k < kLow + kHigh + 1; ++k) {
    const bool low = k < kLow;
    const bool top = k == kLow + kHigh;
    const float out = top ? 0.0f : across * (low ? 0.8f : 0.42f);
    const float up = across * (top ? 0.95f : low ? 0.12f : 0.62f);
    const float size =
        across * (low ? dice.Between(0.62f, 0.78f) : dice.Between(0.56f, 0.7f));
    AddLump(crown, dice,
            Vector3Add(middle, {std::cos(way) * out,
                                up + across * dice.Between(-0.08f, 0.08f),
                                std::sin(way) * out}),
            size, color(), kRound);
    way += kTurn / static_cast<float>(low ? kLow : kHigh) +
           dice.Between(-0.25f, 0.25f);
  }
}

// Lumps up the middle, widest a third of the way.
void AddColumn(const Leafy& crown, Dice& dice, const Trunk& trunk,
               const std::function<Color()>& color) {
  constexpr Build kUpright{.tall_least = 1.25f,
                           .tall_most = 1.5f,
                           .belly = 0.9f,
                           .long_most = 1.15f};
  constexpr int kLumps = 9;
  const Vector3 from = Along(trunk.path, 0.78f);
  const float tall = dice.Between(0.6f, 0.76f);
  const float wide = dice.Between(0.12f, 0.145f);
  float way = dice.Between(0.0f, kTurn);
  for (int k = 0; k < kLumps; ++k) {
    const float up = static_cast<float>(k) / static_cast<float>(kLumps - 1);
    const float girth = wide * (0.68f + 1.4f * up - 1.62f * up * up);
    const float off = 0.42f * girth;
    AddLump(
        crown, dice,
        Vector3Add(from, {std::cos(way) * off, tall * up, std::sin(way) * off}),
        girth, color(), kUpright);
    way += dice.Between(1.9f, 2.6f);
  }
}

// Two or three small lumps at a limb's end, the lower ones further out.
void AddSprays(const Leafy& crown, Dice& dice, const std::vector<Tip>& tips,
               const std::function<Color()>& color) {
  constexpr Build kLoose{.tall_least = 0.7f, .tall_most = 1.0f, .belly = 0.6f};
  for (const Tip& tip : tips) {
    AddLump(crown, dice, tip.at, tip.size * dice.Between(0.72f, 0.88f), color(),
            kLoose);
    const int more = dice.Between(0.0f, 1.0f) < 0.6f ? 2 : 1;
    float way = std::atan2(tip.at.z, tip.at.x) + dice.Between(-0.8f, 0.8f);
    for (int k = 0; k < more; ++k) {
      const float off = tip.size * dice.Between(0.8f, 1.15f);
      AddLump(crown, dice,
              Vector3Add(tip.at, {std::cos(way) * off,
                                  tip.size * dice.Between(-0.75f, 0.35f),
                                  std::sin(way) * off}),
              tip.size * dice.Between(0.45f, 0.62f), color(), kLoose);
      way += dice.Between(1.6f, 2.8f);
    }
  }
}

// Takes a tree from the units it grew in to a meter tall on y = 0.
struct Standing {
  float lowest = 0.0f;
  float span = 1.0f;
  float scale = 1.0f;
  float grow = 1.0f;
  float lift = 0.0f;

  Vector3 Stand(Vector3 at) const {
    return {at.x / span, (at.y - lowest) / span, at.z / span};
  }
};

// Under `clear`, a tree grows up to twice the size, and then a bare trunk.
Standing StandUp(std::vector<Face>& faces, const Trunk& trunk, float metres,
                 float clear) {
  float lowest = 0.0f;
  float tallest = trunk.path.back().y;
  for (const Face& face : faces) {
    lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
    tallest = std::max({tallest, face.a.y, face.b.y, face.c.y});
  }
  Standing tree{.lowest = lowest, .span = tallest - lowest};
  tree.scale = 1.0f / tree.span;
  float lowest_leaves = 1.0f;
  for (Face& face : faces) {
    face = {.a = tree.Stand(face.a),
            .b = tree.Stand(face.b),
            .c = tree.Stand(face.c),
            .color = face.color,
            .grain = face.grain};
    if (face.color.a != kBark.a) {
      lowest_leaves = std::min({lowest_leaves, face.a.y, face.b.y, face.c.y});
    }
  }
  const float wanted = clear / (kStretch * metres);
  tree.grow = std::clamp(1.0f + 0.8f * (wanted - lowest_leaves), 1.0f, 2.0f);
  tree.lift = std::max(0.0f, wanted - tree.grow * lowest_leaves);
  for (Face& face : faces) {
    for (Vector3* at : {&face.a, &face.b, &face.c}) {
      *at = Vector3Scale(*at, tree.grow);
      at->y += tree.lift;
    }
    for (Vector2& at : face.grain) {
      at.y *= tree.scale * tree.grow * metres;
    }
  }
  return tree;
}

// Puts the trunk and the roots before the other faces.
Butt AddTrunk(std::vector<Face>& faces, uint32_t seed, const Trunk& trunk,
              const Standing& tree, Wood bark, float metres) {
  // The foot's sizes are in meters, and the model is a meter tall.
  const float girth = trunk.base * tree.scale * tree.grow;
  const Butt butt =
      BroadleafButt(seed, girth * metres,
                    Terrain::TrunkReach({.scale = metres / kTreeHeight}));
  const float tall = kStretch * metres;
  std::vector<Vector3> stem;
  for (const float height :
       {-kSunk, 0.35f * butt.girth, 0.9f * butt.girth, 2.0f * butt.girth}) {
    stem.push_back({0.0f, height / tall, 0.0f});
  }
  const float flared = stem.back().y + 0.8f * butt.girth / tall;
  for (const float share : {0.5f, 0.8f}) {
    if (tree.lift * share > flared) {
      stem.push_back({0.0f, tree.lift * share, 0.0f});
    }
  }
  for (const Vector3& at : trunk.path) {
    const Vector3 placed = Vector3Scale(tree.Stand(at), tree.grow);
    if (placed.y + tree.lift > flared) {
      stem.push_back({placed.x, placed.y + tree.lift, placed.z});
    }
  }
  const float stem_top = stem.back().y;
  std::vector<float> radii;
  radii.reserve(stem.size());
  for (const Vector3& at : stem) {
    radii.push_back(Taper(at.y / stem_top) * FlaredAt(butt, at.y * tall) /
                    metres);
  }
  std::vector<Face> wood;
  bark.grooves = GroovesOf(butt.girth);
  bark.from = -kSunk / tall;
  AddLimb(wood, stem, radii, trunk.turn, kTrunkSides, bark);
  for (Face& face : wood) {
    for (Vector2& at : face.grain) {
      at.y *= tall;
    }
  }
  const std::size_t roots = wood.size();
  AddRoots(wood, butt, bark.color, bark.rind);
  for (std::size_t k = roots; k < wood.size(); ++k) {
    for (Vector3* at : {&wood[k].a, &wood[k].b, &wood[k].c}) {
      *at = {at->x / metres, at->y / tall, at->z / metres};
    }
  }
  faces.insert(faces.begin(), wood.begin(), wood.end());
  return butt;
}

// Takes the clumps along to where StandUp() put the faces.
void StandUp(std::vector<LeafClump>& clumps, const Standing& tree) {
  const float size = tree.scale * tree.grow;
  for (LeafClump& clump : clumps) {
    clump.middle = Vector3Scale(tree.Stand(clump.middle), tree.grow);
    clump.middle.y += tree.lift;
    clump.reach = Vector3Scale(clump.reach, size);
    clump.belly *= size;
  }
}

// In meters. The leaves of a loose crown are small and those of a dome large.
float LeafOf(world::Broadleaf::Crown crown) {
  switch (crown) {
    case world::Broadleaf::DOME:
      return 0.6f;
    case world::Broadleaf::COLUMN:
      return 0.46f;
    case world::Broadleaf::SPRAYS:
      return 0.42f;
    default:
      return 0.54f;
  }
}

}  // namespace

GrownTree GrowTree(uint32_t seed, float metres, const world::Broadleaf& kind,
                   float clear) {
  Dice dice(seed);
  std::vector<Face> faces;
  const float big = std::clamp((metres - 7.0f) / 23.0f, 0.0f, 1.0f);
  const Habit habit = HabitOf(dice.Between(0.0f, 1.0f), kind.crown());
  const Leaves& leaves = LeavesOf(dice.Between(0.0f, 1.0f));
  int cloud = static_cast<int>(dice.Between(0.0f, 3.0f));

  const Trunk trunk = GrowTrunk(seed, dice, habit, big);
  const Wood bark{
      .color = kind.has_trunk() ? ColorOf(kind.trunk(), kBark.a) : kBark,
      .rind = RindOf(kind.bark(), Rind::kGrooved)};
  Crown crown(dice, trunk, bark, metres, faces);
  GrowCrown(crown, dice, habit, big);
  const auto color = [&] {
    const int nth = cloud++;
    return kind.leaves().empty()
               ? leaves.colors[nth % 3]
               : ColorOf(kind.leaves(nth % kind.leaves_size()), kLeafy);
  };
  std::vector<LeafClump> clumps;
  const Leafy leafy{.faces = faces, .clumps = clumps};
  if (kind.leafless()) {
    // Trunk and limbs alone.
  } else if (kind.crown() == world::Broadleaf::DOME) {
    AddDome(leafy, dice, crown.tips(), color);
  } else if (kind.crown() == world::Broadleaf::COLUMN) {
    AddColumn(leafy, dice, trunk, color);
  } else if (kind.crown() == world::Broadleaf::SPRAYS) {
    AddSprays(leafy, dice, crown.tips(), color);
  } else {
    for (const Tip& tip : crown.tips()) {
      const Color own = color();
      AddCloud(leafy, dice, Vector3Add(tip.at, {0.0f, tip.size * 0.35f, 0.0f}),
               tip.size, own);
    }
  }

  const Standing tree = StandUp(faces, trunk, metres, clear);
  StandUp(clumps, tree);
  const Butt butt = AddTrunk(faces, seed, trunk, tree, bark, metres);
  return {.faces = std::move(faces),
          .butt = butt,
          .clumps = std::move(clumps),
          .leaf = LeafOf(kind.crown())};
}

Matrix TreeTransformAt(Vector3 foot, float yaw, float metres) {
  return MatrixMultiply(
      MatrixMultiply(MatrixScale(metres, kStretch * metres, metres),
                     MatrixRotateY(yaw)),
      MatrixTranslate(foot.x, foot.y, foot.z));
}

void Plant(GrownTree& tree, Vector3 foot, float yaw, float metres) {
  const Matrix transform = TreeTransformAt(foot, yaw, metres);
  for (Face& face : tree.faces) {
    for (Vector3* corner : {&face.a, &face.b, &face.c}) {
      *corner = Vector3Transform(*corner, transform);
    }
  }
  const float tall = kStretch * metres;
  for (LeafClump& clump : tree.clumps) {
    clump.middle = Vector3Transform(clump.middle, transform);
    clump.reach = Vector3Multiply(clump.reach, {metres, tall, metres});
    clump.belly *= tall;
    clump.turn += yaw;
  }
}

GrownTree GrowWildTree(const world::Wild& wild, const Tree& tree,
                       const Terrain& terrain) {
  const Vector3 at{tree.x, terrain.Height(tree.x, tree.z), tree.z};
  GrownTree grown;
  if (wild.has_fir()) {
    world::Fir sized = wild.fir();
    sized.set_height(sized.height() * tree.scale);
    sized.set_radius(sized.radius() * tree.scale);
    sized.set_bare(sized.bare() * tree.scale);
    Dressing fir = AddFir(grown.faces, sized, FrameAt(at, tree.yaw), 0.0f,
                          Terrain::TrunkReach(tree), tree.seed,
                          std::max(0.0f, kWildClear - sized.bare()));
    grown.butt = fir.butt;
    grown.clumps = std::move(fir.tiers);
    grown.leaf = SprayOf(sized);
  } else {
    const float metres = wild.broadleaf().height() * tree.scale;
    grown = GrowTree(tree.seed, metres, wild.broadleaf());
    Plant(grown, at, tree.yaw, metres);
    grown.butt.yaw = tree.yaw;
  }
  LayDown(grown.faces, at, grown.butt, terrain);
  return grown;
}

Triangles::Ball CrownOf(const std::vector<Face>& faces, const Matrix& transform,
                        Color tint) {
  // The middle of a crown is a third of the way up.
  Vector3 sum{};
  Vector3 paint{};
  float lowest = 1e9f;
  float highest = -1e9f;
  int leaves = 0;
  for (const Face& face : faces) {
    if (face.color.a != kLeafy) {
      continue;
    }
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      const Vector3 at = Vector3Transform(corner, transform);
      sum = Vector3Add(sum, at);
      lowest = std::min(lowest, at.y);
      highest = std::max(highest, at.y);
    }
    const Color color = ColorTint(face.color, tint);
    paint = Vector3Add(
        paint, {static_cast<float>(color.r), static_cast<float>(color.g),
                static_cast<float>(color.b)});
    ++leaves;
  }
  Triangles::Ball crown;
  if (leaves > 0) {
    const float corners = 3.0f * static_cast<float>(leaves);
    crown.middle = {sum.x / corners, std::lerp(lowest, highest, 0.33f),
                    sum.z / corners};
    const auto mean = [&](float channel) {
      return static_cast<unsigned char>(
          std::lround(channel / static_cast<float>(leaves)));
    };
    crown.color = {mean(paint.x), mean(paint.y), mean(paint.z), kLeafy};
  }
  return crown;
}

Leafage LeafageOf(const GrownTree& tree, Color tint) {
  Leafage leafage{.clumps = tree.clumps,
                  .leaf = tree.leaf,
                  .crown = CrownOf(tree.faces, MatrixIdentity(), tint)};
  for (LeafClump& clump : leafage.clumps) {
    clump.color = ColorTint(clump.color, tint);
  }
  return leafage;
}

void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint) {
  const Triangles::Ball crown = CrownOf(faces, transform, tint);
  for (const Face& face : faces) {
    const Vector3 a = Vector3Transform(face.a, transform);
    const Vector3 b = Vector3Transform(face.b, transform);
    const Vector3 c = Vector3Transform(face.c, transform);
    const Color color = ColorTint(face.color, tint);
    if (face.color.a == kLeafy) {
      triangles.Add(a, b, c, color, crown);
      const auto& [at_a, at_b, at_c] = face.grain;
      triangles.Hem({at_a.x > 0.0f, at_b.x > 0.0f, at_c.x > 0.0f});
    } else {
      triangles.Add(a, b, c, color);
      if (face.grain[0].x > 0.0f) {
        triangles.Grain(face.grain);
      }
    }
  }
}

}  // namespace nanommo
