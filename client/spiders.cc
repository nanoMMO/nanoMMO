#include "client/spiders.h"

#include <mujoco/mujoco.h>
#include <raymath.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace nanommo {

namespace {

// Where a spider's body goes in the world. MuJoCo's z is up and the spider
// looks along its own x, while the game's y is up and a figure's yaw turns
// it from z, so the spider's ahead, left and up become the figure's.
struct Frame {
  Vector3 origin;
  Vector3 ahead;
  Vector3 left;
  Vector3 up;
  // The spider's own place and heading on its ground, which it's drawn from.
  double x = 0;
  double y = 0;
  double heading = 0;
};

// The largest speeds and turn the spider trained on, in metres and radians
// a second, which a command keeps inside.
constexpr double kMostAhead = 0.6;
constexpr double kMostBack = 0.2;
constexpr double kMostSide = 0.3;
constexpr double kMostTurn = 1.0;
// How hard a spider turns towards its figure's way, in radians a second for
// each radian it's off.
constexpr double kTurning = 2.0;
// Over about this many seconds, a figure's velocity is smoothed, as the
// server's updates come twenty times a second.
constexpr float kSmoothing = 0.2f;
// A figure that moves further in a frame has been moved there.
constexpr float kJump = 3.0f;
// A spider this far from the middle of its ground, of 8 m each way, goes
// back to the middle.
constexpr double kRecentre = 4.0;
// The control steps a frame takes at most, so a slow frame doesn't leave
// the next with more steps than it can take.
constexpr int kMostSteps = 5;

// The body's heading about MuJoCo's z, from its quaternion.
double HeadingOf(const SpiderBody& body) {
  const double* q = body.data().qpos + 3;
  return std::atan2(2 * (q[0] * q[3] + q[1] * q[2]),
                    1 - 2 * (q[2] * q[2] + q[3] * q[3]));
}

Frame FrameOf(const Figure& figure, const SpiderBody& body, float yaw) {
  const mjData& d = body.data();
  const double heading = HeadingOf(body);
  return {
      .origin = {figure.position.x, figure.position.y + figure.lift,
                 figure.position.z},
      .ahead = Vector3Scale({std::sin(yaw), 0, std::cos(yaw)}, Spiders::kScale),
      .left = Vector3Scale({std::cos(yaw), 0, -std::sin(yaw)}, Spiders::kScale),
      .up = {0, Spiders::kScale, 0},
      .x = d.qpos[0],
      .y = d.qpos[1],
      .heading = heading};
}

// A direction in MuJoCo's world, turned into the spider's own frame, then
// into the game's.
Vector3 Turn(const Frame& f, double vx, double vy, double vz) {
  const double c = std::cos(f.heading);
  const double s = std::sin(f.heading);
  const auto ahead = static_cast<float>(c * vx + s * vy);
  const auto left = static_cast<float>(-s * vx + c * vy);
  return Vector3Add(
      Vector3Add(Vector3Scale(f.ahead, ahead), Vector3Scale(f.left, left)),
      Vector3Scale(f.up, static_cast<float>(vz)));
}

// A point in MuJoCo's world, in the game's.
Vector3 Into(const Frame& f, const double* p) {
  return Vector3Add(f.origin, Turn(f, p[0] - f.x, p[1] - f.y, p[2]));
}

// The transform whose columns are a, b and c, moved to t.
Matrix Columns(Vector3 a, Vector3 b, Vector3 c, Vector3 t) {
  return {a.x, b.x, c.x, t.x, a.y, b.y, c.y, t.y,
          a.z, b.z, c.z, t.z, 0,   0,   0,   1};
}

Matrix Ball(Vector3 at, Vector3 a, Vector3 b, Vector3 c) {
  return Columns(a, b, c, at);
}

Color ColorOf(const float* rgba, Color tint) {
  return ColorTint({static_cast<unsigned char>(rgba[0] * 255),
                    static_cast<unsigned char>(rgba[1] * 255),
                    static_cast<unsigned char>(rgba[2] * 255), 255},
                   tint);
}

}  // namespace

SpiderCommand Follow(Vector3 velocity, float facing, float wanted) {
  const Vector3 ahead = {std::sin(facing), 0.0f, std::cos(facing)};
  const Vector3 left = {std::cos(facing), 0.0f, -std::sin(facing)};
  const double off = std::remainder(wanted - facing, 2 * std::numbers::pi);
  return {.forward = std::clamp(
              double{Vector3DotProduct(velocity, ahead) / Spiders::kScale},
              -kMostBack, kMostAhead),
          .left = std::clamp(
              double{Vector3DotProduct(velocity, left) / Spiders::kScale},
              -kMostSide, kMostSide),
          .turn = std::clamp(kTurning * off, -kMostTurn, kMostTurn)};
}

Spiders::Spiders(const std::string& policy_json) {
  // Its joints relax into their middles, and it settles onto its feet.
  standing_.Reset(0, 0, 0, 0);
  const std::array<float, kSpiderJoints> still{};
  for (int i = 0; i < 50; i++) standing_.Step(still);
  if (!policy_json.empty()) {
    policy_ = hne::PolicyNet::from_json(nlohmann::json::parse(policy_json));
  }
}

