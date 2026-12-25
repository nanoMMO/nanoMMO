#include "client/figures/strides.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "common/content/rig.h"

namespace nanommo {

namespace {

constexpr float kGravity = 9.81f;

// Of the height of the hips, how far a foot goes back on the ground.
constexpr float kReach = 0.9f;

float HipsOf(const rig::Rig& rig) {
  for (const rig::Joint& joint : rig.joints()) {
    if (rig.legs_size() > 0 && joint.name() == rig.legs(0).hip()) {
      return joint.at().y();
    }
  }
  return 0.5f * HeightOf(rig);
}

// `scale` is meters of the world in one of the rig.
void Lengthen(rig::Gait& gait, float speed, float scale, float hips) {
  const float froude = speed * speed / (kGravity * hips * scale);
  const float stride = 2.4f * hips * std::pow(froude, 0.34f);
  const float was = static_cast<float>(gait.cycle_ms());
  const float cycle = 1000.0f * stride * scale / speed;
  gait.set_speed(speed / scale);
  gait.set_cycle_ms(static_cast<uint32_t>(std::lround(cycle)));
  gait.set_stance(std::min(gait.stance(), kReach * hips / stride));
  for (skills::Key& key : *gait.mutable_move()->mutable_keys()) {
    key.set_at_ms(static_cast<uint32_t>(
        std::lround(static_cast<float>(key.at_ms()) * gait.cycle_ms() / was)));
  }
}

}  // namespace

rig::Rig KeepingUp(rig::Rig rig, float height, float trot, float gallop) {
  if (rig.walk().lands_size() != 4 || rig.run().lands_size() != 4) {
    return rig;
  }
  const float scale = height / HeightOf(rig);
  const float hips = HipsOf(rig);
  rig::Gait& walk = *rig.mutable_walk();
  Lengthen(walk, trot, scale, hips);
  // Diagonal pairs of legs, the hind ones first.
  const float lands[] = {0.0f, 0.5f, 0.53f, 0.03f};
  walk.mutable_lands()->Assign(std::begin(lands), std::end(lands));
  walk.set_lift(std::max(walk.lift(), 0.17f * hips));
  walk.set_bob(std::max(walk.bob(), 0.05f * hips));
  walk.set_crouch(std::max(walk.crouch(), 0.07f * hips));
  rig::Gait& run = *rig.mutable_run();
  Lengthen(run, gallop, scale, hips);
  run.set_lift(std::max(run.lift(), 0.22f * hips));
  run.set_bob(std::max(run.bob(), 0.08f * hips));
  run.set_crouch(std::max(run.crouch(), 0.1f * hips));
  return rig;
}

float StrideRate(float speed, float made) {
  constexpr float kLonger = 1.4f;
  const float rate = speed / made;
  return rate <= kLonger ? rate : kLonger * std::pow(rate / kLonger, 0.4f);
}

}  // namespace nanommo
