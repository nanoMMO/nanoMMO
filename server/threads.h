#ifndef NANOMMO_SERVER_THREADS_H_
#define NANOMMO_SERVER_THREADS_H_

#include <pthread.h>

namespace nanommo {

/// Names the thread that calls it, which gdb's info threads, top -H and perf
/// show in place of the program's name. Linux keeps 15 characters of it.
inline void NameThisThread(const char* name) {
#ifdef __APPLE__
  // macOS names only the thread that asks.
  pthread_setname_np(name);
#else
  pthread_setname_np(pthread_self(), name);
#endif
}

}  // namespace nanommo

#endif  // NANOMMO_SERVER_THREADS_H_
