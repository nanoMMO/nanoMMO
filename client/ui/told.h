#ifndef NANOMMO_CLIENT_UI_TOLD_H_
#define NANOMMO_CLIENT_UI_TOLD_H_

#include <cstdint>
#include <set>
#include <string>

#include <imgui.h>

namespace nanommo {

/// What the interface of a frame has for the player's voice.
struct Told {
  /// ImGuiID of the control with the focus, 0 without one.
  uint32_t control = 0;
  /// The words in the outline and the tooltip, separated by commas.
  std::string focus;
  /// Title of the window or the page with the focus.
  std::string window;
  /// What an NPC says, or the text of a quest.
  std::string talk;
  /// The key prompt, as "F, Talk to Storyteller".
  std::string hint;
};

/// Collects the words of a frame while they're drawn.
///
/// ```
///   Control(), TextBox()  --TellControl()--> outline of the focus
///   Write(), Say(), ...   --TellWords()----> kept if inside of it
///   icons, notes          --TellAbout()----> kept if the item has the focus
///                                                 |
///   App::ReadAloud()  <-------TakeTold()----------+
/// ```
///
/// A label may be drawn before the control, hence the words of a frame are
/// compared with the outline of the frame before.
class Telling {
 public:
  void Control(uint32_t id, ImVec2 min, ImVec2 max);
  /// Ignores words that the control has already, such as the title of a
  /// tooltip.
  void Words(const std::string& words);
  bool Inside(ImVec2 at) const;
  bool on() const { return last_.id != 0; }

  Told& told() { return told_; }

  /// `focus` is empty for a frame in which the focus or the outline moved.
  Told Take();

 private:
  struct Outline {
    uint32_t id = 0;
    ImVec2 min;
    ImVec2 max;
  };

  Outline last_;
  Outline now_;
  std::set<std::string> known_;
  Told told_;
};

/// The last item of ImGui, if the keyboard has moved the focus there.
void TellControl();

void TellWords(ImVec2 at, const std::string& words);

/// Words for the last item that lie outside the outline, or for the icon.
void TellAbout(const std::string& words);

/// Of the current window, if it has the focus or if none has.
void TellWindow(const std::string& title);
void TellTalk(const std::string& words);
void TellHint(std::string words);

Told TakeTold();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TOLD_H_
