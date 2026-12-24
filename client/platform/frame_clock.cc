#include "client/platform/frame_clock.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/thread_policy.h>
#endif

namespace nanommo {

namespace {

// Periods. A longer frame is a pause, such as a land that loads.
constexpr double kPause = 8.0;

}  // namespace

FrameClock::FrameClock(double rate) : period_(1.0 / rate), step_(period_) {
  took_.fill(period_);
}

double FrameClock::ShowAt(double ready) {
  due_ += period_;
  if (std::abs(ready - due_) > 2.0 * period_) {
    due_ = ready;
  }
  return std::max(due_, ready);
}

void FrameClock::Show(double at) {
  const double took = at - shown_;
  shown_ = at;
  if (took > kPause * period_) {
    took_.fill(period_);
    step_ = took;
    now_ = at;
    return;
  }
  took_[next_] = took;
  next_ = (next_ + 1) % took_.size();
  step_ = std::accumulate(took_.begin(), took_.end(), 0.0) / kSteps;
  now_ += step_;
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
