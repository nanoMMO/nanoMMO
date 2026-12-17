#ifndef NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
#define NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_

#include <cstdint>
#include <set>
#include <vector>

#include "client/ui/hotbar.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The skills the player has learnt, from trainers or of their own design, in
/// a window P toggles, from which they're dragged onto the hotbar, or put on
/// its first empty slot with a double click, or a tap. It opens on its own as
/// one is learnt, with the new ones marked until it's closed.
class SkillsWindow {
 public:
  bool visible() const { return visible_; }
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  /// Opens the window with the skills marked as new.
  void Open(const std::vector<uint32_t>& fresh);

  /// Draws the window, while it's open, with what the world says the player
  /// knows, and puts a skill on the bar when the player asks.
  void Build(Hotbar& hotbar, const protocol::World& world);

 private:
  bool visible_ = false;
  std::set<uint32_t> fresh_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
