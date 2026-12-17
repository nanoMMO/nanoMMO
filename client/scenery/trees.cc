#include "client/scenery/trees.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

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

// The colours of the model the trees were once, which each land's look tints.
// Their alphas mark them as bark, which the shader furrows, and as leaves,
// which it gives a rim of light.
constexpr Color kBark{162, 110, 83, 253};
constexpr Color kDarkLeaves{93, 108, 58, 252};
constexpr Color kLightLeaves{143, 160, 81, 252};

// How many sides a trunk or a branch has.
constexpr int kSides = 5;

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

// A trunk or a branch along the path, as thick as the radii at its points,
// closed in a point at its end.
void AddLimb(std::vector<Face>& faces, const std::vector<Vector3>& path,
             const std::vector<float>& radii, float turn) {
  const auto along = [&](std::size_t k) {
    const std::size_t from = k == 0 ? 0 : k - 1;
    const std::size_t to = std::min(k + 1, path.size() - 1);
    return Vector3Normalize(Vector3Subtract(path[to], path[from]));
  };
  // Each ring square to the limb where it is, turned as little as it can be
  // from the one before, so that its sides don't twist.
  Vector3 side = Vector3CrossProduct(along(0), {0.0f, 1.0f, 0.0f});
  if (Vector3Length(side) < 0.1f) {
    side = Vector3CrossProduct(along(0), {1.0f, 0.0f, 0.0f});
  }
  side = Vector3RotateByAxisAngle(Vector3Normalize(side), along(0), turn);
  std::vector<std::array<Vector3, kSides>> rings;
  for (std::size_t k = 0; k < path.size(); ++k) {
    const Vector3 forward = along(k);
    side = Vector3Normalize(Vector3Subtract(
        side, Vector3Scale(forward, Vector3DotProduct(side, forward))));
    const Vector3 other = Vector3CrossProduct(forward, side);
    std::array<Vector3, kSides> ring{};
    for (int s = 0; s < kSides; ++s) {
      const float angle = kTurn * static_cast<float>(s) / kSides;
      ring[s] = Vector3Add(
          path[k], Vector3Add(Vector3Scale(side, std::cos(angle) * radii[k]),
                              Vector3Scale(other, std::sin(angle) * radii[k])));
    }
    rings.push_back(ring);
  }
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = Vector3Lerp(path[k], path[k + 1], 0.5f);
    for (int s = 0; s < kSides; ++s) {
      const int next = (s + 1) % kSides;
      AddFacing(faces, rings[k][s], rings[k][next], rings[k + 1][next], inside,
                kBark);
      AddFacing(faces, rings[k][s], rings[k + 1][next], rings[k + 1][s], inside,
                kBark);
    }
  }
  const Vector3 tip = Vector3Add(
      path.back(), Vector3Scale(along(path.size() - 1), radii.back()));
  for (int s = 0; s < kSides; ++s) {
    AddFacing(faces, rings.back()[s], rings.back()[(s + 1) % kSides], tip,
              path.back(), kBark);
  }
}

// A clump of leaves, a ball of twenty faces, knobbly, wider than it's tall,
// and longer one way than the other.
void AddClump(std::vector<Face>& faces, Dice& dice, Vector3 centre,
              float radius, Color color) {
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
  const float long_way = dice.Between(1.1f, 1.45f);
  const float short_way = dice.Between(0.95f, 1.15f);
  const float tall = dice.Between(0.8f, 1.0f);
  const float turn = dice.Between(0.0f, kTurn);
  std::array<Vector3, 12> corners{};
  for (std::size_t i = 0; i < kCorners.size(); ++i) {
    Vector3 at = Vector3Scale(Vector3Normalize(kCorners[i]),
                              radius * dice.Between(0.85f, 1.12f));
    at = Vector3RotateByAxisAngle(
        {at.x * long_way, at.y * tall, at.z * short_way}, {0.0f, 1.0f, 0.0f},
        turn);
    corners[i] = Vector3Add(centre, at);
  }
  for (const auto& [a, b, c] : kFaces) {
    AddFacing(faces, corners[a], corners[b], corners[c], centre, color);
  }
}

}  // namespace

