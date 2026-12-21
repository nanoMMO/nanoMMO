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

/// The keys as a table, for the settings and the help.
void BuildKeys();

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

/// The game menu, on Escape while no other window is open, and the settings.
class Menu {
 public:
  bool open() const { return open_; }
  void Toggle() { open_ = !open_; }
  void Close() { open_ = false; }

  bool settings_open() const { return settings_; }
  void OpenSettings() { settings_ = true; }
  void CloseSettings() { settings_ = false; }

  enum class Choice { kNothing, kLogOut, kQuit };

  Choice Build(Settings& settings, bool* reset_hotbar,
               const OpenWindows& windows);

  void BuildButtons(const OpenWindows& windows, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kKeys };

  void BuildSettings(Settings& settings, bool* reset_hotbar);

  bool open_ = false;
  bool settings_ = false;
  Page page_ = Page::kInterface;
  // Waits for the slider to be let go, as it would grow under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
