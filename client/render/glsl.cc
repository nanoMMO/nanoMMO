#include "client/render/glsl.h"

#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include <raylib.h>
#include <rlgl.h>
#include "absl/base/no_destructor.h"

namespace nanommo {
namespace {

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

std::optional<std::string> Whole(const std::optional<std::string>& glsl) {
  return glsl ? std::optional<std::string>(WithIncludes(*glsl)) : std::nullopt;
}

}  // namespace

std::string WithIncludes(std::string glsl) {
  constexpr std::string_view kInclude = "#include \"";
  for (std::size_t at = glsl.find(kInclude); at != std::string::npos;
       at = glsl.find(kInclude, at)) {
    const std::size_t name = at + kInclude.size();
    const std::size_t quote = glsl.find('"', name);
    if (quote == std::string::npos) {
      break;
    }
    const std::size_t end = glsl.find('\n', quote);
    std::string part =
        Saved(glsl.substr(name, quote - name).c_str()).value_or("");
    // A shader that includes a whole other one has a version of its own.
    if (part.starts_with("#version")) {
      part.erase(0, part.find('\n'));
    }
    glsl.replace(at, end == std::string::npos ? end : end - at, part);
  }
  return glsl;
}

Shader LoadGlsl(const char* vertex, const char* fragment) {
  const std::optional<std::string> vs =
      ForThisGpu(vertex != nullptr ? WithIncludes(vertex).c_str() : nullptr);
  const std::optional<std::string> fs = ForThisGpu(
      fragment != nullptr ? WithIncludes(fragment).c_str() : nullptr);
  return LoadShaderFromMemory(vs ? vs->c_str() : nullptr,
                              fs ? fs->c_str() : nullptr);
}

Shader LoadGlslFiles(const char* vertex, const char* fragment) {
  if (Folder().empty()) {
    return LoadGlsl(vertex != nullptr ? EmbeddedGlsl(vertex) : nullptr,
                    fragment != nullptr ? EmbeddedGlsl(fragment) : nullptr);
  }
  // Kept whole, for a shader that stops compiling to fall back on.
  const std::optional<std::string> vs = Whole(Saved(vertex));
  const std::optional<std::string> fs = Whole(Saved(fragment));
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
