#ifndef NANOMMO_CLIENT_PLATFORM_MACHINE_H_
#define NANOMMO_CLIENT_PLATFORM_MACHINE_H_

#include <string>

namespace nanommo {

/// What the client can tell about the hardware it runs on.
struct Machine {
  /// GL_RENDERER. A browser may hide it, or put its name for it.
  std::string gpu;
  /// Threads of the CPU, or 0 if unknown.
  int cores = 0;
  /// GiB. Browsers round it, and some leave it at 0 for unknown.
  float memory = 0.0f;
  bool page = false;
  bool touch = false;
  /// Pixels per point of a page, which its GPU fills on top of its other work.
  /// 1 outside a browser.
  float density = 1.0f;
};

/// Needs a window, for the name of the GPU.
Machine ThisMachine();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_MACHINE_H_
