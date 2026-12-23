#ifndef NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
#define NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_

#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "absl/functional/any_invocable.h"

namespace nanommo {

/// Runs work on other threads and its callbacks on the main thread. In a
/// browser the work runs synchronously in Start().
class MainLoopQueue {
 public:
  MainLoopQueue() = default;
  /// Joins the threads of Start().
  ~MainLoopQueue();

  MainLoopQueue(const MainLoopQueue&) = delete;
  MainLoopQueue& operator=(const MainLoopQueue&) = delete;

  /// Thread-safe.
  void Post(absl::AnyInvocable<void() &&> work);

  /// Work posted during Run() waits for the next call.
  void Run();

  /// Runs work on a new thread, then done with its result in a later Run().
  template <typename Work, typename Done>
  void Start(Work work, Done done) {
    ++out_;
    Spawn([this, work = std::move(work), done = std::move(done)]() mutable {
      Post(
          [this, done = std::move(done), result = std::move(work)()]() mutable {
            --out_;
            std::move(done)(std::move(result));
          });
    });
  }

  /// Start() calls whose done callback hasn't run yet.
  int out() const { return out_; }

 private:
  void Spawn(absl::AnyInvocable<void() &&> errand);

  std::mutex mutex_;
  std::vector<absl::AnyInvocable<void() &&>> posted_;
  std::vector<std::thread> threads_;
  // Main thread only.
  int out_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
