#include "client/figures/item_previews.h"

#include <algorithm>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/animator.h"
#include "client/figures/swords.h"

namespace nanommo {

namespace {

ItemPreviews* shown = nullptr;

constexpr float kTurn = 1.2f;

constexpr Camera3D Facing(Vector3 position, Vector3 target) {
  return {.position = position,
          .target = target,
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 30.0f,
          .projection = CAMERA_PERSPECTIVE};
}

Camera3D CameraFor(const items::Item& item) {
  // From before a pet and a little above, from further off the taller it is.
  if (item.look().has_pet()) {
    const float height = item.look().pet().height();
    return Facing({1.3f * height, 0.95f * height, 2.0f * height},
                  {0.0f, 0.45f * height, 0.0f});
  }
  switch (item.equip().slot()) {
    case items::SLOT_HEAD:
      return Facing({0.35f, 1.8f, 1.05f}, {0.0f, 1.68f, 0.02f});
    case items::SLOT_BACK:
      return Facing({1.4f, 1.4f, -2.8f}, {0.0f, 0.85f, 0.0f});
    case items::SLOT_MOUNT:
      return Facing({3.2f, 2.0f, 4.6f}, {0.0f, 1.0f, 0.0f});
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
  if (you == figures.end()) {
    return;
  }
  if (drawn_for_ != you->id) {
    for (const auto& [id, item] : items_.by_id) {
      if (!item.look().parts().empty() || item.look().has_pet() ||
          Forged(item.look())) {
        Draw(renderer, *you, id, CameraFor(item),
             previews_.try_emplace(id, kPixels, kPixels).first->second);
      }
    }
    drawn_for_ = you->id;
  }
  const auto pointed = items_.by_id.find(pointed_);
  if (pointed != items_.by_id.end()) {
    Camera3D camera = CameraFor(pointed->second);
    const Vector3 from = Vector3Subtract(camera.position, camera.target);
    camera.position = Vector3Add(
        camera.target,
        Vector3RotateByAxisAngle(from, {0.0f, 1.0f, 0.0f},
                                 static_cast<float>(GetTime()) * kTurn));
    if (!turning_) {
      turning_.emplace(kPixels, kPixels);
    }
    Draw(renderer, *you, pointed_, camera, *turning_);
    turning_for_ = pointed_;
  }
  pointed_ = 0;
}

void ItemPreviews::Draw(const Renderer& renderer, const Figure& you,
                        uint32_t id, const Camera3D& camera,
                        Offscreen& into) const {
  const items::Item& item = items_.by_id.at(id);
  if (!item.look().parts().empty()) {
    Figure dummy;
    dummy.id = you.id;
    dummy.features = you.features;
    dummy.wearing = {id};
    dummy.body = false;
    into.RenderPreview(renderer, dummy, camera);
  } else {
    into.RenderPreview(renderer, id, camera);
  }
}

std::optional<Texture2D> ItemPreviews::Turning(uint32_t item) {
  if (shown == nullptr || !shown->previews_.contains(item)) {
    return std::nullopt;
  }
  shown->pointed_ = item;
  return shown->turning_for_ == item && shown->turning_
             ? shown->turning_->texture()
             : shown->previews_.at(item).texture();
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
