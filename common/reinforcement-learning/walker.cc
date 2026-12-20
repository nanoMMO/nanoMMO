#include "common/reinforcement-learning/walker.h"

#include <cmath>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <mujoco/mujoco.h>
#include "absl/log/check.h"
#include "nlohmann/json.hpp"

#include "common/reinforcement-learning/gait.h"

namespace nanommo {

SpiderWalker::SpiderWalker(const std::string& policy_json)
    : SpiderWalker(
          hne::PolicyNet::from_json(nlohmann::json::parse(policy_json))) {}

SpiderWalker::SpiderWalker(hne::PolicyNet policy) : policy_(std::move(policy)) {
  CHECK_EQ(policy_.obs_size(), kSpiderObservation);
  CHECK_EQ(policy_.act_size(), kSpiderJoints);
}

void SpiderWalker::Reset(double x, double y, double yaw) {
  body_.Reset(x, y, 0, yaw);
  last_.fill(0);
  phase_ = 0;
}

void SpiderWalker::Step(const SpiderCommand& command) {
  const std::vector<float> seen =
      Observe(body_, last_, command, body_.data().qpos[2], phase_);
  policy_.forward(seen, last_);
  body_.Step(last_);
  phase_ = std::fmod(phase_ + kGaitHz * SpiderBody::kControlStep, 1.0);
}

void SpiderWalker::Recentre() {
  mjData& d = body_.data();
  d.qpos[0] = 0;
  d.qpos[1] = 0;
  mj_forward(&body_.model(), &d);
}

}  // namespace nanommo
