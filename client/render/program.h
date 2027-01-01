#ifndef NANOMMO_CLIENT_RENDER_PROGRAM_H_
#define NANOMMO_CLIENT_RENDER_PROGRAM_H_

#include <map>
#include <string>
#include <utility>

#include "client/render/uniforms.h"

namespace nanommo {

/// Compiled shaders that the next land can use, since compiling those of a land
/// takes longer than most of its other parts in a browser.
class ProgramPool {
 public:
  ProgramPool() = default;
  ~ProgramPool();

  ProgramPool(const ProgramPool&) = delete;
  ProgramPool& operator=(const ProgramPool&) = delete;

  /// One that waits here, or a new one. Its uniforms are 0 either way.
  Uniforms Take(const std::string& vertex, const std::string& fragment);
  void Give(const std::string& vertex, const std::string& fragment,
            Uniforms program);
  /// Unloads those that wait, for --watch.
  void Clear();

 private:
  /// By their two files.
  std::multimap<std::pair<std::string, std::string>, Uniforms> waiting_;
};

/// A shader from two files of client/shaders/, with its uniforms. Unloads it at
/// its end, or leaves it to its pool.
class Program : public Uniforms {
 public:
  /// nullptr stands for the one from raylib.
  Program(const char* vertex, const char* fragment);
  /// The pool has to outlive it. Needs both files.
  Program(ProgramPool& pool, const char* vertex, const char* fragment);
  ~Program();

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  /// Compiles the files again, for --watch. Its uniforms start at 0.
  void Reload();

 private:
  ProgramPool* pool_ = nullptr;
  const char* vertex_;
  const char* fragment_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PROGRAM_H_
