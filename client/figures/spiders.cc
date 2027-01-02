#include "client/figures/spiders.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/idles.h"
#include "client/figures/skull.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;
constexpr float kScale = Spiders::kScale;
constexpr int kLegs = 8;
constexpr int kBoneLegs = 10;
constexpr int kBodyParts = 26;

// From the thorax's middle, with x ahead, y left and z up, as in model.cc.
struct Mount {
  float x;
  float y;
  float angle;
};
constexpr std::array<Mount, kLegs> kMounts = {{
    {0.0460f, 0.0321f, 40 * kDegree},
    {0.0155f, 0.0483f, 75 * kDegree},
    {-0.0155f, 0.0483f, 105 * kDegree},
    {-0.0460f, 0.0321f, 140 * kDegree},
    {0.0460f, -0.0321f, -40 * kDegree},
    {0.0155f, -0.0483f, -75 * kDegree},
    {-0.0155f, -0.0483f, -105 * kDegree},
    {-0.0460f, -0.0321f, -140 * kDegree},
}};
// Five pairs for the spiders of bones, further apart along the spine.
constexpr std::array<Mount, kBoneLegs> kBoneMounts = {{
    {0.0750f, 0.0280f, 28 * kDegree},
    {0.0400f, 0.0420f, 59 * kDegree},
    {0.0000f, 0.0480f, 90 * kDegree},
    {-0.0400f, 0.0420f, 121 * kDegree},
    {0.0750f, -0.0280f, -28 * kDegree},
    {0.0400f, -0.0420f, -59 * kDegree},
    {0.0000f, -0.0480f, -90 * kDegree},
    {-0.0400f, -0.0420f, -121 * kDegree},
    {-0.0750f, 0.0280f, 152 * kDegree},
    {-0.0750f, -0.0280f, -152 * kDegree},
}};
// Neighbors alternate, from L1 to L4, then R1 to R4, L5 and R5.
constexpr std::array<int, kBoneLegs> kHalf = {0, 1, 0, 1, 1, 0, 1, 0, 0, 1};
// In meters.
constexpr float kFemur = 0.16f;
constexpr float kTibia = 0.24f;
// Out from the mount to the foot, and further for the ten legs.
constexpr float kReach = 0.1226f + 0.0821f;
constexpr float kBoneReach = 0.26f;
constexpr float kStand = 0.2255f - 0.1028f;
constexpr float kShortest = kTibia - kFemur + 0.01f;
constexpr float kLongest = 0.995f * (kFemur + kTibia);
constexpr float kCoxa = 0.018f;
constexpr float kFemurRadius = 0.017f;
constexpr float kShinRadius = 0.012f;
constexpr float kFootRadius = 0.0075f;
constexpr float kClaw = 0.008f;
// The ankle's place on the shin, and how far out it stands.
constexpr float kAnkle = 0.56f;
constexpr float kBow = 0.042f;
constexpr Vector3 kThorax = {0.076f, 0.064f, 0.038f};
constexpr Vector3 kAbdomen = {0.12f, 0.1f, 0.086f};
constexpr Vector3 kAbdomenAt = {-0.17f, 0.0f, 0.04f};
constexpr Vector3 kHeadAt = {0.068f, 0.0f, 0.014f};
constexpr Vector3 kHead = {0.046f, 0.044f, 0.038f};
constexpr Vector3 kWaistAt = {-0.072f, 0.0f, 0.012f};
constexpr float kWaist = 0.02f;
constexpr Vector3 kSpinneretAt = {-0.292f, 0.011f, 0.03f};
constexpr Vector3 kSpinneret = {0.022f, 0.008f, 0.008f};
// The left half of the eyes, as places and radii.
struct Eye {
  Vector3 at;
  float radius;
};
constexpr std::array<Eye, 4> kEyes = {{{{0.108f, 0.015f, 0.02f}, 0.0135f},
                                       {{0.098f, 0.034f, 0.022f}, 0.009f},
                                       {{0.094f, 0.012f, 0.043f}, 0.0075f},
                                       {{0.08f, 0.03f, 0.041f}, 0.007f}}};
// The left jaw and the fang, then the left feeler from root to tip.
constexpr Vector3 kJawAt = {0.114f, 0.02f, -0.012f};
constexpr Vector3 kJaw = {0.024f, 0.019f, 0.036f};
constexpr Vector3 kFangFrom = {0.124f, 0.021f, -0.03f};
constexpr Vector3 kFangTo = {0.12f, 0.008f, -0.096f};
constexpr float kFangRadius = 0.0115f;
constexpr std::array<Vector3, 3> kFeeler = {{{0.088f, 0.036f, -0.006f},
                                             {0.138f, 0.056f, 0.014f},
                                             {0.162f, 0.046f, -0.036f}}};
constexpr float kFeelerRadius = 0.0095f;
constexpr std::array<float, 3> kThoraxColor = {0.34f, 0.23f, 0.17f};
constexpr std::array<float, 3> kAbdomenColor = {0.86f, 0.66f, 0.4f};
constexpr std::array<float, 3> kEyeColor = {0.95f, 0.5f, 0.12f};
constexpr std::array<float, 3> kJawColor = {0.24f, 0.15f, 0.12f};
constexpr std::array<float, 3> kFangColor = {0.92f, 0.84f, 0.68f};
constexpr std::array<float, 3> kJointColor = {0.3f, 0.2f, 0.15f};
constexpr std::array<float, 3> kLegColor = {0.78f, 0.55f, 0.32f};

