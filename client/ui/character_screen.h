#ifndef NANOMMO_CLIENT_UI_CHARACTER_SCREEN_H_
#define NANOMMO_CLIENT_UI_CHARACTER_SCREEN_H_

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "client/ui/game_menu.h"
#include "common/content/factions.h"
#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// You as others see you, with what you wear, on C.
class CharacterScreen {
 public:
  CharacterScreen(const ItemTable& items,
                  const std::map<uint32_t, factions::Faction>& factions,
                  const SkillTable& skills)
      : items_(items), factions_(factions), skills_(skills) {}

  CharacterScreen(const CharacterScreen&) = delete;
  CharacterScreen& operator=(const CharacterScreen&) = delete;

  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  /// Large is for BuildPage, at the screen's own size.
  void Render(const Renderer& renderer, bool large = false);

  /// As a tab of the game menu, with what's in the bag to wear.
  std::optional<protocol::ItemAction> BuildPage(
      const MenuPage& page, const std::vector<Figure>& figures,
      const protocol::World& world, const protocol::Inventory& bag);

  std::optional<protocol::ItemAction> Build(const std::vector<Figure>& figures,
                                            const protocol::World& world,
                                            const protocol::Inventory& bag);

 private:
  static constexpr int kPreviewWidth = 360;
  static constexpr int kPreviewHeight = 472;

  const ItemTable& items_;
  const std::map<uint32_t, factions::Faction>& factions_;
  const SkillTable& skills_;
  bool visible_ = false;
  void DrawNumbers(const MenuPage& page, const Figure& you,
                   const protocol::World& world,
                   const protocol::Inventory& bag) const;
  void DrawWorth(const MenuPage& page, const Figure& you,
                 const protocol::Inventory& bag) const;
  std::optional<protocol::ItemAction> BuildGear(
      const MenuPage& page, const protocol::Inventory& bag) const;

  Offscreen preview_{kPreviewWidth, kPreviewHeight};
  std::optional<Offscreen> large_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHARACTER_SCREEN_H_
