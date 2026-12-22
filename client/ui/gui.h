#ifndef NANOMMO_CLIENT_UI_GUI_H_
#define NANOMMO_CLIENT_UI_GUI_H_

#include <optional>

#include "client/platform/touch.h"
#include "client/ui/gui_renderer.h"
#include "client/ui/looks/look.h"

namespace nanommo {

class Gui {
 public:
  Gui();
  ~Gui();

  Gui(const Gui&) = delete;
  Gui& operator=(const Gui&) = delete;

  void Begin(float player_scale = 1.0f, UiLook look = UiLook::kWineAndGold);

  /// With shown false, as in photo mode, the keys and buttons still work.
  void End(bool shown = true);

 private:
  /// Call it before rlImGui hands over the page's first finger as the mouse.
  void Touch(const Fingers& fingers);

  std::optional<GuiRenderer> renderer_;
  float applied_ = 0.0f;
  bool lifted_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUI_H_
