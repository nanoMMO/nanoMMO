#ifndef NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_

namespace nanommo {

/// std::cout and std::cerr go to Android's log, under the tag nanommo.
void LogToLogcat();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
