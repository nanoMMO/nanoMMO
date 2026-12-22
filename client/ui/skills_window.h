#ifndef NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
#define NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_

#include <cstdint>
#include <set>
#include <vector>

#include "client/ui/game_menu.h"
#include "client/ui/hotbar.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The skills the player has learned, on P, to drag onto the hotbar.
class SkillsWindow {
 public:
  bool visible() const { return visible_; }
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  void Open(const std::vector<uint32_t>& fresh);

  /// Marks them as new until the menu has shown them.
  void Learned(const std::vector<uint32_t>& fresh) {
    fresh_.insert(fresh.begin(), fresh.end());
  }

  void Build(Hotbar& hotbar, const protocol::World& world);

  /// As a tab of the game menu, over the hotbar they're dragged to. A number
  /// key puts the one in front on its slot.
  void BuildPage(const MenuPage& page, Hotbar& hotbar,
                 const protocol::World& world);

 private:
  bool visible_ = false;
  void BuildFront(const MenuPage& page, Hotbar& hotbar);

  std::set<uint32_t> fresh_;
  uint32_t front_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
