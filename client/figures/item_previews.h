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

/// It has a model to make a print of.
bool HasPreview(const items::Item& item);

/// Where an item is seen from, in degrees round it from its front and up.
struct ItemView {
  float turn = 0.0f;
  float lift = 0.0f;

  bool operator==(const ItemView&) const = default;
};

ItemView ViewOf(const items::Item& item);

/// The items' models as prints on paper, each of them made once and kept, in
/// UiState::prints. Destroy it before the ImGui context.
class ItemPreviews {
 public:
  explicit ItemPreviews(ItemTable items);
  ~ItemPreviews();

  ItemPreviews(const ItemPreviews&) = delete;
  ItemPreviews& operator=(const ItemPreviews&) = delete;

  static constexpr int kPixels = 512;
  /// Of the picture's width or height, whichever the item fills more of.
  static constexpr float kFilled = 0.85f;

  /// For content read again, whose previews are made afresh.
  void Reload(ItemTable items);

  /// Makes a few of those that are missing.
  void Render(const Renderer& renderer);

  static std::optional<Texture2D> Of(uint32_t item);

  /// The first that goes there.
  static std::optional<Texture2D> Of(items::Slot slot);

 private:
  struct Shot {
    Camera3D camera{};
    float across = 0.0f;
  };

  void Draw(const Renderer& renderer, const Figure& you, uint32_t id,
            const Shot& shot) const;
  /// Onto what's drawn of it, or nothing if there's nothing.
  std::optional<Shot> Fitted(const Renderer& renderer, const Figure& you,
                             uint32_t id, Shot shot) const;
  RenderTexture2D Print(const Renderer& renderer, const Figure& you,
                        uint32_t id) const;
  void Clear();

  ItemTable items_;
  Shader shader_;
  RenderTexture2D small_;
  RenderTexture2D model_;
  std::map<uint32_t, RenderTexture2D> prints_;
  std::optional<uint32_t> drawn_for_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_ITEM_PREVIEWS_H_
