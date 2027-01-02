#ifndef NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
#define NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_

#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "absl/functional/any_invocable.h"

namespace nanommo {

/// Runs work on other threads and the callbacks on the main thread.
///
/// ```
///  on a computer   Start() --> thread: work, which may block --> Run(): done
///  in a browser    Start() --> Run(): work --nullopt--> next Run(): work ...
///                                       +--result--> done
/// ```
///
/// A page has one thread, which work that blocks would freeze.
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

  /// Runs work on a new thread, then done with the result in a later Run().
  /// work returns a std::optional, and is called again after a nullopt.
  template <typename Work, typename Done>
  void Start(Work work, Done done) {
    ++out_;
    Spawn([this, work = std::move(work), done = std::move(done)]() mutable {
      auto result = work();
      if (!result) {
        return false;
      }
      Post([this, done = std::move(done),
            result = *std::move(result)]() mutable {
        --out_;
        std::move(done)(std::move(result));
      });
      return true;
    });
  }

  int out() const { return out_; }

 private:
  /// Calls errand until it returns true.
  void Spawn(absl::AnyInvocable<bool()> errand);

  std::mutex mutex_;
  std::vector<absl::AnyInvocable<void() &&>> posted_;
  std::vector<std::thread> threads_;
  // In a browser.
  std::vector<absl::AnyInvocable<bool()>> errands_;
  // Main thread only.
  int out_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
