#include "client/figures/spiders.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <numbers>
#include <vector>

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;
constexpr float kScale = Spiders::kScale;
constexpr int kLegs = 8;

// The body, in metres at the size the model was made at, which the game
// draws kScale times larger. The spider looks along its own x, with y to its
// left and z up, and the middle of its thorax is where those meet.
//
// Where each leg's hip sits on the thorax, and the way the leg points, in
// radians from straight ahead, to the left for the left legs, from L1 to L4
// and then R1 to R4, as common/reinforcement-learning/model.cc has them.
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
// Which half of the legs each one steps with, in an alternating tetrapod, as
// most spiders walk. L1, R2, L3 and R4 swing together while the other four
// hold the body up, and then they trade.
constexpr std::array<int, kLegs> kHalf = {0, 1, 0, 1, 1, 0, 1, 0};
// A femur 16 cm long rises 40 degrees from the hip, and a tibia 24 cm long
// falls 70 degrees from the knee to the foot. Standing, the foot is this far
// out from its hip and this far below it.
constexpr float kFemur = 0.16f;
constexpr float kTibia = 0.24f;
constexpr float kReach = 0.1226f + 0.0821f;
constexpr float kStand = 0.2255f - 0.1028f;
// The shortest and longest a leg reaches, from its hip to its foot, short of
// folding flat or of straightening.
constexpr float kShortest = kTibia - kFemur + 0.01f;
constexpr float kLongest = 0.995f * (kFemur + kTibia);
// The balls and limbs, by their radii and colours.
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

// The gait, in the game's metres and seconds, for a spider of height 1. A
// bigger spider's lengths grow with its height, and its times with the square
// root of its height, which gives it slower, heavier steps. The body turns
// after its figure this fast, in radians a second, divided by that root.
constexpr float kTurnSpeed = 2.5f;
// A foot is planted for as long as the other half swings, while the body goes
// on by about this far, which sets the steps' pace from the spider's own. A
// swing takes no longer than kSlowest and no less than kQuickest, which at
// the monsters' walk of 1.8 m/s is 0.3 s, and at their run of 3.1 m/s 0.18 s.
// For a spider of height 3.2, both come to 0.54 s.
constexpr float kStride = 0.55f;
constexpr float kQuickest = 0.14f;
constexpr float kSlowest = 0.3f;
// How far a foot is from its hip, out from the middle of the body, standing,
// which a turn sweeps it round by.
constexpr float kFootDistance = 1.3f;
// Slower than this, counting a turn's sweep of the feet, the spider stands,
// and a foot steps once it has strayed kSettle from where it rests. Walking,
// a half steps as soon as its feet are kTrigger off where they're aimed.
constexpr float kMoving = 0.2f;
constexpr float kTrigger = 0.06f;
constexpr float kSettle = 0.2f;
// A foot is aimed ahead along the body's way by at most this far, and round
// by at most this many radians.
constexpr float kMostLead = 0.8f;
constexpr float kMostLeadTurn = 0.6f;
// A swinging foot is aimed afresh each frame until this share of its swing.
constexpr float kAiming = 0.7f;
// How high a foot rises at the middle of its swing, and how far the body
// dips while a half is up.
constexpr float kSwingHeight = 0.22f;
constexpr float kBob = 0.04f;
// Over about this many seconds the figure's velocity and the body's turn are
// smoothed, as the server's updates come twenty times a second.
constexpr float kSmoothing = 0.15f;
// A figure that moves further in a frame has been moved there, and its
// spider stands up again where it is.
constexpr float kJump = 3.0f;
// The share of the gap to the height and the tilt the ground asks for that's
// left after a second is e to the minus these.
constexpr float kRising = 12.0f;
constexpr float kTilting = 8.0f;
constexpr float kMostTilt = 0.5f;
// A frame longer than this is taken as this long.
constexpr float kMostSeconds = 0.1f;

