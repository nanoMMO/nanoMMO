#include "client/figures/skull.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

#include <meshoptimizer.h>
#include <raymath.h>
#include "absl/base/no_destructor.h"

#include "client/figures/contour.h"
#include "client/figures/solids.h"

namespace nanommo {

namespace {

// All lengths are in half widths of the cranium, with x to the left, y up and z
// ahead, from the joint under the head.

constexpr float kCell = 0.055f;
constexpr std::size_t kTriangles = 1500;
constexpr Color kHollow{30, 22, 25, 255};

struct Shape {
  std::vector<SkinCorner> corners;
};

float Ellipsoid(Vector3 p, Vector3 middle, Vector3 radii) {
  const Vector3 q = Vector3Subtract(p, middle);
  const float in = Vector3Length(Vector3Divide(q, radii));
  const float steep =
      Vector3Length(Vector3Divide(q, Vector3Multiply(radii, radii)));
  return steep > 0.0f ? in * (in - 1.0f) / steep
                      : -std::min({radii.x, radii.y, radii.z});
}

float Bar(Vector3 p, Vector3 from, Vector3 to, float thick, float thin) {
  const Vector3 way = Vector3Subtract(to, from);
  const Vector3 off = Vector3Subtract(p, from);
  const float share = std::clamp(
      Vector3DotProduct(off, way) / Vector3DotProduct(way, way), 0.0f, 1.0f);
  return Vector3Distance(off, Vector3Scale(way, share)) -
         Lerp(thick, thin, share);
}

float Box(Vector3 p, Vector3 middle, Vector3 half, float round) {
  const Vector3 q = {std::abs(p.x - middle.x) - half.x + round,
                     std::abs(p.y - middle.y) - half.y + round,
                     std::abs(p.z - middle.z) - half.z + round};
  const Vector3 out = Vector3Max(q, {});
  return Vector3Length(out) + std::min(std::max({q.x, q.y, q.z}), 0.0f) - round;
}

// With an edge rounded over `soft`.
float Join(float a, float b, float soft) {
  const float near = std::max(soft - std::abs(a - b), 0.0f) / soft;
  return std::min(a, b) - near * near * soft / 4.0f;
}

float Cut(float from, float hole, float soft) {
  return -Join(-from, hole, soft);
}

Vector3 Tilted(Vector3 p, Vector3 about, float radians) {
  const float x = p.x - about.x;
  const float y = p.y - about.y;
  return {about.x + x * std::cos(radians) - y * std::sin(radians),
          about.y + x * std::sin(radians) + y * std::cos(radians), p.z};
}

constexpr Vector3 kSocket{0.41f, 0.68f, 1.2f};
constexpr Vector3 kSocketSize{0.32f, 0.27f, 0.55f};
// The outer sides hang.
constexpr float kDroop = 0.2f;

// Distance to the bone, below 0 inside.
float Bone(Vector3 p) {
  p.x = std::abs(p.x);
  float d = Ellipsoid(p, {0.0f, 1.0f, -0.07f}, {1.0f, 0.98f, 1.19f});
  d = Join(d, Ellipsoid(p, {0.0f, 1.02f, 0.45f}, {0.78f, 0.62f, 0.55f}), 0.2f);
  // Temples.
  d = Cut(d, Ellipsoid(p, {1.04f, 0.7f, 0.62f}, {0.34f, 0.46f, 0.5f}), 0.2f);
  // Brow, cheekbone with its arch, upper jaw and the bridge of the nose.
  d = Join(d, Bar(p, {0.1f, 0.96f, 1.02f}, {0.68f, 0.93f, 0.78f}, 0.14f, 0.13f),
           0.12f);
  d = Join(d, Bar(p, {0.48f, 0.38f, 0.98f}, {0.85f, 0.5f, 0.52f}, 0.17f, 0.12f),
           0.1f);
  d = Join(d, Bar(p, {0.85f, 0.5f, 0.52f}, {0.92f, 0.5f, -0.05f}, 0.1f, 0.08f),
           0.05f);
  d = Join(d, Box(p, {0.0f, 0.24f, 0.76f}, {0.37f, 0.3f, 0.35f}, 0.12f), 0.14f);
  d = Join(d, Bar(p, {0.0f, 0.8f, 1.02f}, {0.0f, 0.54f, 1.14f}, 0.08f, 0.07f),
           0.08f);
  d = Cut(d, Ellipsoid(Tilted(p, kSocket, kDroop), kSocket, kSocketSize),
          0.05f);
  // The nose, wider at its foot.
  const float nose =
      std::min(Ellipsoid(p, {0.075f, 0.29f, 1.15f}, {0.1f, 0.13f, 0.34f}),
               Ellipsoid(p, {0.0f, 0.4f, 1.15f}, {0.09f, 0.18f, 0.34f}));
  d = Cut(d, nose, 0.03f);
  // Lower jaw.
  float jaw =
      Bar(p, {0.0f, -0.5f, 0.88f}, {0.22f, -0.5f, 0.84f}, 0.155f, 0.15f);
  jaw = Join(
      jaw, Bar(p, {0.22f, -0.5f, 0.84f}, {0.62f, -0.34f, 0.26f}, 0.15f, 0.13f),
      0.06f);
  jaw = Join(
      jaw, Bar(p, {0.62f, -0.34f, 0.26f}, {0.72f, 0.24f, 0.02f}, 0.13f, 0.08f),
      0.1f);
  return std::min(d, jaw);
}

Vector3 Steepest(Vector3 p) {
  constexpr float kStep = 0.01f;
  const auto along = [&](Vector3 way) {
    const Vector3 step = Vector3Scale(way, kStep);
    return (Bone(Vector3Add(p, step)) - Bone(Vector3Subtract(p, step))) /
           (2.0f * kStep);
  };
  return {along({1, 0, 0}), along({0, 1, 0}), along({0, 0, 1})};
}

void AddBone(std::vector<SkinCorner>& to) {
  auto [points, faces] =
      ContourOf([](Vector3 p) { return -Bone(p); }, {-1.3f, -0.8f, -1.45f},
                {1.3f, 2.2f, 1.45f}, kCell);
  for (Vector3& p : points) {
    for (int step = 0; step < 4; ++step) {
      const Vector3 out = Steepest(p);
      const float steep = std::max(Vector3LengthSqr(out), 0.01f);
      p = Vector3Subtract(p, Vector3Scale(out, Bone(p) / steep));
    }
  }
  faces.resize(meshopt_simplify(faces.data(), faces.data(), faces.size(),
                                &points[0].x, points.size(), sizeof(Vector3),
                                3 * kTriangles, 0.02f));
  for (std::size_t k = 0; k + 2 < faces.size(); k += 3) {
    const Vector3& a = points[faces[k]];
    const Vector3 flat = Vector3Normalize(
        Vector3CrossProduct(Vector3Subtract(points[faces[k + 1]], a),
                            Vector3Subtract(points[faces[k + 2]], a)));
    for (std::size_t corner = k; corner < k + 3; ++corner) {
      const Vector3& at = points[faces[corner]];
      const Vector3 smooth = Vector3Normalize(Steepest(at));
      // At a crease the smooth one can point away from the face.
      to.push_back(
          {.at = at,
           .normal = Vector3DotProduct(smooth, flat) > 0.0f ? smooth : flat,
           .color = WHITE});
    }
  }
}

void AddFace(std::vector<SkinCorner>& to, std::array<Vector3, 4> corners,
             Color color) {
  const auto& [a, b, c, d] = corners;
  const Vector3 normal = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(c, a), Vector3Subtract(d, b)));
  for (const Vector3& at : {a, b, c, a, c, d}) {
    to.push_back({.at = at, .normal = normal, .color = color});
  }
}

