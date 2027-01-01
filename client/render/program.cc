#include "client/render/program.h"

#include <raylib.h>

#include "client/render/glsl.h"

namespace nanommo {

Program::Program(const char* vertex, const char* fragment)
    : Uniforms(LoadGlslFiles(vertex, fragment)),
      vertex_(vertex),
      fragment_(fragment) {}

Program::~Program() { UnloadShader(shader()); }

void Program::Reload() {
  UnloadShader(shader());
  Uniforms::operator=(Uniforms(LoadGlslFiles(vertex_, fragment_)));
}

}  // namespace nanommo