std::vector<Face> GrowTree(uint32_t seed, float metres) {
  Dice dice(seed);
  std::vector<Face> faces;
  const Vector3 up{0.0f, 1.0f, 0.0f};
  // 0 for a tree of the usual size, up to 1 for the tallest giants, whose
  // trunks are longer and thicker for their height, with more branches,
  // higher up, and more clumps of leaves, each smaller for its height.
  const float big = std::clamp((metres - 7.0f) / 23.0f, 0.0f, 1.0f);

  // The trunk, which leans a little, more so toward its top, and wobbles.
  const float lean_way = dice.Between(0.0f, kTurn);
  const Vector3 lean =
      Vector3Scale({std::cos(lean_way), 0.0f, std::sin(lean_way)},
                   dice.Between(0.02f, 0.08f));
  const float height = dice.Between(0.7f, 0.8f) + 0.08f * big;
  const std::array<float, 2> wobbles = {dice.Between(-0.015f, 0.015f),
                                        dice.Between(-0.015f, 0.015f)};
  // How it bends, from dice of its own, so the rest of the tree grows as it
  // did. Most sweep over gently as they lean, some kink one way low down and
  // grow back the other, and a few bend out hard at the foot, as on a slope,
  // and then grow straight up. Big trees bend less.
  Dice bends(seed * 2654435761u + 17u);
  const float bend = 1.0f - 0.5f * big;
  const float kind = bends.Between(0.0f, 1.0f);
  const float kink_way = lean_way + kTurn / 2.0f + bends.Between(-0.8f, 0.8f);
  const Vector3 kink_out{std::cos(kink_way), 0.0f, std::sin(kink_way)};
  const float sweep = bends.Between(0.6f, 1.6f);
  const float kink = kind < 0.55f ? 0.0f : bends.Between(0.03f, 0.06f);
  const float foot = kind < 0.85f ? 0.0f : bends.Between(0.05f, 0.1f);
  const Vector3 lean_out = Vector3Normalize({lean.x + 1e-6f, 0.0f, lean.z});
  constexpr int kPieces = 6;
  std::vector<Vector3> trunk;
  std::vector<float> radii;
  const float base = dice.Between(0.04f, 0.055f) + 0.012f * big;
  for (int k = 0; k <= kPieces; ++k) {
    const float t = static_cast<float>(k) / kPieces;
    // The wobble at the thirds, as before, eased in between.
    const float wobble = wobbles[0] * std::sin(PI * std::min(t * 1.5f, 1.0f)) +
                         wobbles[1] * std::sin(PI * t) * t;
    Vector3 at{sweep * lean.x * t * t + wobble, height * t,
               sweep * lean.z * t * t - wobble};
    at = Vector3Add(at, Vector3Scale(kink_out, bend * kink * std::sin(PI * t)));
    const float out = 1.0f - std::pow(1.0f - t, 4.0f);
    at = Vector3Add(at, Vector3Scale(lean_out, bend * foot * out));
    trunk.push_back(at);
    radii.push_back(base * (1.0f - 0.7f * std::pow(t, 0.85f)));
  }
  const float trunk_turn = dice.Between(0.0f, kTurn);
  AddLimb(faces, trunk, radii, trunk_turn);
  // From 0 at its foot to 1 at its top.
  const auto on_trunk = [&](float t) {
    const float at = t * kPieces;
    const int k = std::min(static_cast<int>(at), kPieces - 1);
    return Vector3Lerp(trunk[k], trunk[k + 1], at - static_cast<float>(k));
  };

  // Two branches, or now and then three, and a big tree's more, round the
  // trunk from each other, each out and then up at an elbow.
  const int branches = (dice.Between(0.0f, 1.0f) < 0.7f ? 2 : 3) +
                       static_cast<int>(std::lround(4.0f * big));
  const float leafy = 1.0f - 0.3f * big;
  float way = dice.Between(0.0f, kTurn);
  std::vector<Vector3> ends;
  for (int b = 0; b < branches; ++b) {
    const float t = dice.Between(0.25f + 0.3f * big, 0.52f + 0.3f * big);
    const Vector3 out{std::cos(way), 0.0f, std::sin(way)};
    const Vector3 from = on_trunk(t);
    const Vector3 elbow = Vector3Add(
        from, Vector3Add(Vector3Scale(out, dice.Between(0.09f, 0.14f)),
                         Vector3Scale(up, dice.Between(0.04f, 0.08f))));
    const Vector3 end = Vector3Add(
        elbow, Vector3Add(Vector3Scale(out, dice.Between(0.05f, 0.1f)),
                          Vector3Scale(up, dice.Between(0.05f, 0.11f))));
    const float thick = base * (1.0f - 0.7f * t) * 0.6f;
    AddLimb(faces, {from, elbow, end}, {thick, thick * 0.75f, thick * 0.5f},
            dice.Between(0.0f, kTurn));
    ends.push_back(end);
    way += kTurn / static_cast<float>(branches) + dice.Between(-0.5f, 0.5f);
  }

  // The leaves, a big clump over the trunk, a smaller one beside it, or a
  // big tree's few, and one at the end of each branch.
  const Vector3 top = trunk.back();
  const float over = dice.Between(0.0f, kTurn);
  const float off = dice.Between(0.03f, 0.08f);
  AddClump(faces, dice,
           Vector3Add(top, {std::cos(over) * off, dice.Between(0.05f, 0.09f),
                            std::sin(over) * off}),
           dice.Between(0.21f, 0.26f) * leafy, kDarkLeaves);
  const int beside = 1 + static_cast<int>(std::lround(2.0f * big));
  float aside = dice.Between(0.0f, kTurn);
  for (int c = 0; c < beside; ++c) {
    const float apart = dice.Between(0.1f, 0.15f);
    AddClump(
        faces, dice,
        Vector3Add(top, {std::cos(aside) * apart, -dice.Between(0.03f, 0.09f),
                         std::sin(aside) * apart}),
        dice.Between(0.13f, 0.17f) * leafy, kLightLeaves);
    aside += kTurn / static_cast<float>(beside) + dice.Between(-0.4f, 0.4f);
  }
  for (std::size_t b = 0; b < ends.size(); ++b) {
    AddClump(faces, dice,
             Vector3Add(ends[b], {0.0f, dice.Between(0.02f, 0.05f), 0.0f}),
             dice.Between(0.11f, 0.16f) * leafy,
             b % 2 == 0 ? kLightLeaves : kDarkLeaves);
  }

  // On the ground and a metre tall, as the model was, which a corner of the
  // trunk's foot, tilted by its wobble, can be a little under.
  float lowest = 0.0f;
  float tallest = 0.0f;
  for (const Face& face : faces) {
    lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
    tallest = std::max({tallest, face.a.y, face.b.y, face.c.y});
  }
  const auto stand = [&](Vector3 at) {
    return Vector3{at.x / (tallest - lowest),
                   (at.y - lowest) / (tallest - lowest),
                   at.z / (tallest - lowest)};
  };
  // A tree whose leaves come lower than kClear stands on a bare trunk of the
  // rest, which makes it taller than a metre.
  float leaves = 1.0f;
  for (Face& face : faces) {
    face = {.a = stand(face.a),
            .b = stand(face.b),
            .c = stand(face.c),
            .color = face.color};
    if (face.color.a != kBark.a) {
      leaves = std::min({leaves, face.a.y, face.b.y, face.c.y});
    }
  }
  const float lift = std::max(0.0f, kClear / (kStretch * metres) - leaves);
  if (lift > 0.0f) {
    // The trunk, in place of the one that came first, and the bare trunk
    // under it grow as much thicker as the tree grew taller.
    const float thick = 1.0f + lift;
    for (float& radius : radii) {
      radius *= thick;
    }
    std::vector<Face> stem;
    AddLimb(stem, trunk, radii, trunk_turn);
    std::ranges::transform(stem, faces.begin(), [&](const Face& face) {
      return Face{.a = stand(face.a),
                  .b = stand(face.b),
                  .c = stand(face.c),
                  .color = face.color};
    });
    for (Face& face : faces) {
      face.a.y += lift;
      face.b.y += lift;
      face.c.y += lift;
    }
    const float girth = thick * base / (tallest - lowest);
    const float foot = lift - lowest / (tallest - lowest);
    std::vector<Face> bole;
    AddLimb(bole, {{0.0f, 0.0f, 0.0f}, {0.0f, foot + 2.0f * girth, 0.0f}},
            {1.15f * girth, girth}, dice.Between(0.0f, kTurn));
    faces.insert(faces.begin(), bole.begin(), bole.end());
  }
  return faces;
}

uint32_t TreeSeed(const Tree& tree) {
  return (std::bit_cast<uint32_t>(tree.x) * 73856093u) ^
         (std::bit_cast<uint32_t>(tree.z) * 19349663u);
}

Matrix TreeTransform(const Tree& tree, const Terrain& terrain) {
  const float size = kTreeHeight * tree.scale;
  return MatrixMultiply(
      MatrixMultiply(MatrixScale(size, kStretch * size, size),
                     MatrixRotateY(tree.yaw)),
      MatrixTranslate(tree.x, terrain.Height(tree.x, tree.z) - kSunk, tree.z));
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