void Spiders::Update(const std::vector<Figure>& figures, float seconds,
                     Vector3 near) {
  if (!policy_) return;
  // The spiders nearest the camera walk, and the rest stand.
  std::vector<const Figure*> nearest;
  for (const Figure& figure : figures) {
    if (figure.spider) nearest.push_back(&figure);
  }
  const auto distance = [near](const Figure* figure) {
    return Vector3DistanceSqr(figure->position, near);
  };
  const std::size_t walking = std::min(nearest.size(), kMostWalking);
  std::ranges::partial_sort(nearest, nearest.begin() + walking, {}, distance);
  nearest.resize(walking);
  for (auto& [id, w] : walking_) w.seen = false;
  for (const Figure* spider : nearest) {
    const Figure& figure = *spider;
    auto [it, fresh] = walking_.try_emplace(figure.id);
    Walking& w = it->second;
    if (fresh) {
      w.walker = std::make_unique<SpiderWalker>(*policy_);
      w.walker->Reset(0, 0, 0);
      w.offset = figure.yaw;
      w.last = figure.position;
    }
    w.seen = true;
    Vector3 moved = Vector3Subtract(figure.position, w.last);
    moved.y = 0.0f;
    if (seconds > 0.0f && Vector3Length(moved) < kJump) {
      w.velocity = Vector3Lerp(w.velocity, Vector3Scale(moved, 1.0f / seconds),
                               std::min(1.0f, seconds / kSmoothing));
    }
    w.last = figure.position;
    w.wanted = figure.yaw;
    w.dead = figure.to == protocol::MOTION_DEAD;
  }
  // A spider out of sight, or further than the others, is forgotten, and
  // starts again when it's back.
  std::erase_if(walking_, [](const auto& entry) { return !entry.second.seen; });
  ahead_ = std::min(ahead_ + seconds,
                    static_cast<float>(kMostSteps * SpiderBody::kControlStep));
  const auto start = std::chrono::steady_clock::now();
  while (ahead_ >= SpiderBody::kControlStep) {
    for (auto& [id, w] : walking_) {
      SpiderWalker& walker = *w.walker;
      const double heading = HeadingOf(walker.body());
      const auto facing = static_cast<float>(w.offset + heading);
      walker.Step(w.dead ? SpiderCommand{}
                         : Follow(w.velocity, facing, w.wanted));
      // The torso is the model's first body, and its z axis is its up. One
      // on its back stands up again, facing as it did.
      const mjData& d = walker.body().data();
      if (d.xmat[9 + 8] < 0.3) {
        walker.Reset(0, 0, heading);
      } else if (std::abs(d.qpos[0]) > kRecentre ||
                 std::abs(d.qpos[1]) > kRecentre) {
        walker.Recentre();
      }
    }
    ahead_ -= static_cast<float>(SpiderBody::kControlStep);
  }
  milliseconds_ = std::chrono::duration<float, std::milli>(
                      std::chrono::steady_clock::now() - start)
                      .count();
}

std::vector<SpiderPart> Spiders::Parts(const Figure& figure) const {
  // A walking spider turns as it was simulated to, and one standing faces
  // its figure's way.
  const auto walking = walking_.find(figure.id);
  const bool walks = figure.spider && walking != walking_.end();
  const SpiderBody& body = walks ? walking->second.walker->body() : standing_;
  const float yaw =
      walks ? walking->second.offset + static_cast<float>(HeadingOf(body))
            : figure.yaw;
  const mjModel& m = body.model();
  const mjData& d = body.data();
  const Frame f = FrameOf(figure, body, yaw);
  std::vector<SpiderPart> parts;
  for (int g = 0; g < m.ngeom; g++) {
    const double* p = d.geom_xpos + 3 * g;
    const double* r = d.geom_xmat + 9 * g;
    const double* size = m.geom_size + 3 * g;
    const Color color = ColorOf(m.geom_rgba + 4 * g, figure.color);
    // The geom's own axes, as the columns of its rotation.
    const Vector3 x = Turn(f, r[0], r[3], r[6]);
    const Vector3 y = Turn(f, r[1], r[4], r[7]);
    const Vector3 z = Turn(f, r[2], r[5], r[8]);
    switch (m.geom_type[g]) {
      case mjGEOM_SPHERE:
      case mjGEOM_ELLIPSOID: {
        const bool round = m.geom_type[g] == mjGEOM_SPHERE;
        const auto a = static_cast<float>(size[0]);
        const auto b = static_cast<float>(round ? size[0] : size[1]);
        const auto c = static_cast<float>(round ? size[0] : size[2]);
        parts.push_back(
            {.transform = Ball(Into(f, p), Vector3Scale(x, a),
                               Vector3Scale(y, b), Vector3Scale(z, c)),
             .color = color});
        break;
      }
      case mjGEOM_CAPSULE: {
        // A capsule lies along its own z, half its length each way, which
        // the cylinder's y becomes, with a ball at each end.
        const auto radius = static_cast<float>(size[0]);
        const double half = size[1];
        const std::array<double, 3> from = {
            p[0] - r[2] * half, p[1] - r[5] * half, p[2] - r[8] * half};
        const std::array<double, 3> to = {
            p[0] + r[2] * half, p[1] + r[5] * half, p[2] + r[8] * half};
        const Vector3 start = Into(f, from.data());
        parts.push_back(
            {.transform = Columns(Vector3Scale(x, radius),
                                  Vector3Scale(z, static_cast<float>(2 * half)),
                                  Vector3Scale(y, -radius), start),
             .ball = false,
             .color = color});
        for (const Vector3 end : {start, Into(f, to.data())}) {
          parts.push_back({.transform = Ball(end, Vector3Scale(x, radius),
                                             Vector3Scale(y, radius),
                                             Vector3Scale(z, radius)),
                           .color = color});
        }
        break;
      }
      default:  // the ground, which the game's terrain stands in for
        break;
    }
  }
  return parts;
}

}  // namespace nanommo
