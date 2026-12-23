#ifndef NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_

namespace nanommo {

/// Redirects std::cout and std::cerr to logcat, tag "nanommo".
void LogToLogcat();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_LOG_H_
