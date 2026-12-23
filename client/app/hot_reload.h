#ifndef NANOMMO_CLIENT_APP_HOT_RELOAD_H_
#define NANOMMO_CLIENT_APP_HOT_RELOAD_H_

#include <optional>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

#include "client/platform/files.h"
#include "common/content/content.h"

namespace nanommo {

/// saved holds file names, such as "world.txtpb".
struct Reloaded {
  absl::StatusOr<Content> content;
  std::vector<std::string> saved;
};

// With --watch <folder>, polled once per frame:
//
//   <folder>/*.txtpb ---mtime---> watch_ --> Poll() --> ReadContent
//                                                          |
//                     App::Reload <-- Reloaded{content, saved}
//                       |-> LocalConnection   rebuilds the offline world
//                       |-> Renderer, Animator, Hotbar, Sounds, ...
//
//   <folder>/../client/shaders/*.{vert,frag,glsl}
//          ---mtime---> shader_watch_ --> ShadersSaved()
//                                             |
//                     Renderer::Reshade, PostProcess::Reshade

/// Watches the content and the shaders for changes on disk.
class HotReload {
 public:
  explicit HotReload(std::string folder);

  /// nullopt unless a file changed since the last poll.
  std::optional<Reloaded> Poll(float seconds);

  bool ShadersSaved(float seconds);

 private:
  std::string folder_;
  ContentWatch watch_;
  ContentWatch shader_watch_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_HOT_RELOAD_H_