// In meters and seconds, for a spider of height 1.
constexpr float kTurnSpeed = 2.5f;
// In meters a step, and seconds a swing, 0.3 at the walk of 1.8 m/s and 0.18
// at the run of 3.1 m/s.
constexpr float kStride = 0.55f;
constexpr float kQuickest = 0.14f;
constexpr float kSlowest = 0.3f;
// How far a standing foot is from the middle of the body.
constexpr float kFootDistance = 1.3f;
// In m/s for walking, and in meters for how far a foot strays before it steps.
constexpr float kMoving = 0.2f;
constexpr float kTrigger = 0.06f;
constexpr float kSettle = 0.2f;
// In meters and radians, how far ahead a foot is aimed.
constexpr float kMostLead = 0.8f;
constexpr float kMostLeadTurn = 0.6f;
// The share of a swing in which the foot is aimed afresh.
constexpr float kAiming = 0.7f;
// In meters.
constexpr float kSwingHeight = 0.22f;
constexpr float kBob = 0.015f;
// In seconds, as the server's updates come twenty times a second.
constexpr float kSmoothing = 0.15f;
// In meters a frame, past which the spider starts afresh.
constexpr float kJump = 3.0f;
// The share of the gap left after a second is e to the minus these.
constexpr float kRising = 12.0f;
constexpr float kTilting = 8.0f;
constexpr float kMostTilt = 0.5f;
// In meters, up from the figure to the floors that the feet find, such as a
// platform from the stairs to it.
constexpr float kClimb = 0.8f;
// In meters, how far the ground under the body may be over the plane of the
// feet, and in the model's meters ahead of the middle, where that is checked.
constexpr float kBump = 0.1f;
constexpr std::array<float, 4> kUnderbody = {0.1f, 0.0f, -0.15f, -0.28f};
// In seconds, the longest frame.
constexpr float kMostSeconds = 0.1f;

// In seconds, and as a share of the time to the blow.
constexpr float kSwingSeconds = 0.9f;
constexpr float kHitSeconds = 0.6f;
constexpr float kRearing = 0.75f;
constexpr float kStriking = 30.0f;
// In meters, radians and meters.
constexpr float kRearHeight = 0.2f;
constexpr float kRearPitch = 0.3f;
constexpr float kLunge = 0.15f;
// A bite draws the body back and up with the fangs bared, then drives them
// ahead of the planted feet.
constexpr float kRise = 0.12f;
constexpr float kDrawBack = 0.12f;
constexpr float kNoseUp = 0.5f;
constexpr float kBite = 0.42f;
constexpr float kNoseDown = 0.06f;
// Of a skill, in seconds from the end of the wind-up to the blow, and the share
// of the wind-up in which the body rises.
constexpr float kBlow = 0.2f;
constexpr float kGathering = 0.8f;
// In meters up in the wind-up and down with the blow, and radians each way.
constexpr float kHeave = 0.16f;
constexpr float kSlam = 0.3f;
constexpr float kTwist = 0.5f;
// In radians, the narrowest blow that the body turns with.
constexpr float kSweeps = 1.2f;
constexpr int kStrikingLeft = 0;
constexpr int kStrikingRight = 4;

// In seconds, meters at the model's size, and radians.
constexpr float kDying = 0.8f;
constexpr float kLying = 0.05f;
constexpr float kDeadPitch = 0.12f;

struct Ground {
  const Grounds& grounds;
  /// Where the figure stands, and how far over that a foot may stand.
  float flat = 0.0f;
  float climb = 0.0f;

  float At(float x, float z) const {
    const Terrain* terrain = grounds.At(x, z);
    return terrain != nullptr ? terrain->HeightUnder(x, flat + climb, z) : flat;
  }
};

struct Frame {
  Vector3 origin;
  Vector3 ahead;
  Vector3 left;
  Vector3 up;
  float scale = kScale;
};