// A strike follows its kind's swing, or without one the Spider's, of 0.9 s
// with the blow landing at 0.6 s. It rears up, its front legs raised, for
// three quarters of the time to the blow, then stabs them down ahead as the
// blow lands, and settles again.
constexpr float kSwingSeconds = 0.9f;
constexpr float kHitSeconds = 0.6f;
constexpr float kRearing = 0.75f;
constexpr float kStriking = 30.0f;
// Reared up, the body is this much higher and tipped nose up by this many
// radians, and stabbing, it lunges this far ahead.
constexpr float kRearHeight = 0.2f;
constexpr float kRearPitch = 0.3f;
constexpr float kLunge = 0.15f;
// L1 and R1 strike.
constexpr int kStrikingLeft = 0;
constexpr int kStrikingRight = 4;

// A spider collapses over this many seconds when it dies, its legs folding
// up one after another, its thorax down to this far above the ground at the
// model's size, its abdomen sagging by this many radians.
constexpr float kDying = 0.8f;
constexpr float kLying = 0.05f;
constexpr float kDeadPitch = 0.12f;

// The ground the feet stand on, the terrain's, or flat at a figure's height.
struct Ground {
  const Terrain* terrain = nullptr;
  float flat = 0.0f;

  float At(float x, float z) const {
    return terrain != nullptr ? terrain->Height(x, z) : flat;
  }
};

// The spider's body in the world, the middle of its thorax and its own
// directions ahead, to the left and up, each a unit long, and how many times
// the model's size it's drawn.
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

// How many times the Spider's size a figure's spider is, from its height,
// which a figure without one has at 1.
float SizeOf(const Figure& figure) {
  return figure.height > 0.0f ? figure.height : 1.0f;
}

// How high the middle of a foot's ball is over the ground it stands on.
float FootAbove(float size) { return kTibiaRadius * kScale * size; }

// A point given in the body's own frame, at the model's size, in the world,
// from the body's middle or, for a direction, from nowhere.
Vector3 Turned(const Frame& f, Vector3 p) {
  return Vector3Scale(Vector3Add(Vector3Add(Vector3Scale(f.ahead, p.x),
                                            Vector3Scale(f.left, p.y)),
                                 Vector3Scale(f.up, p.z)),
                      f.scale);
}
Vector3 Into(const Frame& f, Vector3 p) {
  return Vector3Add(f.origin, Turned(f, p));
}

// A direction in the world, in the body's own frame at the model's size.
Vector3 Local(const Frame& f, Vector3 v) {
  return {Vector3DotProduct(v, f.ahead) / f.scale,
          Vector3DotProduct(v, f.left) / f.scale,
          Vector3DotProduct(v, f.up) / f.scale};
}

// Where a leg's foot rests, or is aimed when walking, `lead` seconds ahead
// along the body's way and its turn, on the ground.
Vector3 Aim(const WalkingSpider& s, int leg, float lead, const Ground& ground) {
  Vector3 ahead = Vector3Scale(s.velocity, lead);
  const float far = Vector3Length(ahead);
  const float most = kMostLead * s.size;
  if (far > most) ahead = Vector3Scale(ahead, most / far);
  const float yaw =
      s.yaw + std::clamp(s.turn * lead, -kMostLeadTurn, kMostLeadTurn);
  const Mount& m = kMounts[leg];
  const float x = (m.x + kReach * std::cos(m.angle)) * kScale * s.size;
  const float y = (m.y + kReach * std::sin(m.angle)) * kScale * s.size;
  Vector3 spot = Vector3Add(
      Vector3Add(s.last, ahead),
      Vector3Add(Vector3Scale(AheadOf(yaw), x), Vector3Scale(LeftOf(yaw), y)));
  spot.y = ground.At(spot.x, spot.z) + FootAbove(s.size);
  return spot;
}

