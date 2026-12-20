// Trains the spider's policy with HNE's PPO, ten spiders at a time on ten
// threads, and writes it as JSON every two million steps and at the end.
//   nanommo_rl_train <folder> [steps]

#include <chrono>
#include <cstdint>
#include <filesystem>  // NOLINT(build/c++17)
#include <format>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "hne/hne.hpp"

#include "tools/reinforcement-learning/environment.h"

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "usage: nanommo_rl_train <folder> [steps]\n";
    return 2;
  }
  const std::filesystem::path out = argv[1];
  std::filesystem::create_directories(out);

  hne::TrainerConfig config;
  config.num_envs = 10;
  config.num_threads = 10;
  config.torch_threads = 2;
  config.rollout_length = 1024;
  config.total_timesteps = argc > 2 ? std::stoll(argv[2]) : 40'000'000;
  config.gamma = 0.99f;
  config.gae_lambda = 0.95f;
  config.eval_interval = 0;
  config.checkpoint_interval = 0;
  // An actor and a critic of their own, each two layers of 256 and 128.
  config.hidden_sizes = {256, 128};
  config.shared_trunk = false;
  config.activation = "elu";
  config.init_log_std = -0.7f;
  // The observation's numbers and the rewards, scaled by their running
  // averages as training goes.
  config.normalize_observations = true;
  config.normalize_rewards = true;
  config.ppo.mini_batch_size = 2560;
  config.ppo.num_epochs = 5;
  config.ppo.learning_rate = 3e-4f;
  config.ppo.clip_epsilon = 0.2f;
  config.ppo.entropy_coeff = 0.0f;
  config.ppo.max_grad_norm = 1.0f;
  config.ppo.target_kl = 0.03f;
  config.seed = 1;

  hne::Trainer trainer(config);
  uint32_t seed = 1000;
  trainer.set_environment_factory(
      [&] { return std::make_unique<nanommo::SpiderEnvironment>(seed++); });

  std::ofstream log(out / "training.csv");
  log << "steps,reward,length,seconds\n";
  const auto start = std::chrono::steady_clock::now();
  int64_t next = 2'000'000;
  auto progress = std::make_shared<hne::LambdaCallback>();
  progress->on_update_fn = [&](const hne::TrainingMetrics& m) {
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
            .count();
    log << std::format("{},{:.1f},{:.1f},{:.0f}\n", m.total_timesteps,
                       m.mean_episode_reward, m.mean_episode_length, seconds)
        << std::flush;
    std::cout << std::format(
                     "{:>10} steps  reward {:7.1f}  length {:6.1f}  "
                     "{:5.0f} steps/s\n",
                     m.total_timesteps, m.mean_episode_reward,
                     m.mean_episode_length, m.total_timesteps / seconds)
              << std::flush;
    if (m.total_timesteps >= next) {
      trainer.export_policy_json(
          (out / std::format("{:02}M.json", m.total_timesteps / 1'000'000))
              .string());
      next += 2'000'000;
    }
  };
  trainer.add_callback(progress);
  trainer.train();
  if (trainer.state() != hne::Trainer::State::Finished) return 1;
  trainer.export_policy_json((out / "policy.json").string());
}
