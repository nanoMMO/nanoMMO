#include "common/reinforcement-learning/gait.h"

#include <array>
#include <cmath>
#include <numbers>

namespace nanommo {
namespace {

/// The swinging four, and how far through their swing they are, or none
/// between the halves.
const std::array<int, 4>* Swinging(double phase, double& through) {
  if (phase < 0.45) {
    through = phase / 0.45;
    return &kGaitFirst;
  }
  if (phase >= 0.5 && phase < 0.95) {
    through = (phase - 0.5) / 0.45;
    return &kGaitSecond;
  }
  return nullptr;
}

}  // namespace

bool Moving(const SpiderCommand& command) {
  return std::abs(command.forward) + std::abs(command.left) > 0.05 ||
         std::abs(command.turn) > 0.1;
}

std::array<double, 8> PlannedHeights(double phase, bool moving) {
  std::array<double, 8> heights{};
  double through = 0;
  const std::array<int, 4>* legs = moving ? Swinging(phase, through) : nullptr;
  if (legs != nullptr) {
    for (int i : *legs) {
      heights[i] = kGaitSwingHeight * std::sin(std::numbers::pi * through);
    }
  }
  return heights;
}

std::array<bool, 8> PlannedDown(double phase, bool moving) {
  std::array<bool, 8> down;
  down.fill(true);
  double through = 0;
  const std::array<int, 4>* legs = moving ? Swinging(phase, through) : nullptr;
  if (legs != nullptr) {
    for (int i : *legs) down[i] = false;
  }
  return down;
}

}  // namespace nanommo