// Fills a hollow, some way behind its edge.
void AddDark(std::vector<SkinCorner>& to, Vector3 middle, Vector3 radii,
             float tilt = 0.0f) {
  constexpr int kAround = 14;
  constexpr int kRings = 5;
  const auto at = [&](int ring, int k) {
    const float up = PI * (static_cast<float>(ring) / kRings - 0.5f);
    const float turn = 2.0f * PI * static_cast<float>(k) / kAround;
    return Tilted(Vector3Add(middle, {radii.x * std::cos(up) * std::sin(turn),
                                      radii.y * std::sin(up),
                                      radii.z * std::cos(up) * std::cos(turn)}),
                  middle, tilt);
  };
  for (int ring = 0; ring < kRings; ++ring) {
    for (int k = 0; k < kAround; ++k) {
      AddFace(
          to,
          {at(ring, k), at(ring, k + 1), at(ring + 1, k + 1), at(ring + 1, k)},
          kHollow);
    }
  }
}

// Blocks in an arc round the mouth, narrower toward the gap.
void AddTeeth(std::vector<SkinCorner>& to, float root, float tip, float wide,
              int count) {
  constexpr float kAcross = 0.38f;
  constexpr float kAhead = 0.44f;
  constexpr float kBehind = 0.62f;
  constexpr float kDeep = 0.1f;
  constexpr float kApart = 19.0f * DEG2RAD;
  for (int k = 0; k < count; ++k) {
    const float turn =
        kApart * (static_cast<float>(k) - 0.5f * static_cast<float>(count - 1));
    const Vector3 middle{kAcross * std::sin(turn), 0.0f,
                         kBehind + kAhead * std::cos(turn)};
    const Vector3 out = Vector3Normalize(
        {std::sin(turn) / kAcross, 0.0f, std::cos(turn) / kAhead});
    const Vector3 side{out.z, 0.0f, -out.x};
    const auto corner = [&](float across, float ahead, bool at_tip) {
      const float half = 0.5f * wide * (at_tip ? 0.82f : 1.0f);
      Vector3 p = Vector3Add(middle, Vector3Scale(side, half * across));
      p = Vector3Add(p, Vector3Scale(out, 0.5f * kDeep * ahead));
      p.y = at_tip ? tip : root;
      return p;
    };
    const auto face = [&](std::array<Vector3, 4> corners, Vector3 way) {
      const auto& [a, b, c, d] = corners;
      const Vector3 normal =
          Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a));
      if (Vector3DotProduct(normal, way) < 0.0f) {
        corners = {a, d, c, b};
      }
      AddFace(to, corners, WHITE);
    };
    face({corner(-1, 1, false), corner(1, 1, false), corner(1, 1, true),
          corner(-1, 1, true)},
         out);
    for (const float hand : {-1.0f, 1.0f}) {
      face({corner(hand, 1, false), corner(hand, -1, false),
            corner(hand, -1, true), corner(hand, 1, true)},
           Vector3Scale(side, hand));
    }
    face({corner(-1, 1, true), corner(1, 1, true), corner(1, -1, true),
          corner(-1, -1, true)},
         {0.0f, tip - root, 0.0f});
  }
}

