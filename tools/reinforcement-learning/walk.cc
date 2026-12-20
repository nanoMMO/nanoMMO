// How each leg of a trained spider takes part as it walks, and how closely it
// follows each command, on flat ground and on bumps of 4 cm.
//   nanommo_rl_walk <policy.json>

#include <array>
#include <format>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "hne/core/policy_net.hpp"

#include "common/reinforcement-learning/model.h"
#include "tools/reinforcement-learning/environment.h"

namespace nanommo {
namespace {

std::vector<float> Act(const hne::PolicyNet& policy, const hne::Tensor& seen) {
  std::vector<float> action(policy.act_size());
  policy.forward(seen.data, action);
  return action;
}

// Eight seconds of walking ahead at 0.4 m/s, the first two left out: the
// share of the time each foot is down, and how many times a second it
// comes down.
void Legs(const hne::PolicyNet& policy) {
  SpiderEnvironment env(11);
  env.Hold({0.4, 0, 0});
  env.HoldGround(0);
  hne::Tensor seen = env.reset(11);
  std::array<int, 8> down{};
  std::array<int, 8> landed{};
  std::array<bool, 8> was{};
  const int steps = 400;
  const int skip = 100;
  for (int t = 0; t < steps; t++) {
    seen = env.step(hne::Action::continuous(Act(policy, seen))).observation;
    const std::array<bool, 8> now = env.body().FeetDown();
    for (int i = 0; i < 8; i++) {
      if (t >= skip) {
        down[i] += now[i];
        if (t > skip) landed[i] += now[i] && !was[i];
      }
      was[i] = now[i];
    }
  }
  std::string names;
  std::string share;
  std::string rate;
  for (int i = 0; i < 8; i++) {
    names += std::format(" {:>5}", kSpiderLegs[i]);
    share +=
        std::format(" {:5.2f}", down[i] / static_cast<double>(steps - skip));
    rate += std::format(" {:5.1f}", landed[i] / ((steps - skip - 1) * 0.02));
  }
  std::cout << "walking ahead at 0.4 m/s\n"
            << "  leg        " << names << "\n"
            << "  foot down  " << share << "\n"
            << "  steps/s    " << rate << "\n";
}

// Ten seconds of each command, the first two left out: the speed and turn
// it asked for, and what the spider did on average.
void Commands(const hne::PolicyNet& policy) {
  const std::vector<std::pair<std::string, SpiderCommand>> commands = {
      {"forward 0.4", {0.4, 0, 0}}, {"forward 0.6", {0.6, 0, 0}},
      {"back 0.15", {-0.15, 0, 0}}, {"sideways 0.25", {0, 0.25, 0}},
      {"turn 0.8", {0, 0, 0.8}},    {"arc", {0.3, 0, 0.5}},
      {"stand", {0, 0, 0}},
  };
  std::cout << std::format("{:<6} {:<14} {:>21}  {:>21}\n", "ground", "command",
                           "asked (fwd left turn)", "got");
  for (double bumps : {0.0, 0.04}) {
    SpiderEnvironment env(7);
    env.HoldGround(bumps);
    for (const auto& [name, command] : commands) {
      env.Hold(command);
      hne::Tensor seen = env.reset(7);
      std::array<double, 3> sum{};
      int counted = 0;
      bool fell = false;
      for (int t = 0; t < 500; t++) {
        const hne::StepResult r =
            env.step(hne::Action::continuous(Act(policy, seen)));
        seen = r.observation;
        if (t >= 100) {
          const SpiderSense s = env.body().Sense();
          sum[0] += s.velocity[0];
          sum[1] += s.velocity[1];
          sum[2] += s.spin[2];
          counted++;
        }
        if (r.terminated) {
          fell = true;
          break;
        }
      }
      const double n = counted > 0 ? counted : 1;
      std::cout << std::format(
          "{:<6} {:<14} {:6.2f} {:6.2f} {:6.2f}   {:6.2f} {:6.2f} {:6.2f}{}\n",
          bumps > 0 ? "bumpy" : "flat", name, command.forward, command.left,
          command.turn, sum[0] / n, sum[1] / n, sum[2] / n,
          fell ? "  fell" : "");
    }
  }
}

}  // namespace
}  // namespace nanommo

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: nanommo_rl_walk <policy.json>\n";
    return 2;
  }
  const hne::PolicyNet policy = hne::PolicyNet::load(argv[1]);
  nanommo::Legs(policy);
  std::cout << "\n";
  nanommo::Commands(policy);
}
