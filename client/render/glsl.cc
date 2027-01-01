#include "client/render/glsl.h"

#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

#include <raylib.h>
#include <rlgl.h>
#include "absl/base/no_destructor.h"

namespace nanommo {
namespace {

// For what raylib's batch draws, such as the picture of a render texture.
constexpr const char* kBatch = "batch.vert";

std::string ForThisGpu(std::string glsl) {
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

// Empty for a file that the client doesn't have.
std::string LastCompiled(const std::string& name) {
  const auto found = Compiled().find(name);
  if (found != Compiled().end()) {
    return found->second;
  }
  const char* embedded = EmbeddedGlsl(name);
  return embedded != nullptr ? embedded : "";
}

std::string Saved(const std::string& name) {
  std::ifstream file(Folder() + "/" + name, std::ios::binary);
  if (!file) {
    return LastCompiled(name);
  }
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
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
    std::string part = Saved(glsl.substr(name, quote - name));
    // Strip the #version line of an included complete shader.
    if (part.starts_with("#version")) {
      part.erase(0, part.find('\n'));
    }
    glsl.replace(at, end == std::string::npos ? end : end - at, part);
  }
  return glsl;
}

PendingShader HandOverGlsl(const char* vertex, const char* fragment) {
  return {ForThisGpu(
              WithIncludes(vertex != nullptr ? vertex : LastCompiled(kBatch))),
          ForThisGpu(WithIncludes(fragment))};
}

Shader LoadGlsl(const char* vertex, const char* fragment) {
  return HandOverGlsl(vertex, fragment).Wait();
}

PendingShader HandOverGlslFiles(const char* vertex, const char* fragment) {
  const std::string corners = vertex != nullptr ? vertex : kBatch;
  if (Folder().empty()) {
    return HandOverGlsl(LastCompiled(corners).c_str(),
                        LastCompiled(fragment).c_str());
  }
  // Expanded source, the fallback if a reloaded shader fails to compile.
  const std::string vs = WithIncludes(Saved(corners));
  const std::string fs = WithIncludes(Saved(fragment));
  PendingShader shader = HandOverGlsl(vs.c_str(), fs.c_str());
  if (shader.Wait().id != rlGetShaderIdDefault()) {
    Compiled()[corners] = vs;
    Compiled()[fragment] = fs;
    return shader;
  }
  std::cerr << "nanommo client: " << corners << " with " << fragment
            << " didn't compile, and the last that did stays\n";
  return HandOverGlsl(LastCompiled(corners).c_str(),
                      LastCompiled(fragment).c_str());
}

Shader LoadGlslFiles(const char* vertex, const char* fragment) {
  return HandOverGlslFiles(vertex, fragment).Wait();
}

void ReadGlslFrom(std::string folder) { Folder() = std::move(folder); }

}  // namespace nanommo