std::vector<SkinCorner> Carve() {
  std::vector<SkinCorner> skull;
  AddBone(skull);
  for (const float hand : {-1.0f, 1.0f}) {
    AddDark(skull, {hand * kSocket.x, kSocket.y, 0.77f}, {0.35f, 0.3f, 0.16f},
            -hand * kDroop);
  }
  AddDark(skull, {0.0f, 0.34f, 0.93f}, {0.19f, 0.24f, 0.08f});
  // The mouth, behind the teeth.
  AddDark(skull, {0.0f, -0.2f, 0.6f}, {0.38f, 0.26f, 0.4f});
  AddTeeth(skull, 0.02f, -0.2f, 0.135f, 8);
  AddTeeth(skull, -0.42f, -0.225f, 0.125f, 8);
  return skull;
}

}  // namespace

const std::vector<SkinCorner>& CarvedSkull() {
  static const absl::NoDestructor<std::vector<SkinCorner>> kCarved(Carve());
  return *kCarved;
}

std::vector<SkinCorner> Skull(const Model& model, const figures::Part& part,
                              float metre) {
  const int bone = BoneNamed(model, part.bone().c_str());
  if (bone < 0) {
    return {};
  }
  const Vector3 size{part.size().x() * metre, part.size().y() * metre,
                     part.size().z() * metre};
  const Vector3 from = Vector3Add(
      model.skeleton.bindPose[bone].translation,
      {part.from_offset().x() * metre, part.from_offset().y() * metre,
       part.from_offset().z() * metre});
  const Color color = GetColor(part.color());
  std::vector<SkinCorner> skull = CarvedSkull();
  for (SkinCorner& corner : skull) {
    corner.at = Vector3Add(from, Vector3Multiply(corner.at, size));
    corner.normal = Vector3Normalize(Vector3Divide(corner.normal, size));
    corner.color = ColorTint(corner.color, color);
    corner.bones = {static_cast<unsigned char>(bone)};
    corner.weights = {1.0f};
  }
  return skull;
}

}  // namespace nanommo
