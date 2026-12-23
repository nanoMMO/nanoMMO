#ifndef NANOMMO_SERVER_NET_THREADS_H_
#define NANOMMO_SERVER_NET_THREADS_H_

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#endif

#include <string>
#include <string_view>

namespace nanommo {

/// Shown by gdb, top -H and perf. Linux allows up to 15 characters.
inline void NameThisThread(const char* name) {
#if defined(_WIN32)
  // Windows takes UTF-16. The names are ASCII, so widening is enough.
  const std::string_view ascii(name);
  const std::wstring wide(ascii.begin(), ascii.end());
  SetThreadDescription(GetCurrentThread(), wide.c_str());
#elif defined(__APPLE__)
  // macOS can name the calling thread alone.
  pthread_setname_np(name);
#else
  pthread_setname_np(pthread_self(), name);
#endif
}

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_THREADS_H_
