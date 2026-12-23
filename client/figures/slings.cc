#include "client/figures/slings.h"

#include <algorithm>
#include <cmath>
#include <span>

#include <raymath.h>

namespace nanommo {

namespace {

// In meters, on the rig as it stands.
constexpr float kChest = 1.38f;
constexpr float kWaist = 1.08f;
constexpr float kShoulder = 1.57f;
constexpr float kPastShoulder = 0.055f;
constexpr float kGap = 0.012f;
// How thick the cloth of a cloak lies, and how far back its mantle goes.
constexpr float kCloth = 0.03f;
constexpr float kMantle = 0.215f;
// How high above the feet the low end of a long one stays, and how much higher
// its grip is.
constexpr float kClear = 0.32f;
constexpr float kRaised = 0.1f;
// A guard that sticks out this far reaches behind the head, and its blade is
// wide enough for an elbow to touch it in a run.
constexpr float kPastHead = 0.2f;
constexpr float kPastElbow = 0.055f;
constexpr float kSlant = 34.0f * DEG2RAD;
constexpr float kLeaning = 42.0f * DEG2RAD;

Vector3 Along(const Matrix& matrix, Vector3 way) {
  return Vector3Subtract(Vector3Transform(way, matrix),
                         Vector3{matrix.m12, matrix.m13, matrix.m14});
}

Matrix Turned(Vector3 x, Vector3 y, Vector3 z, Vector3 at) {
  return {x.x, y.x, z.x, at.x, x.y,  y.y,  z.y,  at.y,
          x.z, y.z, z.z, at.z, 0.0f, 0.0f, 0.0f, 1.0f};
}

Matrix Rigid(Quaternion turn, Vector3 at) {
  return MatrixMultiply(QuaternionToMatrix(turn),
                        MatrixTranslate(at.x, at.y, at.z));
}

template <typename T, typename Mix>
T Curve(const T& a, const T& b, const T& c, const T& d, float t, Mix mix) {
  const T ab = mix(a, b, t);
  const T bc = mix(b, c, t);
  const T cd = mix(c, d, t);
  return mix(mix(ab, bc, t), mix(bc, cd, t), t);
}

}  // namespace

void Stow::Update(bool used, bool hurt, float seconds) {
  const bool was = hung();
  if (used || (hurt && rest < kRest)) {
    rest = 0.0f;
  } else {
    rest = std::min(rest + seconds, kRest);
  }
  share = rest < kRest ? std::max(share - seconds / kDraw, 0.0f)
                       : std::min(share + seconds / kAway, 1.0f);
  changed = hung() != was;
}

float Stow::Climb() const {
  const float up =
      share < kHung ? share / kHung : (1.0f - share) / (1.0f - kHung);
  return up * up * (3.0f - 2.0f * up);
}

Sling SlingOf(std::span<const Vector3> corners, bool upright) {
  Sling sling{.upright = upright};
  for (const Vector3& corner : corners) {
    sling.foot = std::min(sling.foot, corner.y);
    sling.tip = std::max(sling.tip, corner.y);
  }
  for (const Vector3& corner : corners) {
    const float up = corner.y / sling.tip;
    if (up > 0.6f) {
      sling.thick = std::max(sling.thick, std::abs(corner.z));
    } else if (up > 0.25f) {
      sling.slim = std::max(sling.slim, std::abs(corner.z));
    }
    if (up > 0.35f) {
      sling.wide = std::max(sling.wide, std::abs(corner.x));
    }
    sling.guard = std::max(sling.guard, up < 0.35f ? std::abs(corner.x) : 0.0f);
  }
  if (upright) {
    sling.slant = kLeaning;
    sling.take = sling.foot + std::min(0.62f * (sling.tip - sling.foot), 1.3f);
  } else {
    sling.raised = std::clamp(0.15f * (sling.tip - 1.0f), 0.0f, kRaised);
    sling.slant = std::max(
        kSlant, std::acos(std::min(
                    (kShoulder + sling.raised - kClear) / sling.tip, 1.0f)));
  }
  return sling;
}

void Rear::Cover(const Rear& other) {
  high = std::max(high, other.high);
  low = std::max(low, other.low);
  head = std::max(head, other.head);
}

void Rear::Cloak() {
  high = std::max(high + kCloth, kMantle);
  low = std::max(low + kCloth, kMantle);
}

Rear RearOf(const Mesh& mesh) {
  Rear rear;
  const auto* corners = reinterpret_cast<const Vector3*>(mesh.vertices);
  for (const Vector3& corner : std::span(corners, mesh.vertexCount)) {
    // Out to the sides of a tail of hair, and short of the arms.
    const float across = std::abs(corner.x);
    if (across > 0.17f || corner.y > 1.75f || corner.y < 0.8f) {
      continue;
    }
    float& reach = corner.y > 1.5f    ? rear.head
                   : corner.y > 1.25f ? rear.high
                                      : rear.low;
    reach = std::max(reach, -corner.z);
  }
  return rear;
}

Matrix OnBack(const Sling& sling, const Rear& rear, float side) {
  const float across = std::sin(sling.slant);
  const float down = std::cos(sling.slant);
  const float along = sling.upright ? 1.0f : -1.0f;
  const float end = sling.upright ? sling.foot - sling.take : sling.tip;
  const float low = std::clamp(kShoulder + along * end * down, 0.85f, kWaist);
  const float high = sling.guard > kPastHead
                         ? std::max(rear.high, rear.head) + kPastElbow
                         : rear.high;
  const float slope =
      std::clamp((rear.low + sling.thick - high - sling.slim) / (kChest - low),
                 0.0f, 0.4f);
  const Vector3 tip = Vector3Normalize(
      {along * side * across, along * down, along * down * slope});
  const Vector3 flat = Vector3Normalize(
      Vector3Subtract({0.0f, 0.0f, 1.0f}, Vector3Scale(tip, tip.z)));
  const Vector3 at = {side * (rear.shoulder + kPastShoulder),
                      kShoulder + sling.raised,
                      -(high + sling.slim + kGap) +
                          (kShoulder + sling.raised - kChest) * slope};
  return MatrixMultiply(MatrixTranslate(0.0f, -sling.take, 0.0f),
                        Turned(Vector3CrossProduct(tip, flat), tip, flat, at));
}

Plate PlateOf(const Mesh& mesh) {
  const BoundingBox box = GetMeshBoundingBox(mesh);
  return {.middle = {(box.min.x + box.max.x) / 2.0f, box.min.y,
                     (box.min.z + box.max.z) / 2.0f},
          .thick = box.max.y - box.min.y,
          .reach = (box.max.x - box.min.x) / 2.0f};
}

Matrix OnBack(const Plate& plate, const Rear& rear) {
  const float behind = std::max(rear.high, (rear.high + rear.low) / 2.0f);
  return MatrixMultiply(
      MatrixTranslate(-plate.middle.x, -plate.middle.y, -plate.middle.z),
      Turned({1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f},
             {0.0f, 1.26f, -(behind + kGap)}));
}

Way WayOf(const Load& load, const Matrix& chest, float side, bool upright) {
  const Vector3 tip = Vector3Normalize(Along(load.hung, {0.0f, 1.0f, 0.0f}));
  const Quaternion hung = QuaternionFromMatrix(load.hung);
  const auto toward = [&](Vector3 way) {
    return Vector3Normalize(Along(chest, {side * way.x, way.y, way.z}));
  };
  const Vector3 behind = toward(upright ? Vector3{0.35f, 0.93f, -0.1f}
                                        : Vector3{0.2f, 0.1f, -0.97f});
  const Vector3 above = toward(upright ? Vector3{0.25f, 0.95f, 0.2f}
                                       : Vector3{0.35f, 0.9f, 0.1f});
  const Quaternion back =
      QuaternionMultiply(QuaternionFromVector3ToVector3(tip, behind), hung);
  const Quaternion up =
      QuaternionMultiply(QuaternionFromVector3ToVector3(behind, above), back);
  return {.hand = {Vector3Transform({side * 0.46f, 1.38f, 0.12f}, chest),
                   Vector3Transform({side * 0.36f, 1.84f, -0.1f}, chest)},
          .turns = {up, back},
          .elbow = {toward({1.0f, 0.1f, 0.3f}), toward({0.4f, 0.8f, 0.45f})}};
}

Way FlatWayOf(const Load& load, const Matrix& chest, float side) {
  Way way = WayOf(load, chest, side, false);
  const Quaternion held = QuaternionFromMatrix(load.held);
  const Quaternion hung = QuaternionFromMatrix(load.hung);
  way.turns = {QuaternionSlerp(held, hung, 1.0f / 3.0f),
               QuaternionSlerp(held, hung, 2.0f / 3.0f)};
  return way;
}

Vector3 HandAt(const Load& load, const Way& way, float climb) {
  return Curve(Vector3Transform(load.grip, load.held), way.hand[0], way.hand[1],
               Vector3Transform(load.take, load.hung), climb, Vector3Lerp);
}

Matrix CarriedAt(const Load& load, const Way& way, float climb) {
  const Quaternion turn =
      Curve(QuaternionFromMatrix(load.held), way.turns[0], way.turns[1],
            QuaternionFromMatrix(load.hung), climb, QuaternionSlerp);
  const Vector3 grip = Vector3Lerp(load.grip, load.take, climb);
  return MatrixMultiply(MatrixTranslate(-grip.x, -grip.y, -grip.z),
                        Rigid(turn, HandAt(load, way, climb)));
}

}  // namespace nanommo
