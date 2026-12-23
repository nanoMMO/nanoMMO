#ifndef NANOMMO_CLIENT_UI_MENU_H_
#define NANOMMO_CLIENT_UI_MENU_H_

#include <array>
#include <cstdint>
#include <span>
#include <utility>

#include "client/i18n/translations.h"
#include "client/platform/touch.h"
#include "client/ui/game_menu.h"
#include "client/ui/help.h"
#include "client/ui/settings.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// A key or a gesture and its description, untranslated.
using KeyLine = std::pair<const char*, const char*>;
std::span<const KeyLine> KeyLines();

/// Indexed by GrassDetail.
inline constexpr std::array<const char*, 4> kGrass = {N_("Off"), N_("Low"),
                                                      N_("Medium"), N_("High")};

/// The settings tab, with the help, Log out and Quit.
class Menu {
 public:
  enum class Choice { kNothing, kLogOut, kQuit };

  /// Tab of the game menu. helps selects a help page over a settings page.
  Choice BuildTab(const MenuPage& page, Settings& settings, bool* helps,
                  bool* reset_hotbar);
  /// Graphics settings are previewed on the unblurred part of the world.
  bool wants_view() const { return page_ == Page::kGraphics; }

  /// Buttons for the bag and the menu on a phone.
  void BuildTouchButtons(bool* bag, bool* menu, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kKeys };

  Page page_ = Page::kInterface;
  HelpPage help_ = HelpPage::kMoving;
  // Slider value, applied on release because the UI rescales under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
