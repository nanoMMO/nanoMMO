#ifndef NANOMMO_CLIENT_RENDER_PROGRAM_H_
#define NANOMMO_CLIENT_RENDER_PROGRAM_H_

#include "client/render/uniforms.h"

namespace nanommo {

/// A shader from two files of client/shaders/, with its uniforms. Unloads it at
/// its end.
class Program : public Uniforms {
 public:
  /// nullptr stands for raylib's own.
  Program(const char* vertex, const char* fragment);
  ~Program();

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  /// Compiles the files again, for --watch. Its uniforms start at 0.
  void Reload();

 private:
  const char* vertex_;
  const char* fragment_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PROGRAM_H_