// How far the half's furthest foot has strayed from where it's aimed, along
// the ground.
float Strayed(const WalkingSpider& s, int half, float lead,
              const Ground& ground) {
  float most = 0.0f;
  for (int leg = 0; leg < kLegs; ++leg) {
    if (kHalf[leg] != half) continue;
    const Vector3 aim = Aim(s, leg, lead, ground);
    most = std::max(most, std::hypot(s.legs[leg].foot.x - aim.x,
                                     s.legs[leg].foot.z - aim.z));
  }
  return most;
}

// A swinging foot of a spider `size` times the Spider's, `through` its swing
// from `from` to `to`, up and over the ground between them.
Vector3 Arc(Vector3 from, Vector3 to, float through, float size,
            const Ground& ground) {
  Vector3 at = Vector3Lerp(from, to, Ease(through));
  at.y = std::max(at.y, ground.At(at.x, at.z) + FootAbove(size)) +
         kSwingHeight * size * std::sin(kPi * through);
  return at;
}

// The halves take turns. With neither in the air, the one whose turn it is
// swings once its feet have strayed far enough, or the other if its have.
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
        for (int leg = 0; leg < kLegs; ++leg) {
          if (kHalf[leg] == half) s.legs[leg].from = s.legs[leg].foot;
        }
        break;
      }
    }
  }
  if (s.swinging < 0) return;
  // A spider speeding up hurries the swing it's in, which keeps the feet down
  // from falling behind their hips.
  s.swing_time = std::min(s.swing_time, swing);
  s.through = std::min(1.0f, s.through + seconds / s.swing_time);
  // The feet come down half a stance ahead of where they'd rest, which
  // centres the stance on the resting spot. Late in the swing, the spot they
  // come down on stays put, which keeps them from skating as they land.
  const float lead = (1.0f - s.through) * s.swing_time + 0.5f * swing;
  for (int leg = 0; leg < kLegs; ++leg) {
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

// The body's height over the feet and its tilt, from the plane through the
// ground under them, followed by `follow` of the way there.
void Settle(WalkingSpider& s, float follow, float tilt) {
  const Vector3 ahead = AheadOf(s.yaw);
  const Vector3 left = LeftOf(s.yaw);
  std::array<float, kLegs> x{};
  std::array<float, kLegs> y{};
  std::array<float, kLegs> z{};
  float mean_x = 0.0f;
  float mean_y = 0.0f;
  float mean_z = 0.0f;
  for (int leg = 0; leg < kLegs; ++leg) {
    const Vector3 off = Vector3Subtract(s.legs[leg].aim, s.last);
    x[leg] = Vector3DotProduct(off, ahead);
    y[leg] = Vector3DotProduct(off, left);
    z[leg] = s.legs[leg].aim.y;
    mean_x += x[leg] / kLegs;
    mean_y += y[leg] / kLegs;
    mean_z += z[leg] / kLegs;
  }
  // The plane z = a + bx + cy by least squares, with x and y taken apart, as
  // the feet stand about as far ahead as behind and to each side.
  float bx = 0.0f;
  float xx = 0.0f;
  float cy = 0.0f;
  float yy = 0.0f;
  for (int leg = 0; leg < kLegs; ++leg) {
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

// A spider standing at its figure, facing its way, its feet where they rest.
WalkingSpider Placed(const Figure& figure, const Ground& ground) {
  WalkingSpider s;
  s.size = SizeOf(figure);
  s.last = figure.position;
  s.yaw = figure.yaw;
  s.dead = figure.to == protocol::MOTION_DEAD;
  s.dying = s.dead ? 1.0f : 0.0f;
  for (int leg = 0; leg < kLegs; ++leg) {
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

// How far a strike has reared the body and stabbed with the front legs,
// its figure's time into an attack, which strikes once a swing of the
// figure's kind, or of the Spider's for a figure without one.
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
  // The body turns after its figure at a spider's pace, and its feet step
  // round after it.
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
  // A dying spider finishes the step it's in and takes no more.
  Stride(s, seconds, !dead, ground);
  Settle(s, 1.0f - std::exp(-kRising * seconds),
         1.0f - std::exp(-kTilting * seconds));
}

// The body's frame, tipped by the ground, a strike, death and a blow.
Frame FrameOf(const WalkingSpider& s, const Figure& figure) {
  const Vector3 flat_ahead = AheadOf(s.yaw);
  const Vector3 flat_left = LeftOf(s.yaw);
  const Vector3 vertical = {0.0f, 1.0f, 0.0f};
  const float pitch =
      s.pitch + kRearPitch * s.rear + kDeadPitch * Ease(s.dying);
  const float roll = s.roll;
  // Nose up by the pitch, about the body's left, then its left side up by
  // the roll, about its new ahead.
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
  // A blow rocks the body back, as it does a figure.
  if (figure.lean != 0.0f) {
    const Vector3 across = {std::cos(figure.lean_yaw), 0.0f,
                            -std::sin(figure.lean_yaw)};
    for (Vector3* v : {&f.ahead, &f.left, &f.up}) {
      *v = Vector3RotateByAxisAngle(*v, across, figure.lean);
    }
  }
  return f;
}

// Where a leg reaches for in a strike, from its hip in the body's frame,
// raised high ahead and then stabbed down further ahead.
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

// Where a dead spider's leg folds to, close in under its hip, and how far it
// has folded, the legs one after another, front to back, left then right.
Vector3 Curled(int leg) {
  const float angle = kMounts[leg].angle;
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

// A leg reaching from its hip towards `to`, by inverse kinematics in the
// upright plane through both, with its knee up, as a spider's is. The knee
// and the foot it reaches are from the hip, in the body's frame. A foot out
// of reach is drawn as near as the leg gets.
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

// The transform whose columns are a, b and c, moved to t.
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

// A limb from one end to the other, then a ball at each end. The cylinder's
// y runs along the limb, and its other two axes are set square to it, with
// the transform's determinant positive, which keeps its faces outward.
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
  parts.push_back(
      {.transform = Columns(a, span, c, from), .ball = false, .color = color});
  for (const Vector3 end : {from, to}) {
    AddBall(parts, end, a, Vector3Scale(axis, radius), c, color);
  }
}

}  // namespace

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
  const WalkingSpider s =
      found != spiders_.end()
          ? found->second
          : Placed(figure, Ground{.flat = figure.position.y});
  const Frame f = FrameOf(s, figure);
  const Color tint = figure.color;
  std::vector<SpiderPart> parts;
  parts.reserve(4 + 7 * kLegs);
  // The thorax, the abdomen behind it, and the two eyes.
  const auto ellipsoid = [&](Vector3 at, Vector3 size,
                             const std::array<float, 3>& rgb) {
    AddBall(parts, Into(f, at), Vector3Scale(f.ahead, size.x * f.scale),
            Vector3Scale(f.left, size.y * f.scale),
            Vector3Scale(f.up, size.z * f.scale), Shade(rgb, tint));
  };
  ellipsoid({}, kThorax, kThoraxColor);
  ellipsoid(kAbdomenAt, kAbdomen, kAbdomenColor);
  for (const float side : {1.0f, -1.0f}) {
    ellipsoid({kEyeAt.x, side * kEyeAt.y, kEyeAt.z}, {kEye, kEye, kEye},
              kEyeColor);
  }
  for (int leg = 0; leg < kLegs; ++leg) {
    const Mount& m = kMounts[leg];
    const Vector3 hip = Into(f, {m.x, m.y, 0.0f});
    Vector3 to = Local(f, Vector3Subtract(s.legs[leg].foot, hip));
    if (leg == kStrikingLeft || leg == kStrikingRight) {
      to = Vector3Lerp(to, Raised(leg), s.rear);
      to = Vector3Lerp(to, Stabbed(leg), s.stab);
    }
    if (s.dying > 0.0f) to = Vector3Lerp(to, Curled(leg), Folded(s.dying, leg));
    const Bent bent = Reach(to, m.angle);
    const Vector3 knee = Vector3Add(hip, Turned(f, bent.knee));
    const Vector3 foot = Vector3Add(hip, Turned(f, bent.foot));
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
