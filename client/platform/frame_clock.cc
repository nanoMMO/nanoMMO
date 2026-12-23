#include "client/platform/frame_clock.h"

#include <algorithm>
#include <cmath>

#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/thread_policy.h>
#endif

namespace nanommo {

namespace {

// Frames per second, for a frame that is due already.
constexpr double kFastest = 1000.0;

}  // namespace

int FrameClock::TargetFor(double began) {
  due_ += period_;
  if (due_ < began || due_ > began + 2.0 * period_) {
    due_ = began + period_;
  }
  // Rounded up, since raylib takes whole numbers and a sleep is never short.
  return static_cast<int>(
      std::ceil(std::min(1.0 / std::max(due_ - began, 1e-6), kFastest)));
}

void WakeSooner() {
#ifdef __APPLE__
  thread_latency_qos_policy_data_t policy = {LATENCY_QOS_TIER_0};
  const thread_port_t thread = mach_thread_self();
  thread_policy_set(thread, THREAD_LATENCY_QOS_POLICY,
                    reinterpret_cast<thread_policy_t>(&policy),
                    THREAD_LATENCY_QOS_POLICY_COUNT);
  mach_port_deallocate(mach_task_self(), thread);
#endif
}

}  // namespace nanommo
