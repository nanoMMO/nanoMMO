#ifndef NANOMMO_CLIENT_RENDER_PROGRAM_H_
#define NANOMMO_CLIENT_RENDER_PROGRAM_H_

#include <map>
#include <span>
#include <string>
#include <utility>

#include "client/render/uniforms.h"

namespace nanommo {

/// Compiled shaders that the next land can use, since compiling those of a land
/// takes longer than most of the other parts in a browser.
class ProgramPool {
 public:
  /// The names of a vertex and a fragment shader of client/shaders/.
  using Files = std::pair<std::string, std::string>;

  ProgramPool() = default;
  ~ProgramPool();

  ProgramPool(const ProgramPool&) = delete;
  ProgramPool& operator=(const ProgramPool&) = delete;

  /// Hands those that don't wait here to the compiler, ahead of Take(). A pair
  /// that is taken twice is in it twice.
  void Prepare(std::span<const Files> programs);
  /// One that waits here, or a new one. The uniforms are 0 either way.
  Uniforms Take(const Files& files);
  void Give(const Files& files, Uniforms program);
  /// Unloads those that wait, for --watch.
  void Clear();

  /// How many Take() had to compile, as Prepare() wasn't told of them.
  int late() const { return late_; }

 private:
  std::multimap<Files, Uniforms> waiting_;
  int late_ = 0;
};

/// A shader from two files of client/shaders/, with the uniforms. Unloads it at
/// the end, or leaves it to the pool.
class Program : public Uniforms {
 public:
  /// batch.vert stands in for a vertex shader of nullptr.
  Program(const char* vertex, const char* fragment);
  /// The pool has to outlive it. Needs both files.
  Program(ProgramPool& pool, const char* vertex, const char* fragment);
  ~Program();

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  /// Compiles the files again, for --watch. The uniforms start at 0.
  void Reload();

 private:
  ProgramPool* pool_ = nullptr;
  const char* vertex_;
  const char* fragment_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PROGRAM_H_
