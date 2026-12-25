#include "client/figures/spiders.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <span>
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
// Five pairs for the spiders of bones, with the last one behind the others.
constexpr std::array<Mount, kBoneLegs> kBoneMounts = {{
    {0.0520f, 0.0250f, 30 * kDegree},
    {0.0300f, 0.0433f, 60 * kDegree},
    {0.0000f, 0.0500f, 90 * kDegree},
    {-0.0300f, 0.0433f, 120 * kDegree},
    {0.0520f, -0.0250f, -30 * kDegree},
    {0.0300f, -0.0433f, -60 * kDegree},
    {0.0000f, -0.0500f, -90 * kDegree},
    {-0.0300f, -0.0433f, -120 * kDegree},
    {-0.0520f, 0.0250f, 150 * kDegree},
    {-0.0520f, -0.0250f, -150 * kDegree},
}};
// Neighbors alternate, from L1 to L4, then R1 to R4, L5 and R5.
constexpr std::array<int, kBoneLegs> kHalf = {0, 1, 0, 1, 1, 0, 1, 0, 0, 1};
// In meters.
constexpr float kFemur = 0.16f;
constexpr float kTibia = 0.24f;
constexpr float kReach = 0.1226f + 0.0821f;
constexpr float kStand = 0.2255f - 0.1028f;
constexpr float kShortest = kTibia - kFemur + 0.01f;
constexpr float kLongest = 0.995f * (kFemur + kTibia);
constexpr float kCoxa = 0.014f;
constexpr float kFemurRadius = 0.011f;
constexpr float kTibiaRadius = 0.008f;
constexpr Vector3 kThorax = {0.08f, 0.07f, 0.04f};
constexpr Vector3 kAbdomen = {0.11f, 0.09f, 0.075f};
constexpr Vector3 kAbdomenAt = {-0.17f, 0.0f, 0.03f};
constexpr float kEye = 0.012f;
constexpr Vector3 kEyeAt = {0.07f, 0.025f, 0.02f};
constexpr std::array<float, 3> kThoraxColor = {0.28f, 0.22f, 0.18f};
constexpr std::array<float, 3> kAbdomenColor = {0.33f, 0.26f, 0.2f};
constexpr std::array<float, 3> kEyeColor = {0.05f, 0.05f, 0.05f};
constexpr std::array<float, 3> kCoxaColor = {0.25f, 0.2f, 0.17f};
constexpr std::array<float, 3> kFemurColor = {0.3f, 0.24f, 0.2f};
constexpr std::array<float, 3> kTibiaColor = {0.22f, 0.18f, 0.15f};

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
// The share of a swing in which its foot is aimed afresh.
constexpr float kAiming = 0.7f;
// In meters.
constexpr float kSwingHeight = 0.22f;
constexpr float kBob = 0.04f;
// In seconds, as the server's updates come twenty times a second.
constexpr float kSmoothing = 0.15f;
// In meters a frame, past which the spider starts afresh.
constexpr float kJump = 3.0f;
// The share of the gap left after a second is e to the minus these.
constexpr float kRising = 12.0f;
constexpr float kTilting = 8.0f;
constexpr float kMostTilt = 0.5f;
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
constexpr int kStrikingLeft = 0;
constexpr int kStrikingRight = 4;

// In seconds, meters at the model's size, and radians.
constexpr float kDying = 0.8f;
constexpr float kLying = 0.05f;
constexpr float kDeadPitch = 0.12f;

struct Ground {
  const Terrain* terrain = nullptr;
  float flat = 0.0f;

  float At(float x, float z) const {
    return terrain != nullptr ? terrain->HeightUnder(x, flat, z) : flat;
  }
};

struct Frame {
  Vector3 origin;
  Vector3 ahead;
  Vector3 left;
  Vector3 up;
  float scale = kScale;
};

// A figure's yaw turns it from z, which puts its left along x.
Vector3 AheadOf(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }
Vector3 LeftOf(float yaw) { return {std::cos(yaw), 0.0f, -std::sin(yaw)}; }

