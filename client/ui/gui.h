#ifndef NANOMMO_CLIENT_UI_GUI_H_
#define NANOMMO_CLIENT_UI_GUI_H_

#include "client/platform/touch.h"

namespace nanommo {

class Gui {
 public:
  Gui();
  ~Gui();

  Gui(const Gui&) = delete;
  Gui& operator=(const Gui&) = delete;

  /// Starts the frame's interface, at the scale for the screen's height times
  /// the player's own.
  void Begin(float player_scale = 1.0f);

  /// Ends the frame's interface and draws it, or with `shown` false (photo
  /// mode) ends it without drawing, so that its keys and buttons still work
  /// while the screen shows the world alone.
  void End(bool shown = true);

 private:
  /// Hands the GUI what fingers do, before rlImGui hands it the page's first
  /// one as the mouse.
  void Touch(const Fingers& fingers);

  float applied_ = 0.0f;
  /// Whether a finger lifted last frame, which the GUI has had since.
  bool lifted_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUI_H_
