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

/// Character tab with the 3D preview, stats and equipment.
class CharacterScreen {
 public:
  CharacterScreen(const ItemTable& items,
                  const std::map<uint32_t, factions::Faction>& factions,
                  const SkillTable& skills)
      : items_(items), factions_(factions), skills_(skills) {}

  CharacterScreen(const CharacterScreen&) = delete;
  CharacterScreen& operator=(const CharacterScreen&) = delete;

  /// Renders the preview for BuildPage() to a texture. Call before the frame.
  void Render(const Renderer& renderer);

  /// Equips from bag and returns the action to send.
  std::optional<protocol::ItemAction> BuildPage(
      const MenuPage& page, const std::vector<Figure>& figures,
      const protocol::World& world, const protocol::Inventory& bag);

 private:
  const ItemTable& items_;
  const std::map<uint32_t, factions::Faction>& factions_;
  const SkillTable& skills_;
  void DrawNumbers(const MenuPage& page, const Figure& you,
                   const protocol::World& world,
                   const protocol::Inventory& bag) const;
  void DrawWorth(const MenuPage& page, const Figure& you,
                 const protocol::Inventory& bag) const;
  std::optional<protocol::ItemAction> BuildGear(
      const MenuPage& page, const protocol::Inventory& bag) const;

  std::optional<Offscreen> preview_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHARACTER_SCREEN_H_
