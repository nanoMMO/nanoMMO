#include "client/render/glsl.h"

#include <raylib.h>
#include <rlgl.h>

#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include "absl/base/no_destructor.h"

namespace nanommo {
namespace {

// The source as the GPU takes it: on a computer, as it is.
std::optional<std::string> ForThisGpu(const char* source) {
  if (source == nullptr) {
    return std::nullopt;
  }
  std::string glsl(source);
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
  constexpr std::string_view kDesktop = "#version 330";
  if (glsl.starts_with(kDesktop)) {
    glsl.replace(0, kDesktop.size(),
                 "#version 300 es\n"
                 "precision highp float;\n"
                 "precision highp int;");
  }
#endif
  return glsl;
}

std::string& Folder() {
  static absl::NoDestructor<std::string> folder;
  return *folder;
}

std::map<std::string, std::string>& Compiled() {
  static absl::NoDestructor<std::map<std::string, std::string>> compiled;
  return *compiled;
}

const char* LastCompiled(const char* name) {
  if (name == nullptr) {
    return nullptr;
  }
  const auto found = Compiled().find(name);
  return found != Compiled().end() ? found->second.c_str() : EmbeddedGlsl(name);
}

std::optional<std::string> Saved(const char* name) {
  if (name == nullptr) {
    return std::nullopt;
  }
  std::ifstream file(Folder() + "/" + name, std::ios::binary);
  if (!file) {
    const char* before = LastCompiled(name);
    return before != nullptr ? std::optional<std::string>(before)
                             : std::nullopt;
  }
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

}  // namespace

Shader LoadGlsl(const char* vertex, const char* fragment) {
  const std::optional<std::string> vs = ForThisGpu(vertex);
  const std::optional<std::string> fs = ForThisGpu(fragment);
  return LoadShaderFromMemory(vs ? vs->c_str() : nullptr,
                              fs ? fs->c_str() : nullptr);
}

Shader LoadGlslFiles(const char* vertex, const char* fragment) {
  if (Folder().empty()) {
    return LoadGlsl(vertex != nullptr ? EmbeddedGlsl(vertex) : nullptr,
                    fragment != nullptr ? EmbeddedGlsl(fragment) : nullptr);
  }
  const std::optional<std::string> vs = Saved(vertex);
  const std::optional<std::string> fs = Saved(fragment);
  const Shader shader =
      LoadGlsl(vs ? vs->c_str() : nullptr, fs ? fs->c_str() : nullptr);
  if (shader.id != 0 && shader.id != rlGetShaderIdDefault()) {
    if (vs) {
      Compiled()[vertex] = *vs;
    }
    if (fs) {
      Compiled()[fragment] = *fs;
    }
    return shader;
  }
  UnloadShader(shader);
  std::cerr << "nanommo client: "
            << (vertex != nullptr ? vertex : "raylib's vertex shader")
            << " with "
            << (fragment != nullptr ? fragment : "raylib's fragment shader")
            << " didn't compile, and the last that did stays\n";
  return LoadGlsl(LastCompiled(vertex), LastCompiled(fragment));
}

void ReadGlslFrom(std::string folder) { Folder() = std::move(folder); }

}  // namespace nanommo
