#ifndef NANOMMO_CLIENT_RENDER_GLSL_H_
#define NANOMMO_CLIENT_RENDER_GLSL_H_

#include <raylib.h>

#include <string>
#include <string_view>

namespace nanommo {

/// A shader from our GLSL 3.30 sources, which a browser or Android build heads
/// with the GLSL ES 3.00 version line and float and int precisions. A null
/// source is raylib's own, as with LoadShaderFromMemory.
Shader LoadGlsl(const char* vertex, const char* fragment);

const char* EmbeddedGlsl(std::string_view name);

Shader LoadGlslFiles(const char* vertex, const char* fragment);

void ReadGlslFrom(std::string folder);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLSL_H_
