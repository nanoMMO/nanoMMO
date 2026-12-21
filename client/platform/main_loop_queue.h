#ifndef NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
#define NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_

#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "absl/functional/any_invocable.h"

namespace nanommo {

/// Hands work from other threads to the main loop. A browser runs it at once.
class MainLoopQueue {
 public:
  MainLoopQueue() = default;
  /// Waits for the calls Start began.
  ~MainLoopQueue();

  MainLoopQueue(const MainLoopQueue&) = delete;
  MainLoopQueue& operator=(const MainLoopQueue&) = delete;

  /// From the main loop's thread or another.
  void Post(absl::AnyInvocable<void() &&> work);

  /// Work posted while it runs waits for the next Run.
  void Run();

  /// Calls work on its own thread, and done in a later Run.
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

  /// How many calls Start began whose done hasn't run yet.
  int out() const { return out_; }

 private:
  void Spawn(absl::AnyInvocable<void() &&> errand);

  std::mutex mutex_;
  std::vector<absl::AnyInvocable<void() &&>> posted_;
  std::vector<std::thread> threads_;
  // Touched on the main loop's thread alone.
  int out_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
