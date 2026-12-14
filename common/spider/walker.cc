#include "common/spider/walker.h"

#include <span>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "nlohmann/json.hpp"

namespace nanommo {

SpiderWalker::SpiderWalker(const std::string& policy_json)
    : policy_(hne::PolicyNet::from_json(nlohmann::json::parse(policy_json))) {
  CHECK_EQ(policy_.obs_size(), kSpiderObservation);
  CHECK_EQ(policy_.act_size(), kSpiderJoints);
}

void SpiderWalker::Reset(double x, double y, double yaw) {
  body_.Reset(x, y, 0, yaw);
  last_.fill(0);
}

void SpiderWalker::Step(const SpiderCommand& command) {
  const std::vector<float> seen =
      Observe(body_, last_, command, body_.data().qpos[2]);
  policy_.forward(seen, last_);
  body_.Step(last_);
}

}  // namespace nanommo
