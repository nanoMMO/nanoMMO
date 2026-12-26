#ifndef NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_
#define NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_

#include <array>

#include "client/net/viewer.h"
#include "common/content/monsters.pb.h"

namespace nanommo {

/// The lists of what --view shows, with the motions of the one picked.
class ViewerWindow {
 public:
  void Build(Viewer& viewer);

  /// Whether the plants on the ground are drawn, which hide the feet of a
  /// creature. The lands have them.
  bool grass() const { return grass_ || page_ == Page::kLand; }

 private:
  enum class Page { kCreatures, kItems, kSkills, kEmotes, kLand };

  void BuildPages();
  void BuildList(Viewer& viewer);
  void BuildKinds(Viewer& viewer) const;
  void BuildItems(Viewer& viewer) const;
  void BuildSkills(Viewer& viewer) const;
  void BuildEmotes(Viewer& viewer) const;
  void BuildLand(Viewer& viewer) const;
  /// Whether the search leaves it in the list.
  bool Listed(const char* name) const;

  static void BuildCreature(Viewer& viewer, const monsters::Kind& kind);
  static void BuildMotions(Viewer& viewer);
  void BuildPlaying(Viewer& viewer);

  Page page_ = Page::kCreatures;
  bool grass_ = false;
  std::array<char, 33> search_{};
  /// Height of what is under the list, in the last frame.
  float foot_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_VIEWER_WINDOW_H_
