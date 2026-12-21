#ifndef NANOMMO_COMMON_PROTOCOL_CLOCK_H_
#define NANOMMO_COMMON_PROTOCOL_CLOCK_H_

#include <chrono>
#include <cstdint>

namespace nanommo {

/// The system clock, not the steady one, since clients compare it with theirs.
inline int64_t NowMicros() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_CLOCK_H_
