#ifndef NANOMMO_CLIENT_UI_HELP_H_
#define NANOMMO_CLIENT_UI_HELP_H_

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

/// Indexed by HelpPage. Translated when shown.
inline constexpr std::array<const char*, 6> kHelpPages = {
    N_("Moving"), N_("Fighting"),         N_("Items"),
    N_("Quests"), N_("Guilds and duels"), N_("Chat")};

/// Translated lines for keyboard or touch controls.
std::vector<std::string> HelpLines(HelpPage page);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HELP_H_
