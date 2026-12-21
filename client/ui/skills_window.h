#ifndef NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
#define NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_

#include <cstdint>
#include <set>
#include <vector>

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

  void Build(Hotbar& hotbar, const protocol::World& world);

 private:
  bool visible_ = false;
  std::set<uint32_t> fresh_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SKILLS_WINDOW_H_
