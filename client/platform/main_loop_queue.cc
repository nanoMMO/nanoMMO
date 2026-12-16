#include "client/platform/main_loop_queue.h"

#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace nanommo {

MainLoopQueue::~MainLoopQueue() {
  for (std::thread& thread : threads_) {
    thread.join();
  }
}

void MainLoopQueue::Post(absl::AnyInvocable<void() &&> work) {
  const std::lock_guard lock(mutex_);
  posted_.push_back(std::move(work));
}

void MainLoopQueue::Run() {
  std::vector<absl::AnyInvocable<void() &&>> posted;
  {
    const std::lock_guard lock(mutex_);
    posted.swap(posted_);
  }
  for (absl::AnyInvocable<void() &&>& work : posted) {
    std::move(work)();
  }
  if (out_ == 0) {
    for (std::thread& thread : threads_) {
      thread.join();
    }
    threads_.clear();
  }
}

void MainLoopQueue::Spawn(absl::AnyInvocable<void() &&> errand) {
#if defined(__EMSCRIPTEN__)
  std::move(errand)();
#else
  threads_.emplace_back(std::move(errand));
#endif
}

}  // namespace nanommo
