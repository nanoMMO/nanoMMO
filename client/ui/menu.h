#ifndef NANOMMO_CLIENT_UI_MENU_H_
#define NANOMMO_CLIENT_UI_MENU_H_

#include <cstdint>
#include <map>
#include <optional>
#include <utility>

#include "client/platform/touch.h"
#include "client/ui/settings.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// The keys, and what each does, as a table, for the settings' keys and the
/// help.
void BuildKeys();

/// Whether each of the windows the menu and its buttons open is open.
struct OpenWindows {
  bool* character = nullptr;
  bool* bag = nullptr;
  bool* quests = nullptr;
  bool* guild = nullptr;
  bool* crafting = nullptr;
  bool* skills = nullptr;
  bool* map = nullptr;
  bool* help = nullptr;
};

/// The game menu, which Escape opens over the world when no other window is
/// open, and the settings it leads to, which O opens too. The sky is the
/// server's, and the player may turn the weather or the day and night off.
class Menu {
 public:
  bool open() const { return open_; }
  void Toggle() { open_ = !open_; }
  void Close() { open_ = false; }

  bool settings_open() const { return settings_; }
  void OpenSettings() { settings_ = true; }
  void CloseSettings() { settings_ = false; }

  enum class Choice { kNothing, kLogOut, kQuit };

  /// Returns what the player picked, to log out or quit, if either. The
  /// settings window edits settings, reset_hotbar asks for the hotbar's default
  /// order, and on touch, without keys, the menu lists the windows too.
  /// Emotes are in the skills window, with the skills.
  Choice Build(Settings& settings, bool* reset_hotbar,
               const OpenWindows& windows);

  /// The row of buttons in the bottom right, for the windows the keys
  /// open, with their keys in their tooltips, and this menu's. On a touch
  /// screen there are two, for the bag and this menu, which lists the rest.
  void BuildButtons(const OpenWindows& windows, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kKeys };

  void BuildSettings(Settings& settings, bool* reset_hotbar);

  bool open_ = false;
  bool settings_ = false;
  Page page_ = Page::kInterface;
  // The interface's scale while its slider's held, which takes effect once
  // it's let go, as the slider itself would grow and shrink under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
