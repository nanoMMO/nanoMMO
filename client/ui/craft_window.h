#ifndef NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_
#define NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_

#include <cstdint>
#include <optional>
#include <utility>

#include "client/ui/game_menu.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// In the bag alone, since a recipe can't take what's worn.
uint32_t HowMany(const protocol::Inventory& bag, uint32_t item);

/// The server also checks for room, and for what's offered in a trade.
bool CanMake(const recipes::Recipe& recipe, const protocol::Inventory& bag,
             int level);

/// From 0 to 1, with done in milliseconds.
float MadeShare(const recipes::Recipe& recipe, uint32_t done);

/// The recipes, on K, with a bar over the hotbar while something's made.
class CraftWindow {
 public:
  explicit CraftWindow(const Content& content) : content_(content) {}

  bool visible() const { return visible_; }
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  std::optional<protocol::CraftAction> Build(const protocol::Inventory& bag,
                                             const protocol::Quests& yours,
                                             const protocol::Crafting& making);

  /// As a tab of the game menu.
  std::optional<protocol::CraftAction> BuildPage(
      const MenuPage& page, const protocol::Inventory& bag,
      const protocol::Quests& yours, const protocol::Crafting& making);

 private:
  std::optional<protocol::CraftAction> BuildPicked(
      const MenuPage& page, const protocol::Inventory& bag,
      const protocol::Quests& yours, const protocol::Crafting& making) const;
  void DrawProgress(const protocol::Crafting& making) const;

  const Content& content_;
  bool visible_ = false;
  uint32_t picked_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CRAFT_WINDOW_H_
