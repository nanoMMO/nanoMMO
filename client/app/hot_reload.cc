#include "client/app/hot_reload.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/render/glsl.h"
#include "common/content/content.h"

namespace nanommo {
namespace {

constexpr const char* kShaders = "/../client/shaders";

}  // namespace

HotReload::HotReload(std::string folder)
    : folder_(std::move(folder)),
      watch_(folder_),
      shader_watch_(folder_ + kShaders, {".vert", ".frag", ".glsl"}) {
  ReadGlslFrom(folder_ + kShaders);
}

std::optional<Reloaded> HotReload::Poll(float seconds) {
  std::vector<std::string> saved = watch_.Saved(seconds);
  if (saved.empty()) {
    return std::nullopt;
  }
  return Reloaded{.content = ReadContent(folder_), .saved = std::move(saved)};
}

bool HotReload::ShadersSaved(float seconds) {
  return !shader_watch_.Saved(seconds).empty();
}

}  // namespace nanommo
