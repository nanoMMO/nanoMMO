#ifndef NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
#define NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_

#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "absl/functional/any_invocable.h"

namespace nanommo {

/// Work for the client's main loop from other threads, which the loop runs
/// once a frame with Run, on its own thread, where the game's state can be
/// touched without locks. Start makes a slow call, such as a login, on a
/// thread of its own and hands its result back through the queue, which keeps
/// the frame drawing while the call waits on the network. The browser build
/// runs on one thread, where Start makes the call at once and its result still
/// waits for the next Run.
class MainLoopQueue {
 public:
  MainLoopQueue() = default;
  /// Joins the threads Start began, which waits for their calls to return.
  ~MainLoopQueue();

  MainLoopQueue(const MainLoopQueue&) = delete;
  MainLoopQueue& operator=(const MainLoopQueue&) = delete;

  /// Queues work for the next Run, from the main loop's thread or another.
  void Post(absl::AnyInvocable<void() &&> work);

  /// Runs the work posted since the last Run on the thread that calls it, in
  /// the order it was posted, and joins the threads Start began once none of
  /// their calls is still out. Work posted while it runs waits for the next.
  void Run();

  /// Calls work on a thread of its own and posts done with what it returned,
  /// which a later Run calls on the main loop's thread. Called from the main
  /// loop's thread, as it counts the call as out until done has run.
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
  // Touched on the main loop's thread alone, by Start and by the work it
  // posts, which Run calls.
  int out_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_MAIN_LOOP_QUEUE_H_