// A figure's yaw turns it from z, which puts the left side along x.
Vector3 AheadOf(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
Vector3 LeftOf(float yaw) { return {std::cos(yaw), 0.0f, -std::sin(yaw)}; }

float Ease(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float SizeOf(const Figure& figure) {
  return figure.height > 0.0f ? figure.height : 1.0f;
}

float FootAbove(float size) { return kClaw * kScale * size; }

Vector3 Turned(const Frame& f, Vector3 p) {
  return Vector3Scale(Vector3Add(Vector3Add(Vector3Scale(f.ahead, p.x),
                                            Vector3Scale(f.left, p.y)),
                                 Vector3Scale(f.up, p.z)),
                      f.scale);
}
Vector3 Into(const Frame& f, Vector3 p) {
  return Vector3Add(f.origin, Turned(f, p));
}

Vector3 Local(const Frame& f, Vector3 v) {
  return {Vector3DotProduct(v, f.ahead) / f.scale,
          Vector3DotProduct(v, f.left) / f.scale,
          Vector3DotProduct(v, f.up) / f.scale};
}

// Those of bones stab with their forelegs.
bool Bites(const WalkingSpider& s) { return s.count == kLegs; }

std::span<const Mount> MountsOf(const WalkingSpider& s) {
  if (s.count == kBoneLegs) return kBoneMounts;
  return kMounts;
}

// lead is in seconds along the way and the turn of the body.
Vector3 Aim(const WalkingSpider& s, int leg, float lead, const Ground& ground) {
  Vector3 ahead = Vector3Scale(s.velocity, lead);
  const float far = Vector3Length(ahead);
  const float most = kMostLead * s.size;
  if (far > most) ahead = Vector3Scale(ahead, most / far);
  const float yaw =
      s.yaw + std::clamp(s.turn * lead, -kMostLeadTurn, kMostLeadTurn);
  const Mount& m = MountsOf(s)[leg];
  const float reach = s.count == kBoneLegs ? kBoneReach : kReach;
  const float x = (m.x + reach * std::cos(m.angle)) * kScale * s.size;
  const float y = (m.y + reach * std::sin(m.angle)) * kScale * s.size;
  Vector3 spot = Vector3Add(
      Vector3Add(s.last, ahead),
      Vector3Add(Vector3Scale(AheadOf(yaw), x), Vector3Scale(LeftOf(yaw), y)));
  spot.y = ground.At(spot.x, spot.z) + FootAbove(s.size);
  return spot;
}

float Strayed(const WalkingSpider& s, int half, float lead,
              const Ground& ground) {
  float most = 0.0f;
  for (int leg = 0; leg < s.count; ++leg) {
    if (kHalf[leg] != half) continue;
    const Vector3 aim = Aim(s, leg, lead, ground);
    most = std::max(most, std::hypot(s.legs[leg].foot.x - aim.x,
                                     s.legs[leg].foot.z - aim.z));
  }
  return most;
}

Vector3 Arc(Vector3 from, Vector3 to, float through, float size,
            const Ground& ground) {
  Vector3 at = Vector3Lerp(from, to, Ease(through));
  at.y = std::max(at.y, ground.At(at.x, at.z) + FootAbove(size)) +
         kSwingHeight * size * std::sin(kPi * through);
  return at;
}

// The halves take turns, unless the other one has strayed too far.
void Stride(WalkingSpider& s, float seconds, bool may_step,
            const Ground& ground) {
  const float root = std::sqrt(s.size);
  const float pace =
      Vector3Length(s.velocity) + std::abs(s.turn) * kFootDistance * s.size;
  const bool moving = pace > kMoving;
  const float swing = std::clamp(kStride * s.size / std::max(pace, 1e-3f),
                                 kQuickest * root, kSlowest * root);
  if (s.swinging < 0 && may_step) {
    const float lead = moving ? 0.5f * swing : 0.0f;
    const float wants = (moving ? kTrigger : kSettle) * s.size;
    for (const int half : {s.next, 1 - s.next}) {
      if (Strayed(s, half, lead, ground) > wants) {
        s.swinging = half;
        s.through = 0.0f;
        s.swing_time = swing;
        for (int leg = 0; leg < s.count; ++leg) {
          if (kHalf[leg] == half) s.legs[leg].from = s.legs[leg].foot;
        }
        break;
      }
    }
  }
  if (s.swinging < 0) return;
  // Speeding up hurries the swing, which keeps the feet near their hips.
  s.swing_time = std::min(s.swing_time, swing);
  s.through = std::min(1.0f, s.through + seconds / s.swing_time);
  // Late in the swing the spot stays put, which keeps the foot from skating.
  const float lead = (1.0f - s.through) * s.swing_time + 0.5f * swing;
  for (int leg = 0; leg < s.count; ++leg) {
    if (kHalf[leg] != s.swinging) continue;
    WalkingSpider::Leg& l = s.legs[leg];
    if (s.through < kAiming) l.aim = Aim(s, leg, lead, ground);
    l.foot = s.through < 1.0f ? Arc(l.from, l.aim, s.through, s.size, ground)
                              : l.aim;
  }
  if (s.through >= 1.0f) {
    s.next = 1 - s.swinging;
    s.swinging = -1;
  }
}

void Settle(WalkingSpider& s, float follow, float tilt, const Ground& ground) {
  const Vector3 ahead = AheadOf(s.yaw);
  const Vector3 left = LeftOf(s.yaw);
  std::array<float, kBoneLegs> x{};
  std::array<float, kBoneLegs> y{};
  std::array<float, kBoneLegs> z{};
  const auto count = static_cast<float>(s.count);
  float mean_x = 0.0f;
  float mean_y = 0.0f;
  float mean_z = 0.0f;
  for (int leg = 0; leg < s.count; ++leg) {
    const Vector3 off = Vector3Subtract(s.legs[leg].aim, s.last);
    x[leg] = Vector3DotProduct(off, ahead);
    y[leg] = Vector3DotProduct(off, left);
    z[leg] = s.legs[leg].aim.y;
    mean_x += x[leg] / count;
    mean_y += y[leg] / count;
    mean_z += z[leg] / count;
  }
  // A least squares plane through the feet.
  float bx = 0.0f;
  float xx = 0.0f;
  float cy = 0.0f;
  float yy = 0.0f;
  for (int leg = 0; leg < s.count; ++leg) {
    const float dx = x[leg] - mean_x;
    const float dy = y[leg] - mean_y;
    bx += dx * (z[leg] - mean_z);
    xx += dx * dx;
    cy += dy * (z[leg] - mean_z);
    yy += dy * dy;
  }
  const float pitch =
      std::clamp(std::atan(bx / std::max(xx, 1e-4f)), -kMostTilt, kMostTilt);
  const float roll =
      std::clamp(std::atan(cy / std::max(yy, 1e-4f)), -kMostTilt, kMostTilt);
  const float scale = kScale * s.size;
  // On an edge, the feet below it would draw the body into the floor.
  float plane = mean_z;
  for (const float share : kUnderbody) {
    const float x = share * scale;
    const Vector3 at = Vector3Add(s.last, Vector3Scale(ahead, x));
    plane = std::max(plane, ground.At(at.x, at.z) + FootAbove(s.size) -
                                x * std::tan(pitch) - kBump * s.size);
  }
  const float lift =
      Bites(s) ? kRise * s.rear * (1.0f - s.stab) : kRearHeight * s.rear;
  float standing = plane + kStand * scale + s.size * (lift + s.heave);
  if (s.swinging >= 0) standing -= kBob * s.size * std::sin(kPi * s.through);
  const float lying = plane - FootAbove(s.size) + kLying * scale;
  const float height = Lerp(standing, lying, Ease(s.dying));
  s.height += (height - s.height) * follow;
  s.pitch += (pitch - s.pitch) * tilt;
  s.roll += (roll - s.roll) * tilt;
}

WalkingSpider Placed(const Figure& figure, const Ground& ground) {
  WalkingSpider s;
  s.count = figure.bones ? kBoneLegs : kLegs;
  s.size = SizeOf(figure);
  s.last = figure.position;
  s.yaw = figure.yaw;
  s.dead = figure.to == protocol::MOTION_DEAD;
  s.dying = s.dead ? 1.0f : 0.0f;
  for (int leg = 0; leg < s.count; ++leg) {
    WalkingSpider::Leg& l = s.legs[leg];
    l.foot = l.from = l.aim = Aim(s, leg, 0.0f, ground);
  }
  Settle(s, 1.0f, 1.0f, ground);
  return s;
}

struct Strike {
  float rear = 0.0f;
  float stab = 0.0f;
  float heave = 0.0f;
  float twist = 0.0f;
};

Strike StrikeAt(const Figure& figure) {
  const bool timed =
      figure.swing > 0.0f && figure.hit > 0.0f && figure.hit < figure.swing;
  const float swing = timed ? figure.swing : kSwingSeconds;
  const float hit = timed ? figure.hit : kHitSeconds;
  const float rearing = kRearing * hit;
  const float into = std::fmod(std::max(figure.to_time, 0.0f), swing);
  if (into < rearing) return {.rear = Ease(into / rearing)};
  if (into < hit) {
    const float t = Ease((into - rearing) / (hit - rearing));
    return {.rear = 1.0f - 0.7f * t, .stab = t};
  }
  const float t = Ease((into - hit) / (swing - hit));
  return {.rear = 0.3f * (1.0f - t), .stab = 1.0f - t};
}

// A skill's body over the planted feet.
//
//   rear     __.-----.          slow up, held, and down with the blow
//        _.-'         \_
//   heave up to kHeave, then down to -kSlam where the blow lands all round
//   twist to one side, then across to the other in a sweep
//
//   |---- wind-up ----|blow|---- recovery, by the animator's blend
Strike CastAt(const Figure& figure) {
  const bool round = figure.cast_arc > 1.5f * kPi;
  const float slam = round ? kSlam : 0.0f;
  const float twist = !round && figure.cast_arc > kSweeps ? kTwist : 0.0f;
  if (figure.to != protocol::MOTION_SKILL) {
    const float left = 1.0f - Ease(figure.blend);
    return {.rear = 0.3f * left,
            .stab = left,
            .heave = -slam * left,
            .twist = twist * left};
  }
  const float windup = std::max(figure.cast - kBlow, 0.1f);
  const float into = std::max(figure.to_time, 0.0f);
  if (into < windup) {
    const float up = Ease(into / (kGathering * windup));
    return {.rear = up, .heave = kHeave * up, .twist = -twist * up};
  }
  const float t = Ease((into - windup) / kBlow);
  return {.rear = 1.0f - 0.7f * t,
          .stab = t,
          .heave = Lerp(kHeave, -slam, t),
          .twist = Lerp(-twist, twist, t)};
}

Strike MoveOf(const Figure& figure) {
  if (figure.to == protocol::MOTION_DEAD) return {};
  const bool recovers =
      figure.from == protocol::MOTION_SKILL && figure.blend < 1.0f;
  Strike strike;
  if (figure.cast > 0.0f && (figure.to == protocol::MOTION_SKILL || recovers)) {
    strike = CastAt(figure);
  }
  if (figure.to == protocol::MOTION_ATTACK) {
    const Strike swing = StrikeAt(figure);
    strike.rear = std::max(strike.rear, swing.rear);
    strike.stab = std::max(strike.stab, swing.stab);
  }
  return strike;
}

void Walk(WalkingSpider& s, const Figure& figure, float seconds,
          const Ground& ground) {
  const bool dead = figure.to == protocol::MOTION_DEAD;
  s.size = SizeOf(figure);
  const float smoothing = std::min(1.0f, seconds / kSmoothing);
  Vector3 moved = Vector3Subtract(figure.position, s.last);
  moved.y = 0.0f;
  if (seconds > 0.0f) {
    s.velocity =
        Vector3Lerp(s.velocity, Vector3Scale(moved, 1.0f / seconds), smoothing);
  }
  s.last = figure.position;
  const float before = s.yaw;
  if (!dead) {
    const float gap = std::remainder(figure.yaw - s.yaw, 2.0f * kPi);
    const float most = kTurnSpeed / std::sqrt(s.size) * seconds;
    s.yaw += std::clamp(gap, -most, most);
  }
  const float turned = seconds > 0.0f ? (s.yaw - before) / seconds : 0.0f;
  s.turn = Lerp(s.turn, turned, smoothing);
  s.dead = dead;
  s.dying = dead ? std::min(1.0f, s.dying + seconds / kDying) : 0.0f;
  const Strike strike = MoveOf(figure);
  const float striking = 1.0f - std::exp(-kStriking * seconds);
  s.rear += (strike.rear - s.rear) * striking;
  s.stab += (strike.stab - s.stab) * striking;
  s.heave += (strike.heave - s.heave) * striking;
  s.twist += (strike.twist - s.twist) * striking;
  Stride(s, seconds, !dead, ground);
  Settle(s, 1.0f - std::exp(-kRising * seconds),
         1.0f - std::exp(-kTilting * seconds), ground);
}

Frame FrameOf(const WalkingSpider& s, const Figure& figure) {
  const Vector3 flat_ahead = AheadOf(s.yaw + s.twist);
  const Vector3 flat_left = LeftOf(s.yaw + s.twist);
  const Vector3 vertical = {0.0f, 1.0f, 0.0f};
  const float open = s.rear * (1.0f - s.stab);
  const float nose =
      Bites(s) ? kNoseUp * open - kNoseDown * s.stab : kRearPitch * s.rear;
  const float forth =
      Bites(s) ? kBite * s.stab - kDrawBack * open : kLunge * s.stab;
  const float pitch = s.pitch + nose + kDeadPitch * Ease(s.dying);
  const float roll = s.roll;
  const Vector3 ahead = Vector3Add(Vector3Scale(flat_ahead, std::cos(pitch)),
                                   Vector3Scale(vertical, std::sin(pitch)));
  const Vector3 pitched =
      Vector3Subtract(Vector3Scale(vertical, std::cos(pitch)),
                      Vector3Scale(flat_ahead, std::sin(pitch)));
  Frame f = {.origin = Vector3Add(
                 {figure.position.x, s.height + figure.lift, figure.position.z},
                 Vector3Scale(flat_ahead, forth * s.size)),
             .ahead = ahead,
             .left = Vector3Add(Vector3Scale(flat_left, std::cos(roll)),
                                Vector3Scale(pitched, std::sin(roll))),
             .up = Vector3Subtract(Vector3Scale(pitched, std::cos(roll)),
                                   Vector3Scale(flat_left, std::sin(roll))),
             .scale = kScale * s.size};
  if (figure.lean != 0.0f) {
    const Vector3 across = {std::cos(figure.lean_yaw), 0.0f,
                            -std::sin(figure.lean_yaw)};
    for (Vector3* v : {&f.ahead, &f.left, &f.up}) {
      *v = Vector3RotateByAxisAngle(*v, across, figure.lean);
    }
  }
  return f;
}

Vector3 Raised(int leg) {
  const float side = leg < kLegs / 2 ? 1.0f : -1.0f;
  return {0.10f * std::cos(25 * kDegree), side * 0.10f * std::sin(25 * kDegree),
          0.13f};
}
Vector3 Stabbed(int leg) {
  const float side = leg < kLegs / 2 ? 1.0f : -1.0f;
  return {0.28f * std::cos(10 * kDegree), side * 0.28f * std::sin(10 * kDegree),
          -0.14f};
}

// Seconds of an idle, and of the start and the end.
constexpr float kFuss = 3.2f;
constexpr float kFussEases = 0.4f;
constexpr uint32_t kFussDie = 200;

// What a standing spider does, by the id and the time. `share` is in [0, 1].
struct Fuss {
  enum class What { kClean, kChew };
  What what = What::kClean;
  float seconds = 0.0f;
  float share = 0.0f;
};

Fuss FussOf(const Figure& figure) {
  const bool stands = figure.to == protocol::MOTION_IDLE;
  if (!stands &&
      (figure.from != protocol::MOTION_IDLE || figure.blend >= 1.0f)) {
    return {};
  }
  const float seconds = stands ? figure.to_time : figure.from_time;
  const int slot = FidgetSlot(figure.id, seconds, kFuss);
  const float into = seconds - FidgetStart(figure.id, slot, kFuss, kFuss);
  if (into <= 0.0f || into >= kFuss) {
    return {};
  }
  const auto roll = [&](uint32_t die) {
    return Chance(figure.id, static_cast<uint32_t>(slot), kFussDie + die);
  };
  return {.what = static_cast<Fuss::What>(2.0f * roll(0)),
          .seconds = into,
          .share = Ease(std::min(into, kFuss - into) / kFussEases) *
                   (stands ? 1.0f : 1.0f - figure.blend)};
}

float Wave(float hertz, float seconds) {
  return std::sin(2.0f * kPi * hertz * seconds);
}

// From the hip. The forelegs rub each other at the fangs.
Vector3 Cleaning(int leg, float seconds) {
  const float side = leg == kStrikingLeft ? 1.0f : -1.0f;
  return {0.13f, -0.012f * side, 0.03f + 0.055f * side * Wave(2.2f, seconds)};
}

// From 0 to 1, how far apart the fangs are.
float Gape(const WalkingSpider& s, const Fuss& fuss) {
  const float chewing =
      fuss.what == Fuss::What::kChew
          ? 0.3f * fuss.share * (1.0f + Wave(1.3f, fuss.seconds))
          : 0.0f;
  return std::max(chewing, s.rear * (1.0f - s.stab));
}

Vector3 Curled(float angle) {
  return {0.07f * std::cos(angle), 0.07f * std::sin(angle), -0.02f};
}
float Folded(float dying, int leg) {
  const int order = 2 * (leg % 4) + leg / 4;
  return Ease(dying * 1.4f - 0.05f * static_cast<float>(order));
}

struct Bent {
  Vector3 knee;
  Vector3 foot;
};

// In the plane through the hip and the target, with the knee up.
Bent Reach(Vector3 to, float angle) {
  const float out = std::hypot(to.x, to.y);
  const float across = out > 1e-5f ? to.x / out : std::cos(angle);
  const float along = out > 1e-5f ? to.y / out : std::sin(angle);
  const float wanted = std::hypot(out, to.z);
  const float d = std::clamp(wanted, kShortest, kLongest);
  const float slope = std::atan2(to.z, out);
  const float cosine =
      (kFemur * kFemur + d * d - kTibia * kTibia) / (2.0f * kFemur * d);
  const float rise = slope + std::acos(std::clamp(cosine, -1.0f, 1.0f));
  const float knee_out = kFemur * std::cos(rise);
  const float foot_out = d * std::cos(slope);
  return {
      .knee = {across * knee_out, along * knee_out, kFemur * std::sin(rise)},
      .foot = {across * foot_out, along * foot_out, d * std::sin(slope)}};
}

Matrix Columns(Vector3 a, Vector3 b, Vector3 c, Vector3 t) {
  return {a.x, b.x, c.x, t.x, a.y, b.y, c.y, t.y,
          a.z, b.z, c.z, t.z, 0,   0,   0,   1};
}

Color Shade(const std::array<float, 3>& rgb, Color tint) {
  return ColorTint({static_cast<unsigned char>(rgb[0] * 255),
                    static_cast<unsigned char>(rgb[1] * 255),
                    static_cast<unsigned char>(rgb[2] * 255), 255},
                   tint);
}

void AddBall(std::vector<SpiderPart>& parts, Vector3 at, Vector3 a, Vector3 b,
             Vector3 c, Color color) {
  parts.push_back({.transform = Columns(a, b, c, at), .color = color});
}

// The determinant stays positive, which keeps the cylinder's faces outward.
void AddLimb(std::vector<SpiderPart>& parts, Vector3 from, Vector3 to,
             float radius, Color color) {
  const Vector3 span = Vector3Subtract(to, from);
  const float length = Vector3Length(span);
  const Vector3 axis = length > 1e-6f ? Vector3Scale(span, 1.0f / length)
                                      : Vector3{0.0f, 1.0f, 0.0f};
  const Vector3 helper = std::abs(axis.y) < 0.9f ? Vector3{0.0f, 1.0f, 0.0f}
                                                 : Vector3{1.0f, 0.0f, 0.0f};
  const Vector3 side = Vector3Normalize(Vector3CrossProduct(axis, helper));
  const Vector3 other = Vector3CrossProduct(side, axis);
  const Vector3 a = Vector3Scale(side, radius);
  const Vector3 c = Vector3Scale(other, radius);
  parts.push_back({.transform = Columns(a, span, c, from),
                   .shape = SpiderPart::Shape::kLimb,
                   .color = color});
  for (const Vector3 end : {from, to}) {
    AddBall(parts, end, a, Vector3Scale(axis, radius), c, color);
  }
}

// A ball drawn out to a point at each end.
void AddSpindle(std::vector<SpiderPart>& parts, Vector3 from, Vector3 to,
                float radius, Color color) {
  AddLimb(parts, from, to, radius, color);
  parts.resize(parts.size() - 2);
  Matrix& m = parts.back().transform;
  m.m4 *= 0.5f;
  m.m5 *= 0.5f;
  m.m6 *= 0.5f;
  m.m12 += m.m4;
  m.m13 += m.m5;
  m.m14 += m.m6;
  parts.back().shape = SpiderPart::Shape::kBall;
}

// As AddLimb, but narrower to the far end and without balls.
void AddTaper(std::vector<SpiderPart>& parts, Vector3 from, Vector3 to,
              float radius, Color color) {
  AddLimb(parts, from, to, radius, color);
  parts.resize(parts.size() - 2);
  parts.back().shape = SpiderPart::Shape::kTaper;
}

// With a knuckle at each end.
void AddBoneLimb(std::vector<SpiderPart>& parts, Vector3 from, Vector3 to,
                 float knuckle, float thin, float far_knuckle, Color color) {
  const std::size_t first = parts.size();
  AddLimb(parts, from, to, thin, color);
  const auto grow = [&parts](std::size_t ball, float times) {
    Matrix& m = parts[ball].transform;
    for (float* share :
         {&m.m0, &m.m1, &m.m2, &m.m4, &m.m5, &m.m6, &m.m8, &m.m9, &m.m10}) {
      *share *= times;
    }
  };
  grow(first + 1, knuckle / thin);
  grow(first + 2, far_knuckle / thin);
}

constexpr std::array<float, 3> kBone = {0.9f, 0.86f, 0.76f};

// In meters from the thorax's middle, with x ahead and z up.
//
//        .-+-+-+-.        kSpine, a tail that arches over the ribs
//      +'  | | |  '+
//  O--+    ) ) )    \     the skull, the plate that the legs are on, 6 pairs
//  skull   ribs    tip    of ribs around the heart
constexpr std::array<Vector3, 10> kSpine = {{{0.085f, 0.0f, 0.03f},
                                             {0.045f, 0.0f, 0.032f},
                                             {0.0f, 0.0f, 0.035f},
                                             {-0.045f, 0.0f, 0.045f},
                                             {-0.09f, 0.0f, 0.066f},
                                             {-0.135f, 0.0f, 0.085f},
                                             {-0.18f, 0.0f, 0.09f},
                                             {-0.225f, 0.0f, 0.078f},
                                             {-0.265f, 0.0f, 0.048f},
                                             {-0.295f, 0.0f, 0.005f}}};
constexpr Vector3 kHeartAt = {-0.165f, 0.0f, 0.005f};
constexpr float kHeart = 0.026f;
constexpr Vector3 kSkullAt = {0.125f, 0.0f, 0.045f};
constexpr float kSkull = 0.062f;

void AddSkeleton(std::vector<SpiderPart>& parts, const Frame& f, Color bone,
                 Color heart) {
  const float scale = f.scale;
  for (std::size_t k = 0; k < kSpine.size(); ++k) {
    const float size = k == 0 || k + 1 == kSpine.size() ? 0.009f : 0.0135f;
    AddBall(parts, Into(f, kSpine[k]), Vector3Scale(f.ahead, size * scale),
            Vector3Scale(f.left, 1.25f * size * scale),
            Vector3Scale(f.up, size * scale), bone);
    if (k + 1 < kSpine.size()) {
      AddLimb(parts, Into(f, kSpine[k]), Into(f, kSpine[k + 1]), 0.006f * scale,
              bone);
    }
    // The spines on the back lean to the rear.
    const float tall = k < 2 ? 0.02f : 0.042f;
    AddLimb(parts, Into(f, kSpine[k]),
            Into(f, Vector3Add(kSpine[k], {-0.5f * tall, 0.0f, tall})),
            0.0042f * scale, bone);
  }
  // From the spine to the hips.
  for (const Mount& m : kBoneMounts) {
    AddLimb(parts, Into(f, {0.8f * m.x, 0.0f, 0.03f}),
            Into(f, {m.x, m.y, 0.0f}), 0.0085f * scale, bone);
  }
  constexpr std::array<float, 6> kWide = {0.058f, 0.076f, 0.086f,
                                          0.084f, 0.07f,  0.048f};
  for (std::size_t k = 0; k < kWide.size(); ++k) {
    const Vector3 root = kSpine[k + 3];
    const float wide = kWide[k];
    const float deep = 1.5f * wide;
    for (const float side : {1.0f, -1.0f}) {
      // Down and round to the front, open below.
      const auto on = [&](float turn) {
        return Vector3{root.x + 0.03f * std::sin(0.5f * turn),
                       side * wide * std::sin(turn),
                       root.z - 0.5f * deep * (1.0f - std::cos(turn))};
      };
      constexpr int kBends = 5;
      constexpr float kRound = 0.84f * kPi;
      for (int bend = 0; bend < kBends; ++bend) {
        const float share = static_cast<float>(bend) / kBends;
        AddLimb(parts, Into(f, on(kRound * share)),
                Into(f, on(kRound * (share + 1.0f / kBends))),
                (0.0075f - 0.0035f * share) * scale, bone);
      }
    }
  }
  const float beat = kHeart * scale;
  AddBall(parts, Into(f, kHeartAt), Vector3Scale(f.ahead, beat),
          Vector3Scale(f.left, beat), Vector3Scale(f.up, beat), heart);
  parts.back().glow = 0.75f;
  const float skull = kSkull * scale;
  AddBall(parts, Into(f, kSkullAt), Vector3Scale(f.left, skull),
          Vector3Scale(f.up, skull), Vector3Scale(f.ahead, skull), bone);
  parts.back().shape = SpiderPart::Shape::kSkull;
}

// In meters from the thorax's middle, with x ahead and z up.
//
//                 .---.  __
//     .--~~~--.  / o o \/  \      eyes over the jaws, with a feeler on
//   =(  folium )-|  o O |    |     each side
//     '--___--'   \__(_(_/   '
//   spinnerets waist   fangs
void AddBody(std::vector<SpiderPart>& parts, const Frame& f, float open,
             Color tint) {
  const auto ellipsoid = [&](Vector3 at, Vector3 size,
                             const std::array<float, 3>& rgb) {
    AddBall(parts, Into(f, at), Vector3Scale(f.ahead, size.x * f.scale),
            Vector3Scale(f.left, size.y * f.scale),
            Vector3Scale(f.up, size.z * f.scale), Shade(rgb, tint));
  };
  const auto ball = [&](Vector3 at, float radius,
                        const std::array<float, 3>& rgb) {
    ellipsoid(at, {radius, radius, radius}, rgb);
  };
  ellipsoid({}, kThorax, kThoraxColor);
  ellipsoid(kAbdomenAt, kAbdomen, kAbdomenColor);
  parts.back().shape = SpiderPart::Shape::kAbdomen;
  ellipsoid(kHeadAt, kHead, kThoraxColor);
  ball(kWaistAt, kWaist, kJointColor);
  for (const float side : {1.0f, -1.0f}) {
    const auto on = [side](Vector3 p) { return Vector3{p.x, side * p.y, p.z}; };
    ellipsoid(on(kSpinneretAt), kSpinneret, kJointColor);
    for (const Eye& eye : kEyes) {
      ball(on(eye.at), eye.radius, kEyeColor);
      parts.back().glow = 0.35f;
    }
    const Vector3 apart = Vector3Scale({0.004f, 0.01f, 0.0f}, open);
    ellipsoid(on(Vector3Add(kJawAt, apart)), kJaw, kJawColor);
    const Vector3 root = Vector3Add(kFangFrom, apart);
    const Vector3 fang =
        Vector3Add(kFangTo, Vector3Scale({0.055f, 0.026f, 0.02f}, open));
    AddSpindle(parts, Into(f, on(root)), Into(f, on(fang)),
               kFangRadius * f.scale, Shade(kFangColor, tint));
    const float feeler = kFeelerRadius * f.scale;
    const Vector3 bend = Into(f, on(kFeeler[1]));
    AddTaper(parts, Into(f, on(kFeeler[0])), bend, feeler,
             Shade(kLegColor, tint));
    ball(on(kFeeler[1]), 0.72f * kFeelerRadius, kJointColor);
    AddTaper(parts, bend, Into(f, on(kFeeler[2])), 0.72f * feeler,
             Shade(kLegColor, tint));
    ball(on(kFeeler[2]), 0.6f * kFeelerRadius, kJointColor);
  }
}

Vector3 AnkleOf(const Frame& f, Vector3 hip, Vector3 knee, Vector3 foot) {
  const Vector3 shin = Vector3Subtract(foot, knee);
  const Vector3 thigh = Vector3Subtract(knee, hip);
  const Vector3 out = Vector3Subtract(
      thigh, Vector3Scale(shin, Vector3DotProduct(thigh, shin) /
                                    Vector3DotProduct(shin, shin)));
  return Vector3Add(Vector3Lerp(knee, foot, kAnkle),
                    Vector3Scale(Vector3Normalize(out), kBow * f.scale));
}

// A thigh, a shin and a foot, with balls at the hip, the joints and the claw.
void AddLeg(std::vector<SpiderPart>& parts, const Frame& f, Vector3 hip,
            Vector3 knee, Vector3 foot, Color tint) {
  const Vector3 ankle = AnkleOf(f, hip, knee, foot);
  const Color joint = Shade(kJointColor, tint);
  const Color leg = Shade(kLegColor, tint);
  const auto ball = [&](Vector3 at, float radius) {
    const float r = radius * f.scale;
    AddBall(parts, at, Vector3Scale(f.ahead, r), Vector3Scale(f.left, r),
            Vector3Scale(f.up, r), joint);
  };
  ball(hip, kCoxa);
  AddTaper(parts, hip, knee, kFemurRadius * f.scale, leg);
  ball(knee, 1.12f * kShinRadius);
  AddTaper(parts, knee, ankle, kShinRadius * f.scale, leg);
  ball(ankle, 1.05f * kFootRadius);
  AddTaper(parts, ankle, foot, kFootRadius * f.scale, leg);
  ball(foot, kClaw);
}

void AddBoneLeg(std::vector<SpiderPart>& parts, const Frame& f, Vector3 hip,
                Vector3 knee, Vector3 foot, Color bone) {
  const Vector3 ankle = AnkleOf(f, hip, knee, foot);
  const auto limb = [&](Vector3 from, Vector3 to, float knuckle, float thin,
                        float far_knuckle) {
    AddBoneLimb(parts, from, to, knuckle * f.scale, thin * f.scale,
                far_knuckle * f.scale, bone);
  };
  limb(hip, knee, 0.016f, 0.0085f, 0.017f);
  limb(knee, ankle, 0.013f, 0.0065f, 0.0135f);
  limb(ankle, foot, 0.01f, 0.005f, kClaw);
}

// How wide a taper is at the far end, next to 1 at the near end.
constexpr float kNarrow = 0.62f;

}  // namespace

Triangles TaperFaces() {
  constexpr int kSides = 8;
  constexpr std::array<float, 5> kRings = {0.0f, 0.2f, 0.5f, 0.7f, 1.0f};
  constexpr Color kBand{98, 74, 66, 255};
  Triangles taper;
  for (std::size_t ring = 0; ring + 1 < kRings.size(); ++ring) {
    const Color color = ring % 2 == 0 ? kBand : WHITE;
    const auto at = [&](float y, int side) {
      const float turn = 2.0f * kPi * static_cast<float>(side) / kSides;
      const float r = 1.0f - (1.0f - kNarrow) * y;
      return Vector3{r * std::sin(turn), y, r * std::cos(turn)};
    };
    const auto out = [](Vector3 p) {
      return Vector3Normalize({p.x, 0.0f, p.z});
    };
    for (int side = 0; side < kSides; ++side) {
      const Vector3 a = at(kRings[ring], side);
      const Vector3 b = at(kRings[ring], side + 1);
      const Vector3 c = at(kRings[ring + 1], side + 1);
      const Vector3 d = at(kRings[ring + 1], side);
      taper.Add({a, b, c}, {out(a), out(b), out(c)}, {color, color, color});
      taper.Add({a, c, d}, {out(a), out(c), out(d)}, {color, color, color});
    }
  }
  return taper;
}

// Rings from the waist to the spinnerets, with the sectors of a side counted
// from the top.
//
//   sector  0   1   2   3   4 .. 11
//           ^   the leaf  |\  the flank
//           chevrons      |_\ a tooth a ring
Triangles AbdomenFaces() {
  constexpr int kRings = 14;
  constexpr int kSectors = 12;
  constexpr int kLeaf = 3;
  constexpr Color kDark{74, 48, 44, 255};
  constexpr Color kFlank{128, 92, 74, 255};
  const auto at = [](int ring, float sector, float side) {
    const float along = kPi * static_cast<float>(ring) / kRings;
    const float x = std::cos(along);
    const float r = std::sin(along) * (1.0f - 0.2f * x);
    const float turn = kPi * sector / kSectors;
    return Vector3{x, side * r * std::sin(turn), r * std::cos(turn)};
  };
  Triangles abdomen;
  const auto add = [&abdomen](Vector3 a, Vector3 b, Vector3 c, Color color) {
    const Vector3 across =
        Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
    if (Vector3DotProduct(across, Vector3Add(a, Vector3Add(b, c))) < 0.0f) {
      std::swap(b, c);
    }
    abdomen.Add({a, b, c},
                {Vector3Normalize(a), Vector3Normalize(b), Vector3Normalize(c)},
                {color, color, color});
  };
  for (const float side : {1.0f, -1.0f}) {
    for (int ring = 0; ring < kRings; ++ring) {
      for (int sector = 0; sector < kSectors; ++sector) {
        const auto s = static_cast<float>(sector);
        const Vector3 a = at(ring, s, side);
        const Vector3 b = at(ring, s + 1, side);
        const Vector3 c = at(ring + 1, s + 1, side);
        const Vector3 d = at(ring + 1, s, side);
        Color inner = sector < kLeaf ? kDark : kFlank;
        const Color outer = inner;
        const bool chevron = sector == 0 && ring % 3 == 1;
        if (sector == kLeaf || chevron) inner = WHITE;
        add(a, d, c, inner);
        add(a, c, b, outer);
      }
    }
  }
  return abdomen;
}

Triangles SkullFaces() {
  const std::vector<SkinCorner>& corners = CarvedSkull();
  Triangles skull;
  for (std::size_t k = 0; k + 2 < corners.size(); k += 3) {
    const SkinCorner& a = corners[k];
    const SkinCorner& b = corners[k + 1];
    const SkinCorner& c = corners[k + 2];
    skull.Add({a.at, b.at, c.at}, {a.normal, b.normal, c.normal},
              {a.color, b.color, c.color});
  }
  return skull;
}

void Spiders::Update(const std::vector<Figure>& figures, float seconds,
                     const Grounds& grounds) {
  const auto start = std::chrono::steady_clock::now();
  seconds = std::clamp(seconds, 0.0f, kMostSeconds);
  for (auto& [id, s] : spiders_) s.seen = false;
  for (const Figure& figure : figures) {
    if (!figure.spider) continue;
    const Ground ground{.grounds = grounds,
                        .flat = figure.position.y,
                        .climb = kClimb * SizeOf(figure)};
    auto [it, fresh] = spiders_.try_emplace(figure.id);
    WalkingSpider& s = it->second;
    const Vector3 moved = Vector3Subtract(figure.position, s.last);
    const bool back = s.dead && figure.to != protocol::MOTION_DEAD;
    if (fresh || back || std::hypot(moved.x, moved.z) > kJump) {
      s = Placed(figure, ground);
    } else {
      Walk(s, figure, seconds, ground);
    }
    s.seen = true;
  }
  std::erase_if(spiders_, [](const auto& entry) { return !entry.second.seen; });
  milliseconds_ = std::chrono::duration<float, std::milli>(
                      std::chrono::steady_clock::now() - start)
                      .count();
}

std::vector<SpiderPart> Spiders::Parts(const Figure& figure) const {
  const auto found = spiders_.find(figure.id);
  const Grounds none;
  WalkingSpider s =
      found != spiders_.end()
          ? found->second
          : Placed(figure, Ground{.grounds = none, .flat = figure.position.y});
  const Fuss fuss = FussOf(figure);
  s.pitch += 0.14f * fuss.share;
  const Frame f = FrameOf(s, figure);
  const Color tint = figure.color;
  std::vector<SpiderPart> parts;
  parts.reserve(kBodyParts + 9 * s.count);
  // Stained with a faction's color, not dyed.
  const bool held = figure.faction_color.a > 0;
  const Color bone = Shade(kBone, held ? ColorLerp(WHITE, tint, 0.4f) : tint);
  if (figure.bones) {
    constexpr Color kEmber{255, 122, 40, 255};
    AddSkeleton(parts, f, bone, held ? figure.faction_color : kEmber);
  } else {
    AddBody(parts, f, Gape(s, fuss), tint);
  }
  for (int leg = 0; leg < s.count; ++leg) {
    const Mount& m = MountsOf(s)[leg];
    const Vector3 hip = Into(f, {m.x, m.y, 0.0f});
    Vector3 to = Local(f, Vector3Subtract(s.legs[leg].foot, hip));
    if (leg == kStrikingLeft || leg == kStrikingRight) {
      if (fuss.what == Fuss::What::kClean) {
        to = Vector3Lerp(to, Cleaning(leg, fuss.seconds), fuss.share);
      }
      if (!Bites(s)) {
        to = Vector3Lerp(to, Raised(leg), s.rear);
        to = Vector3Lerp(to, Stabbed(leg), s.stab);
      }
    }
    if (s.dying > 0.0f) {
      to = Vector3Lerp(to, Curled(m.angle), Folded(s.dying, leg));
    }
    const Bent bent = Reach(to, m.angle);
    const Vector3 knee = Vector3Add(hip, Turned(f, bent.knee));
    const Vector3 foot = Vector3Add(hip, Turned(f, bent.foot));
    if (figure.bones) {
      AddBoneLeg(parts, f, hip, knee, foot, bone);
      continue;
    }
    AddLeg(parts, f, hip, knee, foot, tint);
  }
  return parts;
}

}  // namespace nanommo
