#ifndef NANOMMO_CLIENT_ITEM_PREVIEWS_H_
#define NANOMMO_CLIENT_ITEM_PREVIEWS_H_

#include <raylib.h>

#include <cstdint>
#include <map>
#include <optional>

#include "client/offscreen.h"
#include "client/renderer.h"
#include "content/items.h"

namespace nanommo {

class ItemPreviews {
 public:
  explicit ItemPreviews(ItemTable items);
  ~ItemPreviews();

  ItemPreviews(const ItemPreviews&) = delete;
  ItemPreviews& operator=(const ItemPreviews&) = delete;

  static constexpr int kPixels = 192;

  void Render(const Renderer& renderer);

  static std::optional<Texture2D> Of(uint32_t item);

 private:
  ItemTable items_;
  std::map<uint32_t, Offscreen> previews_;
  std::optional<uint32_t> drawn_for_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_ITEM_PREVIEWS_H_
