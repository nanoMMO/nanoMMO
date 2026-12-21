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
#include "common/content/factions.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// You as others see you, with what you wear, on C.
class CharacterScreen {
 public:
  CharacterScreen(const ItemTable& items,
                  const std::map<uint32_t, factions::Faction>& factions)
      : items_(items), factions_(factions) {}

  CharacterScreen(const CharacterScreen&) = delete;
  CharacterScreen& operator=(const CharacterScreen&) = delete;

  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  void Render(const Renderer& renderer);

  std::optional<protocol::ItemAction> Build(const std::vector<Figure>& figures,
                                            const protocol::World& world,
                                            const protocol::Inventory& bag);

 private:
  static constexpr int kPreviewWidth = 360;
  static constexpr int kPreviewHeight = 472;

  const ItemTable& items_;
  const std::map<uint32_t, factions::Faction>& factions_;
  bool visible_ = false;
  Offscreen preview_{kPreviewWidth, kPreviewHeight};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHARACTER_SCREEN_H_
