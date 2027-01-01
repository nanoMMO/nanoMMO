#ifndef NANOMMO_CLIENT_RENDER_GLSL_H_
#define NANOMMO_CLIENT_RENDER_GLSL_H_

#include <string>
#include <string_view>

#include <raylib.h>

#include "client/render/pending_shader.h"

namespace nanommo {

/// Takes GLSL 3.30. Converts it to GLSL ES 3.00 for WebGL and Android.
/// batch.vert stands in for a vertex shader of nullptr.
PendingShader HandOverGlsl(const char* vertex, const char* fragment);
Shader LoadGlsl(const char* vertex, const char* fragment);

const char* EmbeddedGlsl(std::string_view name);

/// Replaces #include "name" lines with the contents of the files.
std::string WithIncludes(std::string glsl);

/// Takes the names of two files of client/shaders/. Waits for the compiler with
/// ReadGlslFrom(), to take the last text that compiled for a broken file.
PendingShader HandOverGlslFiles(const char* vertex, const char* fragment);
Shader LoadGlslFiles(const char* vertex, const char* fragment);

void ReadGlslFrom(std::string folder);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLSL_H_
