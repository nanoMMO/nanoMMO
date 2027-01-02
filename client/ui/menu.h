#ifndef NANOMMO_CLIENT_UI_MENU_H_
#define NANOMMO_CLIENT_UI_MENU_H_

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "client/i18n/translations.h"
#include "client/platform/key_table.h"
#include "client/platform/touch.h"
#include "client/ui/game_menu.h"
#include "client/ui/help.h"
#include "client/ui/keys_page.h"
#include "client/ui/settings.h"
#include "common/content/skills.pb.h"

namespace nanommo {

/// An action or a gesture, and what it does, untranslated.
struct KeyLine {
  constexpr KeyLine(Action by_key, const char* what)
      : action(by_key), does(what) {}
  constexpr KeyLine(const char* by_gesture, const char* what)
      : gesture(by_gesture), does(what) {}

  /// The key for it is the one in KeysInUse().
  std::optional<Action> action;
  /// nullptr with an action.
  const char* gesture = nullptr;
  const char* does;
};
std::span<const KeyLine> KeyLines();

class Menu {
 public:
  enum class Choice { kNothing, kLogOut, kQuit };

  /// Tab of the game menu. helps selects a help page over a settings page.
  Choice BuildTab(const MenuPage& page, Settings& settings, bool* helps,
                  bool* reset_hotbar);
  /// Graphics settings are previewed on the unblurred part of the world.
  bool wants_view() const { return page_ == Page::kGraphics; }

  void BuildTouchButtons(bool* bag, bool* menu, const Box& place);

 private:
  enum class Page { kInterface, kSound, kGraphics, kAccess, kControls };

  Page page_ = Page::kInterface;
  HelpPage help_ = HelpPage::kMoving;
  KeysPage keys_;
  // Slider value, applied on release because the UI rescales under the mouse.
  float scale_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MENU_H_
