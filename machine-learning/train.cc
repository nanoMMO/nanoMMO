// Trains a creature to walk with HNE's PPO and writes the policy as JSON.
//   nanommo_rl_train <folder> [steps] [creature]
//
//   <folder>/00M.json      the untrained policy
//   <folder>/02M.json ...  the policy each two million steps
//   <folder>/resume.pt     where the next run in this folder goes on
//   <folder>/training.csv  the progress
//   <folder>/policy.json   the policy at the end

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>  // NOLINT(build/c++17)
#include <format>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "hne/hne.hpp"
#include "machine-learning/environment.h"
#include "machine-learning/policy.h"

namespace {

constexpr int64_t kInterval = 2'000'000;

/// Lines of a training.csv, without the header, up to `steps`.
std::vector<std::string> LinesUpTo(const std::filesystem::path& csv,
                                   int64_t steps) {
  std::vector<std::string> lines;
  std::ifstream file(csv);
  std::string line;
  std::getline(file, line);
  while (std::getline(file, line)) {
    if (std::strtoll(line.c_str(), nullptr, 10) <= steps) lines.push_back(line);
  }
  return lines;
}

/// Writes the files of the folder while the policy trains.
class Writer : public hne::ITrainerCallback {
 public:
  Writer(std::filesystem::path folder, const nanommo::Creature& creature)
      : folder_(std::move(folder)), creature_(creature) {}

  void on_training_start(const hne::Trainer& trainer) override {
    steps_before_ = trainer.total_timesteps();
    next_ = (steps_before_ / kInterval + 1) * kInterval;
    const std::filesystem::path csv = folder_ / "training.csv";
    // The lines after the checkpoint are of steps that train again.
    const std::vector<std::string> before = LinesUpTo(csv, steps_before_);
    log_.open(csv);
    log_ << "steps,reward,length,seconds\n";
    if (steps_before_ > 0) {
      std::cout << std::format("going on from {} steps\n", steps_before_);
      for (const std::string& line : before) log_ << line << "\n";
      if (!before.empty()) {
        const std::string& last = before.back();
        seconds_before_ =
            std::strtod(last.c_str() + last.rfind(',') + 1, nullptr);
      }
    }
    log_ << std::flush;
    start_ = std::chrono::steady_clock::now();
  }

  void on_rollout_end(const hne::Trainer& trainer) override {
    // Before the first update, with the first statistics of the observations.
    if (trainer.current_iteration() == 0) Export(trainer, "00M.json");
  }

  void on_update(const hne::Trainer& trainer,
                 const hne::TrainingMetrics& m) override {
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start_)
            .count();
    log_ << std::format("{},{:.1f},{:.1f},{:.0f}\n", m.total_timesteps,
                        m.mean_episode_reward, m.mean_episode_length,
                        seconds_before_ + seconds)
         << std::flush;
    std::cout << std::format(
                     "{:>10} steps  reward {:7.1f}  length {:6.1f}  "
                     "{:5.0f} steps/s\n",
                     m.total_timesteps, m.mean_episode_reward,
                     m.mean_episode_length,
                     static_cast<double>(m.total_timesteps - steps_before_) /
                         seconds)
              << std::flush;
    if (m.total_timesteps >= next_) {
      Export(trainer, std::format("{:02}M.json", next_ / 1'000'000));
      Save(trainer);
      next_ += kInterval;
    }
  }

  void Export(const hne::Trainer& trainer, const std::string& name) const {
    // Renamed once complete, since nanommo_rl_wall reads the folder meanwhile.
    const std::filesystem::path partial = folder_ / (name + ".partial");
    if (!trainer.export_policy_json(partial.string())) {
      std::cerr << "could not write " << name << "\n";
      return;
    }
    nanommo::NameCreature(partial, creature_);
    std::filesystem::rename(partial, folder_ / name);
  }

  void Save(const hne::Trainer& trainer) const {
    if (!trainer.save_checkpoint((folder_ / "resume.pt").string())) {
      std::cerr << "could not write resume.pt\n";
    }
  }

 private:
  std::filesystem::path folder_;
  const nanommo::Creature& creature_;
  std::ofstream log_;
  std::chrono::steady_clock::time_point start_;
  int64_t next_ = kInterval;
  int64_t steps_before_ = 0;
  double seconds_before_ = 0;
};

/// The creature of a run that goes on, or null for a folder without one.
const nanommo::Creature* CreatureOf(const std::filesystem::path& folder) {
  try {
    return nanommo::LoadPolicy(folder / "00M.json").creature;
  } catch (const std::exception&) {
    return nullptr;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "usage: nanommo_rl_train <folder> [steps] [creature]\n";
    return 2;
  }
  const std::filesystem::path out = argv[1];
  const nanommo::Creature* before = CreatureOf(out);
  const nanommo::Creature* creature =
      before != nullptr ? before : &nanommo::Spider();
  if (argc > 3) creature = nanommo::FindCreature(argv[3]);
  if (creature == nullptr) {
    std::cerr << "no creature is called " << argv[3] << "\n";
    return 2;
  }
  if (before != nullptr && before != creature) {
    std::cerr << std::format("{} has a run of the creature {}\n", out.string(),
                             before->name);
    return 2;
  }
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
  config.hidden_sizes = {256, 128};
  config.shared_trunk = false;
  config.activation = "elu";
  config.init_log_std = -0.7f;
  config.normalize_observations = true;
  config.normalize_rewards = true;
  config.ppo.mini_batch_size = 2560;
  config.ppo.num_epochs = 5;
  config.ppo.learning_rate = 3e-4f;
  config.ppo.clip_epsilon = 0.2f;
  config.ppo.entropy_coeff = 0.0f;
  config.ppo.max_grad_norm = 1.0f;
  config.ppo.target_kl = 0.03f;

  const std::string resume = (out / "resume.pt").string();
  const bool resumes = std::filesystem::exists(resume);
  // A resumed run gets other episodes than the ones it began with.
  const int32_t updates =
      resumes ? static_cast<int32_t>(
                    LinesUpTo(out / "training.csv", INT64_MAX).size())
              : 0;
  config.seed = 1 + updates;

  hne::Trainer trainer(config);
  uint32_t seed = 1000 + static_cast<uint32_t>(updates);
  trainer.set_environment_factory([&] {
    return std::make_unique<nanommo::CreatureEnvironment>(*creature, seed++);
  });
  const auto writer = std::make_shared<Writer>(out, *creature);
  trainer.add_callback(writer);
  if (resumes && !trainer.load_checkpoint(resume)) return 1;
  trainer.train();
  if (trainer.state() != hne::Trainer::State::Finished) return 1;
  writer->Export(trainer, "policy.json");
  writer->Save(trainer);
}
