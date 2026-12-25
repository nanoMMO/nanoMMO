#ifndef NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
#define NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_

#include <cstdint>
#include <set>
#include <vector>

#include "client/ui/game_menu.h"
#include "client/ui/hotbar.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

class SkillsWindow {
 public:
  void Learned(const std::vector<uint32_t>& fresh) {
    fresh_.insert(fresh.begin(), fresh.end());
  }

  /// A number key puts the selected skill into that slot. True if the player
  /// asks to design a skill.
  bool BuildPage(const MenuPage& page, Hotbar& hotbar,
                 const protocol::World& world);

 private:
  /// Returns the lower end of what it draws.
  float BuildFront(const MenuPage& page, Hotbar& hotbar);

  std::set<uint32_t> fresh_;
  uint32_t front_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
