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

/// A key and what it does, or on a touch screen a touch, both to translate.
using KeyLine = std::pair<const char*, const char*>;
std::span<const KeyLine> KeyLines();

/// By GrassDetail.
inline constexpr std::array<const char*, 4> kGrass = {N_("Off"), N_("Low"),
                                                      N_("Medium"), N_("High")};

/// The settings, the help and the way out of the game.
class Menu {
 public:
  enum class Choice { kNothing, kLogOut, kQuit };

  /// As a tab of the game menu, whose list has the pages of the help too.
  Choice BuildTab(const MenuPage& page, Settings& settings, bool* helps,
                  bool* reset_hotbar);
  /// The world shows clear beside the settings that change it.
  bool wants_view() const { return page_ == Page::kGraphics; }

  /// A phone's, which has no keys for the bag and the menu.
  void BuildTouchButtons(bool* bag, bool* menu, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kKeys };

  Page page_ = Page::kInterface;
  HelpPage help_ = HelpPage::kMoving;
  // Waits for the slider to be let go, as it would grow under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
