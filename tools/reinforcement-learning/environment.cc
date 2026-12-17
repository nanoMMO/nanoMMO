#include "tools/reinforcement-learning/environment.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

#include "common/reinforcement-learning/gait.h"

namespace nanommo {
namespace {

constexpr double kPi = std::numbers::pi;
/// 20 seconds of control steps.
constexpr int kEpisodeSteps = 1000;
constexpr int kCommandSteps = 200;

/// All the spiders' steps so far. The gait is worth what it was for 8
/// million, while the spider learns to walk, then grows fivefold by 24
/// million, when a raised leg costs more than walking gains from it.
std::atomic<int64_t> trained{0};

double GaitWeight() {
  const double t = std::clamp(
      (trained.load(std::memory_order_relaxed) - 8e6) / 16e6, 0.0, 1.0);
  return 0.5 + 2.0 * t;
}

}  // namespace

SpiderEnvironment::SpiderEnvironment(uint32_t seed, double rough, double bumps)
    : random_(seed),
      rough_(rough),
      bumps_(bumps),
      ground_(kSpiderGroundSamples * kSpiderGroundSamples, 0.0) {}

hne::SpaceSpec SpiderEnvironment::observation_space() const {
  return hne::BoxSpace{.shape = {kSpiderObservation}, .low = {}, .high = {}};
}

hne::SpaceSpec SpiderEnvironment::action_space() const {
  return hne::BoxSpace{.shape = {kSpiderJoints},
                       .low = std::vector<float>(kSpiderJoints, -1.0f),
                       .high = std::vector<float>(kSpiderJoints, 1.0f)};
}

double SpiderEnvironment::Uniform(double lo, double hi) {
  return std::uniform_real_distribution<double>(lo, hi)(random_);
}

hne::Tensor SpiderEnvironment::reset(int32_t seed) {
  if (seed >= 0) random_.seed(static_cast<uint32_t>(seed));
  const double ground = Uniform(0, 1) > rough_ ? 0.0 : Uniform(0, bumps_);
  MakeGround(held_ground_.value_or(ground));
  const double yaw = Uniform(-kPi, kPi);
  const double x = Uniform(-2, 2);
  const double y = Uniform(-2, 2);
  body_.Reset(x, y, Ground(x, y), yaw);
  // A little noise in each joint, so it doesn't learn to start from one pose.
  std::normal_distribution<double> joint(0.0, 0.05);
  for (int i = 0; i < kSpiderJoints; i++) {
    body_.data().qpos[7 + i] = joint(random_);
  }
  mj_forward(&body_.model(), &body_.data());
  last_.fill(0);
  feet_ = body_.Feet();
  steps_ = 0;
  command_ = NewCommand();
  // The clock starts anywhere in its cycle.
  phase_ = Uniform(0, 1);
  return Seen();
}

hne::StepResult SpiderEnvironment::step(const hne::Action& action) {
  std::array<float, kSpiderJoints> act{};
  const std::vector<float>& a = action.as_continuous();
  for (int i = 0; i < kSpiderJoints; i++) act[i] = std::clamp(a[i], -1.f, 1.f);
  body_.Step(act);
  steps_++;

  const SpiderSense s = body_.Sense();
  const mjData& d = body_.data();
  const SpiderCommand& c = command_;
  // Following the command, which is worth one at best and falls off as the
  // speed or the turn misses it, slowly enough that a first clumsy step
  // the right way earns something.
  const double miss =
      (s.velocity[0] - c.forward) * (s.velocity[0] - c.forward) +
      (s.velocity[1] - c.left) * (s.velocity[1] - c.left);
  const double follow = std::exp(-miss / 0.05);
  const double turn =
      std::exp(-(s.spin[2] - c.turn) * (s.spin[2] - c.turn) / 0.25);
  // And what a spider shouldn't do: bob, roll, tilt, twitch, strain or
  // sink onto its belly.
  const double height = d.qpos[2] - Ground(d.qpos[0], d.qpos[1]);
  double twitch = 0;
  double strain = 0;
  double swing = 0;
  for (int i = 0; i < kSpiderJoints; i++) {
    twitch += (act[i] - last_[i]) * (act[i] - last_[i]);
    strain += d.actuator_force[i] * d.actuator_force[i];
    swing += d.qvel[6 + i] * d.qvel[6 + i];
  }
  const double penalties =
      s.velocity[2] * s.velocity[2] +
      0.05 * (s.spin[0] * s.spin[0] + s.spin[1] * s.spin[1]) +
      2.0 * (s.down[0] * s.down[0] + s.down[1] * s.down[1]) + 0.02 * twitch +
      0.0005 * strain + 0.00005 * swing + 2.0 * std::max(0.0, 0.07 - height);

  // The gait, with a foot down as planned worth twice one up as planned,
  // and each foot scored on its own planned height, so a raised leg costs
  // its share. Sliding feet and a pose far from the middle cost too.
  const bool moving = Moving(c);
  const std::array<bool, 8> plan = PlannedDown(phase_, moving);
  const std::array<double, 8> planned = PlannedHeights(phase_, moving);
  const std::array<bool, 8> down = body_.FeetDown();
  const std::array<std::array<double, 3>, 8> feet = body_.Feet();
  double holding = 0;
  double held = 0;
  double swinging = 0;
  double lifted = 0;
  double heights = 0;
  double slip = 0;
  for (int i = 0; i < 8; i++) {
    if (plan[i]) {
      holding++;
      held += down[i];
    } else {
      swinging++;
      lifted += !down[i];
    }
    const double h =
        feet[i][2] - Ground(feet[i][0], feet[i][1]) - SpiderBody::kFootRadius;
    heights += std::exp(-(h - planned[i]) * (h - planned[i]) / 0.0004) / 8;
    if (down[i]) {
      const double vx = (feet[i][0] - feet_[i][0]) / SpiderBody::kControlStep;
      const double vy = (feet[i][1] - feet_[i][1]) / SpiderBody::kControlStep;
      slip += vx * vx + vy * vy;
    }
  }
  feet_ = feet;
  double pose = 0;
  for (int i = 0; i < kSpiderJoints; i++) pose += d.qpos[7 + i] * d.qpos[7 + i];
  const double gait =
      held / holding + (swinging > 0 ? 0.5 * lifted / swinging : 0.5);
  phase_ = std::fmod(phase_ + kGaitHz * SpiderBody::kControlStep, 1.0);

  // Following the command is worth three at best, and the gait one at
  // first, then five once the spider walks.
  trained.fetch_add(1, std::memory_order_relaxed);
  double reward = 2 * follow + turn + GaitWeight() * (gait / 1.5 + heights) -
                  (penalties + 0.5 * slip + 0.02 * pose) + 0.2;

  last_ = act;
  const bool fell = s.down[2] > -0.4 || height < 0.02;
  if (fell) reward -= 10;
  if (steps_ % kCommandSteps == 0) command_ = NewCommand();

  hne::StepResult r;
  r.observation = Seen();
  r.reward = static_cast<float>(reward);
  r.terminated = fell;
  r.truncated = !fell && steps_ >= kEpisodeSteps;
  return r;
}

hne::Tensor SpiderEnvironment::Seen() const {
  const mjData& d = body_.data();
  return hne::Tensor::from_flat(
      Observe(body_, last_, command_, d.qpos[2] - Ground(d.qpos[0], d.qpos[1]),
              phase_));
}

SpiderCommand SpiderEnvironment::NewCommand() {
  if (held_) return *held_;
  // A tenth of the time it's asked to stand still, and otherwise to walk at
  // up to 0.6 m/s forward, 0.2 back, 0.3 sideways, and to turn at up to a
  // radian a second, now and then only turning or only walking ahead.
  if (Uniform(0, 1) < 0.1) return {};
  SpiderCommand c{Uniform(-0.2, 0.6), Uniform(-0.3, 0.3), Uniform(-1.0, 1.0)};
  const double r = Uniform(0, 1);
  if (r < 0.15) {
    c.forward = c.left = 0;
  } else if (r < 0.35) {
    c.left = c.turn = 0;
  }
  return c;
}

void SpiderEnvironment::MakeGround(double height) {
  const int n = kSpiderGroundSamples;
  std::fill(ground_.begin(), ground_.end(), 0.0);
  if (height > 0) {
    // Six crossed waves, and pebbles of 8 samples a side on top.
    for (int k = 0; k < 6; k++) {
      const double kx = Uniform(4, 18);
      const double ky = Uniform(4, 18);
      const double px = Uniform(0, 2 * kPi);
      const double py = Uniform(0, 2 * kPi);
      for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
          ground_[i * n + j] += std::sin(kx * 2 * kPi * j / n + px) *
                                std::sin(ky * 2 * kPi * i / n + py);
        }
      }
    }
    const int cells = n / 8;
    std::vector<double> pebbles(cells * cells);
    for (double& p : pebbles) p = 0.6 * Uniform(-1, 1);
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) {
        ground_[i * n + j] += pebbles[(i / 8) * cells + j / 8];
      }
    }
    const auto [lo, hi] = std::minmax_element(ground_.begin(), ground_.end());
    const double low = *lo;
    const double span = *hi - *lo + 1e-9;
    for (double& g : ground_) g = (g - low) / span;
  }
  // MuJoCo's height field holds heights from 0 to 1, scaled by its size's
  // third number.
  mjModel& m = body_.model();
  for (int i = 0; i < n * n; i++) {
    m.hfield_data[i] = static_cast<float>(ground_[i]);
  }
  m.hfield_size[2] = std::max(height, 1e-4);
  ground_height_ = height;
}

double SpiderEnvironment::Ground(double x, double y) const {
  const int n = kSpiderGroundSamples;
  const double size = kSpiderGroundSize;
  const int i =
      std::clamp(static_cast<int>((y + size) / (2 * size) * (n - 1)), 0, n - 1);
  const int j =
      std::clamp(static_cast<int>((x + size) / (2 * size) * (n - 1)), 0, n - 1);
  return ground_[i * n + j] * ground_height_;
}

}  // namespace nanommo
