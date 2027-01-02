#include "client/scenery/tower_magic.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <vector>

#include <raymath.h>

#include "client/figures/held_poses.h"

namespace nanommo {

namespace {

// Meters over the foot of the tower, between the claws of TowerCubes().
constexpr float kOver = 6.75f;

constexpr float kVortex = 0.85f;
constexpr float kBall = 0.32f;
constexpr float kBurst = 0.45f;

// Meters over the feet of the player.
constexpr float kChest = 1.1f;
// Meters over the straight line at the middle of the way.
constexpr float kArc = 0.8f;

// At a size of 1, to the tips of the claws.
constexpr Vector3 kClaws{1.2f, 0.25f, 1.2f};

float Smooth(float share) {
  share = std::clamp(share, 0.0f, 1.0f);
  return share * share * (3.0f - 2.0f * share);
}

Knot In(Color color) {
  return {.struck = kClaws,
          .color = color,
          .shade = ColorBrightness(color, -0.62f),
          .sparks = ColorLerp(color, WHITE, 0.72f)};
}

}  // namespace

Vector3 VortexOver(Vector3 foot) { return {foot.x, foot.y + kOver, foot.z}; }

float TowerMagic::Held(float phase) const {
  return std::floor(phase * kPosesASecond) / kPosesASecond;
}

void TowerMagic::Update(const std::vector<Figure>& figures, float seconds,
                        const std::function<void(Vector3, Color)>& burst) {
  knots_.clear();
  for (auto& [id, tower] : towers_) {
    tower.seen = false;
  }
  for (const Figure& figure : figures) {
    if (!figure.tower) {
      continue;
    }
    const auto [found, fresh] = towers_.try_emplace(figure.id);
    Tower& tower = found->second;
    const bool fallen = figure.to == protocol::MOTION_DEAD;
    if (fresh) {
      tower.stands = fallen ? 0.0f : 1.0f;
      tower.phase = 3.7f * static_cast<float>(figure.id % 16);
    }
    tower.seen = true;
    tower.stands = std::clamp(tower.stands + (fallen ? -2.0f : 2.0f) * seconds,
                              0.0f, 1.0f);
    const bool throws = figure.to == protocol::MOTION_ATTACK && figure.aim &&
                        figure.hit > kGathers && figure.swing > figure.hit;
    const float angry = throws                              ? 1.0f
                        : figure.health < figure.max_health ? 0.35f
                                                            : 0.0f;
    tower.anger += (angry - tower.anger) * (1.0f - std::exp(-4.0f * seconds));
    tower.phase += seconds * (0.8f + 1.1f * tower.anger);

    if (tower.stands > 0.0f) {
      Knot vortex = In(figure.color);
      vortex.at = VortexOver(figure.position);
      vortex.size = kVortex * Smooth(tower.stands);
      vortex.anger = tower.anger;
      vortex.phase = tower.phase;
      vortex.shown = Held(tower.phase);
      knots_.push_back(vortex);
    }
    if (throws && figure.aim) {
      Throw(figure, *figure.aim, tower, burst);
    } else {
      tower.into = 0.0f;
    }
  }
  std::erase_if(towers_, [](const auto& entry) { return !entry.second.seen; });
}

void TowerMagic::Throw(const Figure& figure, Vector3 aim, Tower& tower,
                       const std::function<void(Vector3, Color)>& burst) {
  const Vector3 over = VortexOver(figure.position);
  const float into = std::fmod(figure.to_time, figure.swing);
  const Vector3 chest = Vector3Add(
      figure.position,
      {aim.x - figure.position.x, aim.y + kChest, aim.z - figure.position.z});
  if (burst && tower.into < figure.hit && into >= figure.hit) {
    burst(chest, figure.color);
  }
  tower.into = into;
  if (into >= figure.hit + kBursts) {
    return;
  }
  Knot ball = In(figure.color);
  // It flies at the player.
  ball.gives_way = false;
  ball.anger = 1.0f;
  ball.hot = 1.0f;
  ball.phase = 2.0f * tower.phase + 5.0f;
  ball.shown = Held(ball.phase);
  if (into < kGathers) {
    ball.at = over;
    ball.size = kBall * Smooth(into / kGathers);
  } else if (into < figure.hit) {
    // Slow at first.
    const float way = (into - kGathers) / (figure.hit - kGathers);
    const auto at = [&](float share) {
      Vector3 between = Vector3Lerp(over, chest, share * (0.4f + 0.6f * share));
      between.y += kArc * std::sin(PI * share);
      return between;
    };
    ball.at = at(way);
    ball.size = kBall;
    // The whips stream out behind it.
    ball.swallowed = 0.5f * Knots::kSwallow;
    ball.from = Vector3Subtract(
        ball.at,
        Vector3Scale(Vector3Subtract(at(way + 0.05f), ball.at), 20.0f));
  } else {
    const float share = (into - figure.hit) / kBursts;
    ball.at = chest;
    ball.size = kBurst * std::sin(PI * std::sqrt(std::max(share, 0.12f)));
  }
  if (ball.size > 0.02f) {
    knots_.push_back(ball);
  }
}

}  // namespace nanommo
