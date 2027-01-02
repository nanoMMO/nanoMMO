#include "client/render/talk_view.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include <raymath.h>

#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

// Meters over the feet.
constexpr float kBreast = 1.2f;
constexpr float kFace = 1.55f;

/// Meters to the right, up and ahead of the camera.
Vector3 Seen(const Camera3D& camera, Vector3 at) {
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  const Vector3 off = Vector3Subtract(at, camera.position);
  return {Vector3DotProduct(off, right),
          Vector3DotProduct(off, Vector3CrossProduct(right, ahead)),
          Vector3DotProduct(off, ahead)};
}

Vector3 Above(Vector3 feet, float up) { return {feet.x, feet.y + up, feet.z}; }

bool InPicture(const Camera3D& camera, Vector3 at, float aspect) {
  // Share of the picture, whose edges have the HUD.
  constexpr float kWithin = 0.8f;
  constexpr float kNearest = 0.8f;
  const Vector3 seen = Seen(camera, at);
  const float high = kWithin * std::tan(camera.fovy * DEG2RAD / 2.0f) * seen.z;
  return seen.z > kNearest && std::abs(seen.y) < high &&
         std::abs(seen.x) < high * aspect;
}

bool Walled(const Camera3D& camera, Vector3 at, const TalkPlace& place) {
  const Vector3 off = Vector3Subtract(camera.position, at);
  const float far = Vector3Length(off);
  if (ClearFor(at, Vector3Normalize(off), far, place.bulks, place.inside) <
      far) {
    return true;
  }
  const Storeys* storeys = place.ground.At(at.x, at.z).storeys();
  return storeys != nullptr &&
         storeys->Clear(
             {at.x, at.y, at.z},
             {camera.position.x, camera.position.y, camera.position.z}, 0.0f,
             true) < 1.0f;
}

// Whether furniture is in front of them. They can stand in the box of a stall,
// which then covers them from all sides alike.
bool Covered(const Camera3D& camera, Vector3 at, const TalkPlace& place) {
  const Vector3 off = Vector3Subtract(camera.position, at);
  const Ray ray = {at, Vector3Normalize(off)};
  return std::ranges::any_of(place.furniture, [&](const BoundingBox& box) {
    const RayCollision hit = GetRayCollisionBox(ray, box);
    return !CheckCollisionBoxes(box, {at, at}) && hit.hit &&
           hit.distance < Vector3Length(off);
  });
}

bool Apart(const Camera3D& camera, Vector3 you, Vector3 them) {
  // Meters in the plane of the picture, for a body across and up.
  constexpr float kAcross = 0.6f;
  constexpr float kUp = 1.5f;
  const Vector3 a = Seen(camera, Above(you, kBreast));
  const Vector3 b = Seen(camera, Above(them, kBreast));
  const float near = std::min(a.z, b.z);
  const float across = (a.x / a.z - b.x / b.z) * near / kAcross;
  const float up = (a.y / a.z - b.y / b.z) * near / kUp;
  return across * across + up * up > 1.0f;
}

// Whether the camera looks at the back of their head. They face the player.
bool FromBehind(const Camera3D& camera, Vector3 you, Vector3 them) {
  // Cosine of the angle from straight behind them. A profile is 0.
  constexpr float kBehind = 0.34f;
  const Vector2 away{them.x - you.x, them.z - you.z};
  const Vector2 back{camera.position.x - them.x, camera.position.z - them.z};
  return Vector2DotProduct(Vector2Normalize(away), Vector2Normalize(back)) >
         kBehind;
}

}  // namespace

bool ShowsBoth(const Camera3D& camera, Vector3 you, Vector3 them,
               const TalkPlace& place) {
  const Vector3 face = Above(them, kFace);
  return InPicture(camera, Above(you, kBreast), place.aspect) &&
         InPicture(camera, face, place.aspect) && Apart(camera, you, them) &&
         !FromBehind(camera, you, them) && !Walled(camera, face, place);
}

FollowCamera Turned(FollowCamera camera, Vector3 you, float radians,
                    const TalkPlace& place) {
  // Seconds after which the camera has settled.
  constexpr float kSettles = 3.0f;
  for (const float by : {radians, 0.0f}) {
    camera.Update(you, by, 0.0f, 0.0f, place.ground, place.bulks, kSettles,
                  place.inside);
  }
  return camera;
}

std::optional<TalkTurn> TurnToShowBoth(const FollowCamera& camera, Vector3 you,
                                       Vector3 them, const TalkPlace& place) {
  constexpr int kTurns = 18;
  constexpr float kStep = PI / kTurns;
  // A turn in radians that a meter between the camera and the player is worth,
  // up to kRoomy meters.
  constexpr float kPerMeter = 8.0f * DEG2RAD;
  constexpr float kRoomy = 5.0f;
  // And that furniture before one of them is worth.
  constexpr float kCovered = 40.0f * DEG2RAD;
  std::optional<TalkTurn> best;
  float least = std::numeric_limits<float>::max();
  for (int k = 0; k <= 2 * kTurns; ++k) {
    // 0, 1, -1, 2, -2 and so on.
    const float turn =
        kStep * static_cast<float>(k % 2 == 0 ? -k / 2 : (k + 1) / 2);
    if (std::abs(turn) >= least) {
      break;
    }
    const FollowCamera turned = Turned(camera, you, turn, place);
    if (!ShowsBoth(turned.camera(), you, them, place)) {
      continue;
    }
    float cost = std::abs(turn);
    if (k > 0) {
      const float away =
          Vector3Distance(turned.camera().position, Above(you, kBreast));
      cost += kPerMeter * std::max(kRoomy - away, 0.0f);
    }
    for (const Vector3& at : {Above(you, kBreast), Above(them, kFace)}) {
      cost += Covered(turned.camera(), at, place) ? kCovered : 0.0f;
    }
    if (cost < least) {
      least = cost;
      best = TalkTurn{.radians = turn, .settled = turned};
    }
  }
  return best && best->radians != 0.0f ? best : std::nullopt;
}

}  // namespace nanommo
