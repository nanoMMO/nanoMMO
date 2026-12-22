#ifndef NANOMMO_CLIENT_UI_MENU_H_
#define NANOMMO_CLIENT_UI_MENU_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>

#include "client/i18n/translations.h"
#include "client/platform/touch.h"
#include "client/ui/game_menu.h"
#include "client/ui/help_window.h"
#include "client/ui/settings.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// A key and what it does, or on a touch screen a touch, both to translate.
using KeyLine = std::pair<const char*, const char*>;
std::span<const KeyLine> KeyLines();

/// The keys as a table, for the settings and the help.
void BuildKeys();

/// In the order they're offered.
inline constexpr std::array<std::pair<UiLook, const char*>, 3> kLooks = {{
    {UiLook::kModern, N_("Modern")},
    {UiLook::kWineAndGold, N_("Wine and gold")},
    {UiLook::kWoodcut, N_("Woodcut")},
}};

/// By GrassDetail.
inline constexpr std::array<const char*, 4> kGrass = {N_("Off"), N_("Low"),
                                                      N_("Medium"), N_("High")};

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

  /// As a tab of the game menu, with the help and the way out.
  Choice BuildTab(const MenuPage& page, Settings& settings, bool* reset_hotbar);
  /// What the tab shows, the settings or the help.
  bool helps() const { return helps_; }
  void set_helps(bool helps) { helps_ = helps; }
  /// The world shows clear beside the settings that change it.
  bool wants_view() const { return !helps_ && page_ == Page::kGraphics; }

  void BuildButtons(const OpenWindows& windows, const Box& place);
  /// The modern look has these two, on a phone alone.
  void BuildTouchButtons(bool* bag, bool* menu, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kKeys };

  void BuildSettings(Settings& settings, bool* reset_hotbar);

  bool open_ = false;
  bool settings_ = false;
  Page page_ = Page::kInterface;
  HelpPage help_ = HelpPage::kMoving;
  bool helps_ = false;
  // Waits for the slider to be let go, as it would grow under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
