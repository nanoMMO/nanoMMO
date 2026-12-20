#ifndef NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_

namespace nanommo {

/// Sends what the client writes to std::cout and std::cerr to Android's log,
/// a line at a time, under the tag nanommo, as an app's standard output goes
/// nowhere. `adb logcat -s nanommo` shows the lines a terminal would.
void LogToLogcat();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
