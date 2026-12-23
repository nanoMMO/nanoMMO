#ifndef NANOMMO_CLIENT_RENDER_GLSL_H_
#define NANOMMO_CLIENT_RENDER_GLSL_H_

#include <string>
#include <string_view>

#include <raylib.h>

namespace nanommo {

/// Takes GLSL 3.30. Converts it to GLSL ES 3.00 for WebGL and Android.
Shader LoadGlsl(const char* vertex, const char* fragment);

const char* EmbeddedGlsl(std::string_view name);

/// Replaces #include "name" lines with the contents of the files.
std::string WithIncludes(std::string glsl);

Shader LoadGlslFiles(const char* vertex, const char* fragment);

void ReadGlslFrom(std::string folder);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLSL_H_
