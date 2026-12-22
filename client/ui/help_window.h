#ifndef NANOMMO_CLIENT_UI_HELP_WINDOW_H_
#define NANOMMO_CLIENT_UI_HELP_WINDOW_H_

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "client/i18n/translations.h"

namespace nanommo {

enum class HelpPage : uint8_t {
  kMoving,
  kFighting,
  kItems,
  kQuests,
  kGuilds,
  kChat
};

/// By HelpPage, to translate.
inline constexpr std::array<const char*, 6> kHelpPages = {
    N_("Moving"), N_("Fighting"),         N_("Items"),
    N_("Quests"), N_("Guilds and duels"), N_("Chat")};

/// In the player's language, for the keys or for a touch screen.
std::vector<std::string> HelpLines(HelpPage page);

/// How to play, a page for each part of the game, on H.
class HelpWindow {
 public:
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  void Build();

 private:
  bool visible_ = false;
  HelpPage page_ = HelpPage::kMoving;
  bool keys_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HELP_WINDOW_H_