float Ease(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float SizeOf(const Figure& figure) {
  return figure.height > 0.0f ? figure.height : 1.0f;
}

float FootAbove(float size) { return kTibiaRadius * kScale * size; }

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

std::span<const Mount> MountsOf(const WalkingSpider& s) {
  if (s.count == kBoneLegs) return kBoneMounts;
  return kMounts;
}

// lead is in seconds along the body's way and its turn.
Vector3 Aim(const WalkingSpider& s, int leg, float lead, const Ground& ground) {
  Vector3 ahead = Vector3Scale(s.velocity, lead);
  const float far = Vector3Length(ahead);
  const float most = kMostLead * s.size;
  if (far > most) ahead = Vector3Scale(ahead, most / far);
  const float yaw =
      s.yaw + std::clamp(s.turn * lead, -kMostLeadTurn, kMostLeadTurn);
  const Mount& m = MountsOf(s)[leg];
  const float x = (m.x + kReach * std::cos(m.angle)) * kScale * s.size;
  const float y = (m.y + kReach * std::sin(m.angle)) * kScale * s.size;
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

void Settle(WalkingSpider& s, float follow, float tilt) {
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
  float standing = mean_z + kStand * scale + kRearHeight * s.size * s.rear;
  if (s.swinging >= 0) standing -= kBob * s.size * std::sin(kPi * s.through);
  const float lying = mean_z - FootAbove(s.size) + kLying * scale;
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
  Settle(s, 1.0f, 1.0f);
  return s;
}

struct Strike {
  float rear = 0.0f;
  float stab = 0.0f;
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
  const Strike strike = figure.to == protocol::MOTION_ATTACK && !dead
                            ? StrikeAt(figure)
                            : Strike{};
  const float striking = 1.0f - std::exp(-kStriking * seconds);
  s.rear += (strike.rear - s.rear) * striking;
  s.stab += (strike.stab - s.stab) * striking;
  Stride(s, seconds, !dead, ground);
  Settle(s, 1.0f - std::exp(-kRising * seconds),
         1.0f - std::exp(-kTilting * seconds));
}

Frame FrameOf(const WalkingSpider& s, const Figure& figure) {
  const Vector3 flat_ahead = AheadOf(s.yaw);
  const Vector3 flat_left = LeftOf(s.yaw);
  const Vector3 vertical = {0.0f, 1.0f, 0.0f};
  const float pitch =
      s.pitch + kRearPitch * s.rear + kDeadPitch * Ease(s.dying);
  const float roll = s.roll;
  const Vector3 ahead = Vector3Add(Vector3Scale(flat_ahead, std::cos(pitch)),
                                   Vector3Scale(vertical, std::sin(pitch)));
  const Vector3 pitched =
      Vector3Subtract(Vector3Scale(vertical, std::cos(pitch)),
                      Vector3Scale(flat_ahead, std::sin(pitch)));
  Frame f = {.origin = Vector3Add(
                 {figure.position.x, s.height + figure.lift, figure.position.z},
                 Vector3Scale(flat_ahead, kLunge * s.size * s.stab)),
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
  return {0.25f * std::cos(15 * kDegree), side * 0.25f * std::sin(15 * kDegree),
          -0.14f};
}

// Seconds of an idle, and of its start and its end.
constexpr float kFuss = 3.2f;
constexpr float kFussEases = 0.4f;
constexpr uint32_t kFussDie = 200;

// What a standing spider does, by its id and the time. `share` is in [0, 1].
struct Fuss {
  enum class What { kClean, kFeel, kBounce };
  What what = What::kClean;
  int leg = kStrikingLeft;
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
  return {.what = static_cast<Fuss::What>(3.0f * roll(0)),
          .leg = roll(1) < 0.5f ? kStrikingLeft : kStrikingRight,
          .seconds = into,
          .share = Ease(std::min(into, kFuss - into) / kFussEases) *
                   (stands ? 1.0f : 1.0f - figure.blend)};
}

float Wave(float hertz, float seconds) {
  return std::sin(2.0f * kPi * hertz * seconds);
}

void Pose(WalkingSpider& s, const Fuss& fuss) {
  if (fuss.what == Fuss::What::kBounce) {
    s.height += 0.35f * kStand * kScale * s.size * fuss.share *
                Wave(1.6f, fuss.seconds);
  } else {
    s.pitch += 0.14f * fuss.share;
  }
}

// From the hip. The forelegs rub each other at the fangs, or one feels ahead.
Vector3 Fussing(int leg, const Fuss& fuss) {
  const float side = leg == kStrikingLeft ? 1.0f : -1.0f;
  if (fuss.what == Fuss::What::kClean) {
    return {0.13f, -0.012f * side,
            0.03f + 0.055f * side * Wave(2.2f, fuss.seconds)};
  }
  return {0.22f, side * 0.05f + 0.11f * Wave(0.7f, fuss.seconds),
          0.04f + 0.07f * Wave(1.1f, fuss.seconds)};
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
    // The spines on its back lean to the rear.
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

}  // namespace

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
                     const Terrain* terrain) {
  const auto start = std::chrono::steady_clock::now();
  seconds = std::clamp(seconds, 0.0f, kMostSeconds);
  for (auto& [id, s] : spiders_) s.seen = false;
  for (const Figure& figure : figures) {
    if (!figure.spider) continue;
    const Ground ground{.terrain = terrain, .flat = figure.position.y};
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
  WalkingSpider s = found != spiders_.end()
                        ? found->second
                        : Placed(figure, Ground{.flat = figure.position.y});
  const Fuss fuss = FussOf(figure);
  Pose(s, fuss);
  const Frame f = FrameOf(s, figure);
  const Color tint = figure.color;
  std::vector<SpiderPart> parts;
  parts.reserve(4 + 7 * s.count);
  const auto ellipsoid = [&](Vector3 at, Vector3 size,
                             const std::array<float, 3>& rgb) {
    AddBall(parts, Into(f, at), Vector3Scale(f.ahead, size.x * f.scale),
            Vector3Scale(f.left, size.y * f.scale),
            Vector3Scale(f.up, size.z * f.scale), Shade(rgb, tint));
  };
  // Stained with a faction's color, not dyed.
  const bool held = figure.faction_color.a > 0;
  const Color bone = Shade(kBone, held ? ColorLerp(WHITE, tint, 0.4f) : tint);
  if (figure.bones) {
    constexpr Color kEmber{255, 122, 40, 255};
    AddSkeleton(parts, f, bone, held ? figure.faction_color : kEmber);
  } else {
    ellipsoid({}, kThorax, kThoraxColor);
    ellipsoid(kAbdomenAt, kAbdomen, kAbdomenColor);
    for (const float side : {1.0f, -1.0f}) {
      ellipsoid({kEyeAt.x, side * kEyeAt.y, kEyeAt.z}, {kEye, kEye, kEye},
                kEyeColor);
    }
  }
  for (int leg = 0; leg < s.count; ++leg) {
    const Mount& m = MountsOf(s)[leg];
    const Vector3 hip = Into(f, {m.x, m.y, 0.0f});
    Vector3 to = Local(f, Vector3Subtract(s.legs[leg].foot, hip));
    if (leg == kStrikingLeft || leg == kStrikingRight) {
      if (fuss.what == Fuss::What::kClean ||
          (fuss.what == Fuss::What::kFeel && fuss.leg == leg)) {
        to = Vector3Lerp(to, Fussing(leg, fuss), fuss.share);
      }
      to = Vector3Lerp(to, Raised(leg), s.rear);
      to = Vector3Lerp(to, Stabbed(leg), s.stab);
    }
    if (s.dying > 0.0f) {
      to = Vector3Lerp(to, Curled(m.angle), Folded(s.dying, leg));
    }
    const Bent bent = Reach(to, m.angle);
    const Vector3 knee = Vector3Add(hip, Turned(f, bent.knee));
    const Vector3 foot = Vector3Add(hip, Turned(f, bent.foot));
    if (figure.bones) {
      AddBoneLimb(parts, hip, knee, 0.016f * f.scale, 0.0085f * f.scale,
                  0.017f * f.scale, bone);
      AddBoneLimb(parts, knee, foot, 0.013f * f.scale, 0.0065f * f.scale,
                  kTibiaRadius * f.scale, bone);
      continue;
    }
    const float coxa = kCoxa * f.scale;
    AddBall(parts, hip, Vector3Scale(f.ahead, coxa), Vector3Scale(f.left, coxa),
            Vector3Scale(f.up, coxa), Shade(kCoxaColor, tint));
    AddLimb(parts, hip, knee, kFemurRadius * f.scale, Shade(kFemurColor, tint));
    AddLimb(parts, knee, foot, kTibiaRadius * f.scale,
            Shade(kTibiaColor, tint));
  }
  return parts;
}

}  // namespace nanommo
