#ifndef NANOMMO_CLIENT_FIGURES_ITEM_PREVIEWS_H_
#define NANOMMO_CLIENT_FIGURES_ITEM_PREVIEWS_H_

#include <cstdint>
#include <map>
#include <optional>
#include <utility>

#include <raylib.h>

#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/content/items.h"

namespace nanommo {

class ItemPreviews {
 public:
  explicit ItemPreviews(ItemTable items);
  ~ItemPreviews();

  ItemPreviews(const ItemPreviews&) = delete;
  ItemPreviews& operator=(const ItemPreviews&) = delete;

  static constexpr int kPixels = 192;
  /// The one that turns, which a page shows large.
  static constexpr int kTurningPixels = 640;

  /// For content read again, which draws the previews afresh.
  void Reload(ItemTable items) {
    items_ = std::move(items);
    previews_.clear();
    drawn_for_.reset();
  }

  void Render(const Renderer& renderer);

  static std::optional<Texture2D> Of(uint32_t item);
  static std::optional<Texture2D> Turning(uint32_t item);

 private:
  void Draw(const Renderer& renderer, const Figure& you, uint32_t id,
            const Camera3D& camera, Offscreen& into) const;

  ItemTable items_;
  std::map<uint32_t, Offscreen> previews_;
  std::optional<uint32_t> drawn_for_;
  std::optional<Offscreen> turning_;
  uint32_t pointed_ = 0;
  uint32_t turning_for_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_ITEM_PREVIEWS_H_
