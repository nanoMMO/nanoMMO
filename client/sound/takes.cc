#include "client/sound/takes.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>  // NOLINT(build/c++11)
#include <utility>
#include <vector>

namespace nanommo {

namespace {

int16_t Quantized(float sample) {
  return static_cast<int16_t>(
      std::lround(32767.0f * std::clamp(sample, -1.0f, 1.0f)));
}

}  // namespace

Take Pack(const Stereo& sound) {
  Pcm pcm = {.channels = sound.right.empty() ? 1u : 2u};
  pcm.samples.reserve(sound.left.size() * pcm.channels);
  for (std::size_t i = 0; i < sound.left.size(); ++i) {
    pcm.samples.push_back(Quantized(sound.left[i]));
    if (pcm.channels == 2) {
      pcm.samples.push_back(Quantized(sound.right[i]));
    }
  }
  return std::make_shared<const Pcm>(std::move(pcm));
}

Takes::Takes(On on) {
#if !defined(__EMSCRIPTEN__)
  if (on == On::kThread) {
    thread_ = std::thread([this] {
      std::unique_lock lock(mutex_);
      while (!stop_) {
        if (!RunOne(lock)) {
          changed_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
        }
      }
    });
  }
#endif
}

Takes::~Takes() {
  {
    const std::scoped_lock lock(mutex_);
    stop_ = true;
  }
  changed_.notify_all();
  if (thread_.joinable()) {
    thread_.join();
  }
}

void Takes::Want(const Key& key, int count, const Make& make) {
  {
    const std::scoped_lock lock(mutex_);
    const auto [found, fresh] = sets_.try_emplace(key);
    if (!fresh) {
      return;
    }
    // Knuth multiplicative hash, to decorrelate the seeds.
    found->second.seed = 2654435761u * static_cast<uint32_t>(sets_.size());
    found->second.make = make;
    found->second.takes.resize(static_cast<std::size_t>(count));
    for (std::size_t at = 0; at < found->second.takes.size(); ++at) {
      jobs_.push_back({.key = key, .at = at});
    }
  }
  changed_.notify_all();
}

bool Takes::RunOne(std::unique_lock<std::mutex>& lock) {
  if (jobs_.empty()) {
    return false;
  }
  const Job job = jobs_.front();
  jobs_.pop_front();
  // std::map nodes are stable and `make` is immutable, so both are safe without
  // the lock.
  Set& set = sets_.at(job.key);
  if (set.takes[job.at] != nullptr) {
    return true;
  }
  const uint32_t seed = set.seed + static_cast<uint32_t>(job.at);
  ++running_;
  lock.unlock();
  Take take = Pack(set.make(seed));
  lock.lock();
  --running_;
  set.takes[job.at] = std::move(take);
  changed_.notify_all();
  return true;
}

Take Takes::Pick(Set& set, uint32_t roll) {
  const auto count = static_cast<uint32_t>(set.takes.size());
  Take fallback;
  for (uint32_t step = 0; step < count; ++step) {
    const auto at = static_cast<int>((roll + step) % count);
    const Take& take = set.takes[static_cast<std::size_t>(at)];
    if (take == nullptr) {
      continue;
    }
    if (at != set.last) {
      set.last = at;
      return take;
    }
    fallback = take;
  }
  return fallback;
}

Take Takes::Next(const Key& key) {
  const std::scoped_lock lock(mutex_);
  const auto found = sets_.find(key);
  if (found == sets_.end()) {
    return nullptr;
  }
  rolls_ = rolls_ * 1664525u + 1013904223u;
  return Pick(found->second, rolls_ >> 16);
}

Take Takes::Now(const Key& key) {
  if (Take take = Next(key)) {
    return take;
  }
  std::unique_lock lock(mutex_);
  const auto found = sets_.find(key);
  if (found == sets_.end() || found->second.takes.empty()) {
    return nullptr;
  }
  Set& set = found->second;
  lock.unlock();
  Take take = Pack(set.make(set.seed));
  lock.lock();
  if (set.takes[0] == nullptr) {
    set.takes[0] = take;
  }
  set.last = 0;
  return take;
}

void Takes::Work(float seconds) {
  if (thread_.joinable()) {
    return;
  }
  using Clock = std::chrono::steady_clock;
  const Clock::time_point start = Clock::now();
  std::unique_lock lock(mutex_);
  while (RunOne(lock) &&
         std::chrono::duration<float>(Clock::now() - start).count() < seconds) {
  }
}

void Takes::Finish() {
  std::unique_lock lock(mutex_);
  if (!thread_.joinable()) {
    while (RunOne(lock)) {
    }
    return;
  }
  changed_.wait(lock, [this] { return jobs_.empty() && running_ == 0; });
}

int Takes::made() const {
  const std::scoped_lock lock(mutex_);
  int made = 0;
  for (const auto& [key, set] : sets_) {
    made += static_cast<int>(std::ranges::count_if(
        set.takes, [](const Take& take) { return take != nullptr; }));
  }
  return made;
}

std::size_t Takes::bytes() const {
  const std::scoped_lock lock(mutex_);
  std::size_t bytes = 0;
  for (const auto& [key, set] : sets_) {
    for (const Take& take : set.takes) {
      bytes += take != nullptr ? take->samples.size() * sizeof(int16_t) : 0;
    }
  }
  return bytes;
}

}  // namespace nanommo
