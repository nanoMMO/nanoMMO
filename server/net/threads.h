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

/// Names the thread that calls it, which gdb's info threads, top -H and perf
/// show in place of the program's name. Linux keeps 15 characters of it.
inline void NameThisThread(const char* name) {
#if defined(_WIN32)
  // Windows takes the name in UTF-16, which an ASCII name widens to, and
  // Visual Studio's debugger shows it.
  const std::string_view ascii(name);
  const std::wstring wide(ascii.begin(), ascii.end());
  SetThreadDescription(GetCurrentThread(), wide.c_str());
#elif defined(__APPLE__)
  // macOS names only the thread that asks.
  pthread_setname_np(name);
#else
  pthread_setname_np(pthread_self(), name);
#endif
}

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_THREADS_H_
