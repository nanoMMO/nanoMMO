#include "client/render/program.h"

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <utility>

#include <raylib.h>

#include "client/render/glsl.h"

namespace nanommo {

ProgramPool::~ProgramPool() { Clear(); }

void ProgramPool::Prepare(std::span<const Files> programs) {
  std::map<Files, std::size_t> asked;
  for (const Files& files : programs) {
    if (waiting_.count(files) < ++asked[files]) {
      waiting_.emplace(files, Uniforms(HandOverGlslFiles(
                                  files.first.c_str(), files.second.c_str())));
    }
  }
}

Uniforms ProgramPool::Take(const Files& files) {
  const auto waiting = waiting_.find(files);
  if (waiting == waiting_.end()) {
    ++late_;
    return Uniforms(
        HandOverGlslFiles(files.first.c_str(), files.second.c_str()));
  }
  return std::move(waiting_.extract(waiting).mapped());
}

void ProgramPool::Give(const Files& files, Uniforms program) {
  program.Clear();
  waiting_.emplace(files, std::move(program));
}

void ProgramPool::Clear() {
  for (const auto& [files, program] : waiting_) {
    UnloadShader(program.shader());
  }
  waiting_.clear();
}

Program::Program(const char* vertex, const char* fragment)
    : Uniforms(HandOverGlslFiles(vertex, fragment)),
      vertex_(vertex),
      fragment_(fragment) {}

Program::Program(ProgramPool& pool, const char* vertex, const char* fragment)
    : Uniforms(pool.Take({vertex, fragment})),
      pool_(&pool),
      vertex_(vertex),
      fragment_(fragment) {}

Program::~Program() {
  if (pool_ != nullptr) {
    pool_->Give({vertex_, fragment_}, std::move(static_cast<Uniforms&>(*this)));
  } else {
    UnloadShader(shader());
  }
}

void Program::Reload() {
  UnloadShader(shader());
  Uniforms::operator=(Uniforms(HandOverGlslFiles(vertex_, fragment_)));
}

}  // namespace nanommo
