#include "client/render/spread.h"

#include <algorithm>
#include <vector>

#if !defined(__EMSCRIPTEN__)
#include <thread>
#endif

namespace nanommo {

void Spread(int n, const std::function<void(int)>& fn) {
#if defined(__EMSCRIPTEN__)
  for (int i = 0; i < n; ++i) {
    fn(i);
  }
#else
  const int workers =
      static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1U, 8U));
  std::vector<std::thread> threads;
  threads.reserve(workers);
  for (int w = 0; w < workers; ++w) {
    threads.emplace_back([&, w] {
      for (int i = w; i < n; i += workers) {
        fn(i);
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
#endif
}

}  // namespace nanommo
