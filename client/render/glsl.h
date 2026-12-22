#ifndef NANOMMO_CLIENT_RENDER_GLSL_H_
#define NANOMMO_CLIENT_RENDER_GLSL_H_

#include <string>
#include <string_view>

#include <raylib.h>

namespace nanommo {

/// From GLSL 3.30, with a GLSL ES 3.00 head in a browser or on Android.
Shader LoadGlsl(const char* vertex, const char* fragment);

const char* EmbeddedGlsl(std::string_view name);

/// With each file it asks for by #include "name" in that line's place.
std::string WithIncludes(std::string glsl);

Shader LoadGlslFiles(const char* vertex, const char* fragment);

void ReadGlslFrom(std::string folder);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLSL_H_
