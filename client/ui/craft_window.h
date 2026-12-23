#ifndef NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_
#define NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_

#include <cstdint>
#include <optional>
#include <utility>

#include "client/ui/game_menu.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Counts the bag alone, since crafting can't use equipped items.
uint32_t HowMany(const protocol::Inventory& bag, uint32_t item);

/// Client-side check of level and materials. The server also checks for free
/// slots and offered items.
bool CanMake(const recipes::Recipe& recipe, const protocol::Inventory& bag,
             int level);

/// Progress in [0, 1]. done in milliseconds.
float MadeShare(const recipes::Recipe& recipe, uint32_t done);

/// The crafting tab, and a progress bar above the hotbar.
class CraftWindow {
 public:
  explicit CraftWindow(const Content& content) : content_(content) {}

  void DrawProgress(const protocol::Crafting& making) const;

  /// Tab of the game menu.
  std::optional<protocol::CraftAction> BuildPage(
      const MenuPage& page, const protocol::Inventory& bag,
      const protocol::Quests& yours, const protocol::Crafting& making);

 private:
  std::optional<protocol::CraftAction> BuildPicked(
      const MenuPage& page, const protocol::Inventory& bag,
      const protocol::Quests& yours, const protocol::Crafting& making) const;

  const Content& content_;
  uint32_t picked_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_
