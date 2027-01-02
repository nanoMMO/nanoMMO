#ifndef NANOMMO_CLIENT_UI_CINEMA_SCREEN_H_
#define NANOMMO_CLIENT_UI_CINEMA_SCREEN_H_

#include <string>
#include <string_view>

#include <imgui.h>

#include "client/cinematics/reel.h"

namespace nanommo {

/// The start of a UTF-8 text with this many letters.
std::string_view Letters(std::string_view text, int count);

/// What a cinematic draws over the picture, and the controls.
///
/// ```
///   +-----------------------------------------------+
///   | bar                       Enter Next  Esc Skip |
///   +-----------------------------------------------+
///   |                   picture                     |
///   |        SPEAKER                                |
///   |        The words, letter by letter            |
///   +-----------------------------------------------+
///   | bar                                           |
///   +-----------------------------------------------+
/// ```
class CinemaScreen {
 public:
  enum class Choice { kNothing, kNext, kSkip };

  /// Height of a bar, as a share of the screen.
  static constexpr float kBar = 0.095f;

  /// Seconds after which the keys are faint, until the pointer moves.
  static constexpr float kFaint = 4.0f;

  /// Draws over the picture and the windows, and takes the pointer while the
  /// cinematic plays. Returns what the player clicked or tapped.
  Choice Build(const Reel& reel, float seconds, bool touch);

  /// Draws under the windows and leaves the pointer to them. For --view.
  static void DrawUnder(const Reel& reel);

 private:
  Choice BuildControls(float shown, bool touch);

  /// Seconds since the pointer moved.
  float still_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CINEMA_SCREEN_H_
