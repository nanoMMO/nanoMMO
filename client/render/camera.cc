#include "client/render/camera.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include <raymath.h>

namespace nanommo {

namespace {

// Meters above the feet.
constexpr float kChest = 1.2f;

constexpr float kAboveGround = 1.0f;

// Pitch limits, which avoid a flip at the pole and views from below the ground.
constexpr float kLowest = 5.0f * DEG2RAD;
constexpr float kHighest = 80.0f * DEG2RAD;
// Limit of the pitch raised behind houses.
constexpr float kSteepest = 58.0f * DEG2RAD;

// Exponential rates per second.
constexpr float kGlide = 15.0f;

// Seconds, for Damped().
constexpr float kRise = 0.3f;
constexpr float kDuck = 0.14f;
constexpr float kRecover = 0.9f;
constexpr float kStep = 0.12f;
constexpr float kTurns = 0.24f;
// Seconds that it looks ahead for a wall, and over which it takes the speed.
constexpr float kForesees = 0.35f;
constexpr float kNotices = 0.08f;
// Radians that it looks ahead for a turn of the view, at most.
constexpr float kMostSwing = 60.0f * DEG2RAD;
// Meters from the player that it comes in to for a wall it has foreseen. The
// rest waits until the wall is there.
constexpr float kForeseenRoom = 2.5f;

// Meters. A larger change of height is a jump to another place.
constexpr float kLeap = 2.5f;

// Radians to either side, to come in before a corner gets in the way.
constexpr float kWhisker = 8.0f * DEG2RAD;

// Meters to a wall beside the line of sight, per meter from the player. The
// beams and eaves of a house stick out of its boxes, and hide more of the
// player the nearer they are to the lens.
constexpr float kSpread = 0.02f;

// Meters. Distance kept from a wall along the way to it.
constexpr float kShortOf = 0.45f;
// Meters. Minimum distance to the chest under a roof with a wall right behind
// the player, and the same where the wall is nearer.
constexpr float kPressed = 1.0f;
constexpr float kSqueezed = 0.05f;
// Without a roof the camera climbs the wall. Its pitch, its distance from the
// place it looks at in meters, and what stays between it and the wall.
constexpr float kClimbs = 68.0f * DEG2RAD;
constexpr float kClimbed = 2.8f;
constexpr float kOffTheWall = 0.25f;
// Radians. The chest stays this close to the middle of the picture there, or
// the player would slide out of its lower edge.
constexpr float kUnderTheMiddle = 14.0f * DEG2RAD;
// Per second, to move back out of a castle's walls.
constexpr float kLetOut = 4.0f;

// Meters. Clearance to a castle's walls, and minimum distance to the chest.
constexpr float kRoom = 0.2f;
constexpr float kClosest = 0.35f;
// Meters. Inside a castle the pitch rises until the camera is this far away.
constexpr float kIndoors = 4.0f;

// Meters of a dive at which the camera goes under and comes up again.
constexpr float kGoesUnder = 0.9f;
constexpr float kComesUp = 0.45f;
// Meters, more than the waves are high.
constexpr float kClearOfWater = 0.55f;
constexpr float kOffTheBed = 0.35f;
// Meters. Range of distances under water, where the sight is short.
constexpr float kUnderNear = 1.5f;
constexpr float kUnderFar = 6.5f;
// Seconds, for Damped().
constexpr float kSinks = 0.35f;

// Of the ground under the camera, or of the floor of the canyons under a camera
// in the rock.
float Below(Vector3 at, const Terrain& terrain) {
  const Canyons& canyons = terrain.shape().canyons;
  return at.y < canyons.top && terrain.FromCanyons(at.x, at.z) > 0.0f
             ? canyons.floor
             : terrain.HeightUnder(at.x, at.y, at.z);
}

// Part of the way from a value to the one that it follows.
float Towards(float value, float to, float seconds) {
  return value + (to - value) * (1.0f - std::exp(-seconds / kNotices));
}

}  // namespace

Camera3D GameCamera() {
  return {.position = {0.0f, 11.0f, 10.0f},
          .target = {0.0f, 0.0f, 0.0f},
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 50.0f,
          .projection = CAMERA_PERSPECTIVE};
}

float ClearFor(Vector3 from, Vector3 way, float far,
               std::span<const Bulk> bulks, int inside, float spread) {
  for (const Bulk& bulk : bulks) {
    if (inside >= 0 && bulk.room == inside) {
      continue;
    }
    const Vector3 to = Vector3Subtract(from, bulk.at);
    const Vector3& right = bulk.right;
    // Position in the box's frame, x along `right`, y above its base, z across.
    const Vector3 start = {to.x * right.x + to.z * right.z, from.y - bulk.low,
                           to.x * -right.z + to.z * right.x};
    const Vector3 step = {way.x * right.x + way.z * right.z, way.y,
                          way.x * -right.z + way.z * right.x};
    const float tall = bulk.high - bulk.low;
    float enters = 0.0f;
    float leaves = far;
    const auto within = [&](Vector3 out, float reach) {
      const float room = reach - Vector3DotProduct(out, start);
      const float closing = Vector3DotProduct(out, step) - spread;
      if (std::abs(closing) < 1e-6f) {
        leaves = room < 0.0f ? -1.0f : leaves;
      } else if (closing > 0.0f) {
        leaves = std::min(leaves, room / closing);
      } else {
        enters = std::max(enters, room / closing);
      }
    };
    within({0.0f, 1.0f, 0.0f}, tall);
    within({0.0f, -1.0f, 0.0f}, 0.0f);
    for (const float side : {-1.0f, 1.0f}) {
      within({side, bulk.lean_x / tall, 0.0f}, bulk.half_x);
      within({0.0f, bulk.lean_z / tall, side}, bulk.half_z);
    }
    if (enters < leaves) {
      far = std::min(far, enters);
    }
  }
  return far;
}

float ClearFor(Vector3 from, Vector3 way, float far, const Terrain& terrain) {
  constexpr float kStep = 0.5f;
  // Over the rubble on the floor, and under the tallest columns.
  constexpr float kRubble = 1.2f;
  constexpr float kColumns = 3.5f;
  const Canyons& canyons = terrain.shape().canyons;
  if (canyons.empty()) {
    return far;
  }
  // Meters to the rock.
  std::optional<float> clear;
  const int steps = static_cast<int>(std::ceil(far / kStep));
  for (int step = 1; step < steps; ++step) {
    const float along = static_cast<float>(step) * kStep;
    const Vector3 at = Vector3Add(from, Vector3Scale(way, along));
    if (at.y > canyons.top + kColumns) {
      break;
    }
    const bool rock = terrain.Height(at.x, at.z) > canyons.floor + kRubble;
    if (clear && !rock) {
      return std::max(*clear, along - 2.0f * kStep);
    }
    if (rock && !clear) {
      clear = along - kStep;
    }
    if (clear && along >= kThroughRock) {
      return std::max(*clear, kThroughRock);
    }
  }
  return clear ? std::max(*clear, std::min(far, kThroughRock)) : far;
}

bool Hides(const BoundingBox& box, Vector3 eye, Vector3 target) {
  constexpr float kRoom = 0.35f;
  const Vector3 middle = Vector3Lerp(box.min, box.max, 0.5f);
  const Bulk bulk = {.at = middle,
                     .half_x = 0.5f * (box.max.x - box.min.x) + kRoom,
                     .half_z = 0.5f * (box.max.z - box.min.z) + kRoom,
                     .low = box.min.y - kRoom,
                     .high = box.max.y + kRoom};
  const float far = Vector3Distance(eye, target);
  const Vector3 way = Vector3Normalize(Vector3Subtract(target, eye));
  return ClearFor(eye, way, far, {&bulk, 1}) < far;
}

float Damped(float value, float goal, float& speed, float time, float seconds) {
  const float rate = 2.0f / time;
  const float decay = std::exp(-rate * seconds);
  const float off = value - goal;
  const float pull = (speed + rate * off) * seconds;
  speed = (speed - rate * pull) * decay;
  return goal + (off + pull) * decay;
}

void FollowCamera::Yielding::Update(float wanted, bool urgent, const Pace& pace,
                                    float seconds) {
  wait = urgent ? pace.holds : std::min(wait, pace.holds) - seconds;
  if (urgent || wait <= 0.0f) {
    goal = wanted;
  }
  // A new goal on the way back can still be behind `at`.
  at = Damped(at, goal, speed, at < goal ? pace.gives_way : pace.goes_back,
              seconds);
}

void FollowCamera::Update(Vector3 player, float turn, float tilt, float zoom,
                          const WorldGround& ground,
                          std::span<const Bulk> bulks, float seconds,
                          int inside) {
  const Terrain& terrain = ground.At(player.x, player.z);
  if (turn != 0.0f) {
    TurnBy(0.0f);
  } else if (left_ != 0.0f) {
    const float left = Damped(left_, 0.0f, leaving_, kTurns, seconds);
    turn = left_ - left;
    left_ = std::abs(left) < 0.1f * DEG2RAD ? 0.0f : left;
  }
  yaw_ += turn;
  pitch_ = std::clamp(pitch_ + tilt, kLowest, kHighest);
  wanted_ = std::clamp(wanted_ * (1.0f - zoom), kNearest, kFarthest);
  distance_ += (wanted_ - distance_) * (1.0f - std::exp(-kGlide * seconds));

  foothold_ =
      aloft_ ? std::clamp(foothold_, player.y - *aloft_, player.y) : player.y;
  player.y = foothold_;
  if (!(std::abs(player.y - height_) < kLeap)) {
    height_ = player.y;
    climb_ = 0.0f;
  }
  height_ = Damped(height_, player.y, climb_, kStep, seconds);
  const Vector3 target{player.x, height_ + kChest, player.z};
  const auto back = [this](float pitch, float aside = 0.0f) {
    const float yaw = yaw_ + aside;
    return Vector3{std::cos(pitch) * std::sin(yaw), std::sin(pitch),
                   std::cos(pitch) * std::cos(yaw)};
  };
  const auto free = [&](Vector3 from, Vector3 way, float far) {
    return ClearFor(from, way, ClearFor(from, way, far, terrain), bulks,
                    inside);
  };
  const auto clear = [&](float pitch, float aside = 0.0f) {
    const Vector3 way = back(pitch, aside);
    const float far = ClearFor(target, way, kFarthest + kShortOf, terrain);
    return ClearFor(target, way, far, bulks, inside, kSpread) - kShortOf;
  };
  const Vector3 next = Foresee(target, ground, seconds);
  spin_ = Towards(spin_, seconds > 0.0f ? turn / seconds : 0.0f, seconds);
  const float swing = std::clamp(spin_ * kForesees, -kMostSwing, kMostSwing);
  // Meters clear in the next moments of the run and the turn.
  const auto soon = [&](float pitch) {
    float ahead = kFarthest;
    for (const float share : {0.5f, 1.0f}) {
      const float free =
          ClearFor(Vector3Lerp(target, next, share), back(pitch, share * swing),
                   kFarthest + kShortOf, bulks, inside, kSpread);
      ahead = std::min(ahead, free - kShortOf);
    }
    return ahead;
  };
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  const float steepest = std::max(pitch_, kClimbs);
  float pitch = pitch_;
  while (pitch < steepest && std::min(clear(pitch), soon(pitch)) < kCornered) {
    pitch = std::min(pitch + 4.0f * DEG2RAD, steepest);
  }
  bool against = clear(pitch) < kCornered;
  // Under a roof, as in an archway. Keep the pitch and come in close.
  if (against && free(target, up, kClimbed + kShortOf) < kClimbed) {
    pitch = pitch_;
    against = false;
  }
  constexpr Pace kTilts = {.gives_way = kRise, .goes_back = kRecover};
  climbs_.Update(against ? 1.0f : 0.0f, against, kTilts, seconds);
  if (terrain.storeys() != nullptr) {
    pitch = std::max(pitch, Indoors(target, *terrain.storeys()));
  }
  const Perch hills = OverHills(target, ground);
  pitch = std::max(pitch, hills.pitch);
  raised_.Update(pitch - pitch_, pitch - pitch_ > raised_.goal, kTilts,
                 seconds);
  pitch = std::min(pitch_ + raised_.at, kHighest);
  const Vector3 way = back(pitch);
  const float ahead = std::min(clear(pitch), hills.distance);
  const float beside =
      std::min(clear(pitch, -kWhisker), clear(pitch, kWhisker));
  const float open = std::min(
      {ahead, 0.5f * (ahead + beside), std::max(soon(pitch), kForeseenRoom)});
  const float shut =
      1.0f -
      std::clamp(open / distance_, std::min(kPressed / distance_, 1.0f), 1.0f);
  const float away = distance_ * (1.0f - shut_.at);
  shut_.Update(shut, shut > shut_.goal,
               {.gives_way = kDuck,
                .goes_back = kRecover,
                .holds = kHolds * std::min(away / kHoldsFrom, 1.0f)},
               seconds);
  // Apart from `shut_`, which holds on after the wall is gone.
  tight_ = Damped(tight_,
                  std::clamp(kPressed - (ahead + kShortOf - kOffTheWall), 0.0f,
                             kPressed - kSqueezed),
                  tightens_, kDuck, seconds);
  const auto behind = [&](float distance) {
    return Vector3Add(target, Vector3Scale(way, distance));
  };
  if (terrain.storeys() == nullptr && terrain.shape().canyons.empty()) {
    room_ = std::numeric_limits<float>::max();
  } else {
    // In immediately, which avoids clipping through the wall, and out smoothly.
    const Vector3 far = behind(kFarthest);
    float roofed = ClearFor(target, way, kFarthest, terrain);
    if (terrain.storeys() != nullptr) {
      roofed =
          std::min(roofed, kFarthest * terrain.storeys()->Clear(
                                           {target.x, target.y, target.z},
                                           {far.x, far.y, far.z}, kRoom, true));
    }
    room_ = std::max(
        std::min(roofed, room_ + (roofed - room_) *
                                     (1.0f - std::exp(-kLetOut * seconds))),
        kClosest);
    room_ = std::min(room_, kFarthest);
  }
  Vector3 position = behind(distance());
  Vector3 looks_at = target;
  if (const float reach = kClimbed * climbs_.at; reach > distance()) {
    // Up first and then back to the wall, which moves what it looks at ahead of
    // the player by as much as the wall takes away.
    const Vector3 over = Vector3Add(target, Vector3Scale(up, reach * way.y));
    const float across = reach * std::cos(pitch);
    const float room = free(over, back(0.0f), across + kOffTheWall);
    position = Vector3Add(
        over, Vector3Scale(back(0.0f), std::max(room - kOffTheWall, 0.0f)));
    const Vector3 level = back(0.0f);
    const Vector3 off = Vector3Subtract(position, target);
    const float down = std::atan2(off.y, Vector3DotProduct(off, level));
    looks_at = Vector3Subtract(
        position,
        Vector3Scale(back(std::max(pitch, down - kUnderTheMiddle)), reach));
  }
  // Keep the camera above the terrain behind the player.
  position.y =
      std::max(position.y, Below(position, ground.At(position.x, position.z)) +
                               std::min(kAboveGround, 0.3f * distance()));
  if (terrain.storeys() != nullptr) {
    // The raised position can be inside a ceiling.
    position =
        Vector3Lerp(target, position,
                    terrain.storeys()->Clear(
                        {target.x, target.y, target.z},
                        {position.x, position.y, position.z}, 0.0f, true));
  }
  camera_.position = Submerge(position, target, ground, seconds);
  camera_.target = looks_at;
}

Vector3 FollowCamera::Foresee(Vector3 target, const WorldGround& ground,
                              float seconds) {
  constexpr int kStrides = 4;
  // Meters from a wall on the way, which stops the player.
  constexpr float kOffAWall = 0.4f;
  const Vector3 step =
      Vector3Subtract(target, std::exchange(last_, target).value_or(target));
  const Vector3 level{step.x, 0.0f, step.z};
  if (seconds <= 0.0f || Vector3Length(level) > kLeap) {
    speed_ = {};
    return target;
  }
  speed_ = {Towards(speed_.x, level.x / seconds, seconds), 0.0f,
            Towards(speed_.z, level.z / seconds, seconds)};
  const Vector3 way = Vector3Normalize(speed_);
  const float reach = Vector3Length(speed_) * kForesees;
  Vector3 next = target;
  for (int part = 1; part <= kStrides; ++part) {
    const float along = reach * static_cast<float>(part) / kStrides;
    const Vector3 at = Vector3Add(target, Vector3Scale(way, along + kOffAWall));
    const Terrain& land = ground.At(at.x, at.z);
    if (!land.Walkable(land.Under(at.x, at.y - kChest, at.z))) {
      break;
    }
    next = Vector3Add(target, Vector3Scale(way, along));
  }
  return next;
}

FollowCamera::Perch FollowCamera::OverHills(Vector3 target,
                                            const WorldGround& ground) const {
  constexpr float kStride = 0.6f;
  Perch perch = {.pitch = pitch_, .distance = kFarthest};
  const Terrain& terrain = ground.At(target.x, target.z);
  // The camera goes through the rock round the canyons, and the cellars of a
  // castle have all of its crag over them.
  if (!terrain.shape().canyons.empty() ||
      terrain.Height(target.x, target.z) > target.y) {
    return perch;
  }
  const Vector3 back{std::sin(yaw_), 0.0f, std::cos(yaw_)};
  const float steepest = std::tan(std::max(pitch_, kClimbs));
  // Meters up per meter back.
  float slope = std::tan(pitch_);
  // Of the line of sight, per meter back.
  const auto length = [](float up) { return std::sqrt(1.0f + up * up); };
  for (int k = 1; static_cast<float>(k) * kStride * length(slope) < distance_;
       ++k) {
    const float away = static_cast<float>(k) * kStride;
    const Vector3 at = Vector3Add(target, Vector3Scale(back, away));
    const float over = ground.At(at.x, at.z).Height(at.x, at.z) +
                       std::min(kAboveGround, 0.3f * away) - target.y;
    slope = std::max(slope, over / away);
    if (slope > steepest) {
      slope = steepest;
      perch.distance = std::max(away * length(steepest), kNearest);
      break;
    }
  }
  perch.pitch = std::atan(slope);
  return perch;
}

float FollowCamera::Indoors(Vector3 target, const Storeys& storeys) const {
  const float enough = std::min(kIndoors, distance_);
  float best = pitch_;
  float roomiest = 0.0f;
  constexpr float kStep = 4.0f * DEG2RAD;
  const int steps =
      static_cast<int>(std::max(kSteepest - pitch_, 0.0f) / kStep);
  for (int step = 0; step <= steps; ++step) {
    const float at = pitch_ + kStep * static_cast<float>(step);
    const float across = enough * std::cos(at);
    const float clear =
        enough * storeys.Clear({target.x, target.y, target.z},
                               {target.x + across * std::sin(yaw_),
                                target.y + enough * std::sin(at),
                                target.z + across * std::cos(yaw_)},
                               kRoom, true);
    if (clear > roomiest + 0.05f) {
      roomiest = clear;
      best = at;
    }
    if (clear >= enough) {
      break;
    }
  }
  return best;
}

Vector3 FollowCamera::Submerge(Vector3 position, Vector3 target,
                               const WorldGround& ground, float seconds) {
  dives_ = dive_ > (dives_ ? kComesUp : kGoesUnder);
  sunken_ = Damped(sunken_, dives_ ? 1.0f : 0.0f, sinking_, kSinks, seconds);
  const auto bed = [&ground](Vector3 at) {
    return ground.At(at.x, at.z).Height(at.x, at.z);
  };
  if (sunken_ > 0.001f) {
    constexpr float kStride = 0.5f;
    const Vector3 way = Vector3Normalize(Vector3Subtract(position, target));
    const auto deep = [&](float meters) {
      return bed(Vector3Add(target, Vector3Scale(way, meters))) <
             Terrain::kSeaLevel - kClearOfWater - kOffTheBed;
    };
    float room = kUnderNear;
    while (room < kUnderFar && deep(room + kStride)) {
      room += kStride;
    }
    berth_ =
        Damped(berth_ > 0.0f ? berth_ : room, room, berthing_, kSinks, seconds);
    const float far = Vector3Distance(position, target);
    position = Vector3Add(
        target,
        Vector3Scale(way, std::lerp(far, std::min(far, berth_), sunken_)));
  } else {
    berth_ = berthing_ = 0.0f;
  }
  const float bottom = bed(position);
  if (bottom >= Terrain::kSeaLevel) {
    return position;
  }
  const float over = std::max(position.y, Terrain::kSeaLevel + kClearOfWater);
  const float under =
      std::max(std::min(position.y, Terrain::kSeaLevel - kClearOfWater),
               bottom + kOffTheBed);
  position.y = std::lerp(over, under, sunken_);
  return position;
}

Vector3 FollowCamera::Relative(Vector3 direction) const {
  const float cos = std::cos(yaw_);
  const float sin = std::sin(yaw_);
  return {direction.x * cos + direction.z * sin, 0.0f,
          direction.z * cos - direction.x * sin};
}

}  // namespace nanommo
