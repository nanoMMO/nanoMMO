#ifndef NANOMMO_CLIENT_APP_HOT_RELOAD_H_
#define NANOMMO_CLIENT_APP_HOT_RELOAD_H_

#include <optional>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

#include "client/platform/files.h"
#include "common/content/content.h"

namespace nanommo {

/// The content folder read again after one of its files was saved, with the
/// names of the files saved, such as world.txtpb.
struct Reloaded {
  absl::StatusOr<Content> content;
  std::vector<std::string> saved;
};

/// The content folder that --watch names, read again once a file in it is
/// saved, which lets the game change while it runs.
class HotReload {
 public:
  explicit HotReload(std::string folder);

  /// The folder read again, once a file in it has been saved and the saving
  /// has settled, from the seconds since the last call.
  std::optional<Reloaded> Poll(float seconds);

  bool ShadersSaved(float seconds);

 private:
  std::string folder_;
  ContentWatch watch_;
  ContentWatch shader_watch_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_HOT_RELOAD_H_
