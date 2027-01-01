#ifndef NANOMMO_CLIENT_RENDER_PENDING_SHADER_H_
#define NANOMMO_CLIENT_RENDER_PENDING_SHADER_H_

#include <array>
#include <string>

#include <raylib.h>

namespace nanommo {

/// A shader that the driver has to compile.
///
/// Browsers, and drivers such as that of NVIDIA, compile on other threads until
/// they are asked for a result, which waits. LoadShaderFromMemory() asks at
/// once. Shaders that are handed over together compile side by side.
class PendingShader {
 public:
  /// Takes GLSL for this GPU, as of LoadGlsl().
  PendingShader(const std::string& vertex, const std::string& fragment);
  /// One that is compiled.
  explicit PendingShader(Shader compiled) : shader_(compiled) {}

  PendingShader(PendingShader&&) = default;
  PendingShader& operator=(PendingShader&&) = default;
  PendingShader(const PendingShader&) = delete;
  PendingShader& operator=(const PendingShader&) = delete;

  /// Waits for the compiler at the first call. Logs the errors of a shader that
  /// doesn't compile, and gives raylib's default shader for it.
  const Shader& Wait();

 private:
  /// Without `locs` until Wait().
  Shader shader_;
  /// The vertex and the fragment shader, which go once the program is linked.
  std::array<unsigned int, 2> parts_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PENDING_SHADER_H_
