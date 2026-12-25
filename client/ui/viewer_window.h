#ifndef NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_
#define NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_

#include <array>

#include "client/net/viewer.h"
#include "common/content/monsters.pb.h"

namespace nanommo {

/// The list of creatures of --view, with the motions of the one picked.
class ViewerWindow {
 public:
  void Build(Viewer& viewer);

 private:
  void BuildKinds(Viewer& viewer);
  static void BuildMotions(Viewer& viewer, const monsters::Kind& kind);
  static void BuildPlaying(Viewer& viewer);

  std::array<char, 33> search_{};
  /// Height of what is under the list, in the last frame.
  float foot_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_
