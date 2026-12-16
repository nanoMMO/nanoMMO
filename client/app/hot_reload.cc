#include "client/app/hot_reload.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/content/content.h"

namespace nanommo {

HotReload::HotReload(std::string folder)
    : folder_(std::move(folder)), watch_(folder_) {}

std::optional<Reloaded> HotReload::Poll(float seconds) {
  std::vector<std::string> saved = watch_.Saved(seconds);
  if (saved.empty()) {
    return std::nullopt;
  }
  return Reloaded{.content = ReadContent(folder_), .saved = std::move(saved)};
}

}  // namespace nanommo
