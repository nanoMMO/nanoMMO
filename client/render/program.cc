#include "client/render/program.h"

#include <string>
#include <utility>

#include <raylib.h>

#include "client/render/glsl.h"

namespace nanommo {

ProgramPool::~ProgramPool() { Clear(); }

Uniforms ProgramPool::Take(const std::string& vertex,
                           const std::string& fragment) {
  const auto waiting = waiting_.find({vertex, fragment});
  if (waiting == waiting_.end()) {
    return Uniforms(LoadGlslFiles(vertex.c_str(), fragment.c_str()));
  }
  return std::move(waiting_.extract(waiting).mapped());
}

void ProgramPool::Give(const std::string& vertex, const std::string& fragment,
                       Uniforms program) {
  program.Clear();
  waiting_.emplace(std::pair(vertex, fragment), std::move(program));
}

void ProgramPool::Clear() {
  for (const auto& [files, program] : waiting_) {
    UnloadShader(program.shader());
  }
  waiting_.clear();
}

Program::Program(const char* vertex, const char* fragment)
    : Uniforms(LoadGlslFiles(vertex, fragment)),
      vertex_(vertex),
      fragment_(fragment) {}

Program::Program(ProgramPool& pool, const char* vertex, const char* fragment)
    : Uniforms(pool.Take(vertex, fragment)),
      pool_(&pool),
      vertex_(vertex),
      fragment_(fragment) {}

Program::~Program() {
  if (pool_ != nullptr) {
    pool_->Give(vertex_, fragment_, std::move(static_cast<Uniforms&>(*this)));
  } else {
    UnloadShader(shader());
  }
}

void Program::Reload() {
  UnloadShader(shader());
  Uniforms::operator=(Uniforms(LoadGlslFiles(vertex_, fragment_)));
}

}  // namespace nanommo
