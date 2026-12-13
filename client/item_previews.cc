#include "client/item_previews.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "client/animator.h"

namespace nanommo {

namespace {

const ItemPreviews* shown = nullptr;

constexpr Camera3D Facing(Vector3 position, Vector3 target) {
  return {.position = position,
          .target = target,
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 30.0f,
          .projection = CAMERA_PERSPECTIVE};
}

Camera3D CameraFor(items::Slot slot) {
  switch (slot) {
    case items::SLOT_HEAD:
      return Facing({0.35f, 1.8f, 1.05f}, {0.0f, 1.68f, 0.02f});
    case items::SLOT_BODY:
      return Facing({0.4f, 1.3f, 1.7f}, {0.0f, 1.18f, 0.0f});
    case items::SLOT_LEGS:
      return Facing({0.5f, 0.72f, 2.35f}, {0.0f, 0.54f, 0.03f});
    case items::SLOT_FEET:
      return Facing({0.5f, 0.45f, 0.95f}, {0.0f, 0.1f, 0.06f});
    case items::SLOT_OFF_HAND:
      return Facing({1.17f, 1.19f, 0.38f}, {0.32f, 1.0f, 0.0f});
    default:
      return Facing({0.0f, 0.0f, 1.7f}, {0.0f, 0.0f, 0.0f});
  }
}

}  // namespace

ItemPreviews::ItemPreviews(ItemTable items) : items_(std::move(items)) {
  shown = this;
}

ItemPreviews::~ItemPreviews() { shown = nullptr; }

void ItemPreviews::Render(const Renderer& renderer) {
  const std::vector<Figure>& figures = renderer.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || drawn_for_ == you->id) {
    return;
  }
  for (const auto& [id, item] : items_.by_id) {
    const Camera3D camera = CameraFor(item.equip().slot());
    if (!item.look().parts().empty()) {
      Figure dummy;
      dummy.id = you->id;
      dummy.features = you->features;
      dummy.wearing = {id};
      dummy.body = false;
      previews_.try_emplace(id, kPixels, kPixels)
          .first->second.RenderPreview(renderer, dummy, camera);
    } else if (!item.look().model().empty()) {
      previews_.try_emplace(id, kPixels, kPixels)
          .first->second.RenderPreview(renderer, id, camera);
    }
  }
  drawn_for_ = you->id;
}

std::optional<Texture2D> ItemPreviews::Of(uint32_t item) {
  if (shown == nullptr) {
    return std::nullopt;
  }
  const auto found = shown->previews_.find(item);
  return found != shown->previews_.end()
             ? std::optional(found->second.texture())
             : std::nullopt;
}

}  // namespace nanommo
