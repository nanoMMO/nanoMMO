#include "client/render/dry_run.h"

#include <initializer_list>

#include <raylib.h>
#include <rlgl.h>

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
#include <GLES3/gl3.h>
#else
// OpenGL's functions as raylib loads them with the window.
#include "external/glad.h"
#endif

#include "client/render/targets.h"

namespace nanommo {

DryRun::DryRun() : target_(LoadFrame(4, 4, FrameDepth::kTexture)) {
  BeginTextureMode(target_);
}

DryRun::~DryRun() {
  EndTextureMode();
  UnloadRenderTexture(target_);
  // A browser would collect the calls for a while.
  glFlush();
}

void DryRun::Draw(std::initializer_list<const Program*> programs) {
  // The first use of one waits for the compiler, and would wait for the draws
  // before it too.
  for (const Program* program : programs) {
    program->shader();
  }
  rlDrawRenderBatchActive();
  // Attributes without an array are the same for all three corners.
  const unsigned int corners = rlLoadVertexArray();
  rlEnableVertexArray(corners);
  for (const Program* program : programs) {
    rlEnableShader(program->shader().id);
    rlDrawVertexArray(0, 3);
  }
  rlDisableShader();
  rlDisableVertexArray();
  rlUnloadVertexArray(corners);
}

}  // namespace nanommo
