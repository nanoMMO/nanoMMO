#include "client/ui/item_previews.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/animator.h"
#include "client/figures/swords.h"
#include "client/platform/device.h"
#include "client/render/targets.h"
#include "client/ui/ui_state.h"

namespace nanommo {

namespace {

constexpr int kMeasured = 128;
// Seconds of a frame, after which the other pictures wait for the next one.
constexpr double kBudget = 0.004;
// In widths of the picture, from the camera to what's in its middle.
constexpr float kAway = 2.0f;
constexpr double kNearest = 0.001;

constexpr std::array<float, 4> kInk = {0.086f, 0.067f, 0.055f, 1.0f};
constexpr float kOuter = 0.021f;
constexpr float kInner = 0.007f;
constexpr float kGap = 0.056f;

struct Middle {
  Vector3 at;
  float across;
};

Middle MiddleOf(const items::Item& item) {
  if (item.look().has_pet() || item.has_mount()) {
    const float height =
        item.has_mount() ? item.mount().height() : item.look().pet().height();
    return {{0.0f, 0.5f * height, 0.0f}, 2.6f * height};
  }
  if (!item.look().parts().empty() || item.look().has_cloak()) {
    return {{0.0f, 0.95f, 0.0f}, 2.4f};
  }
  return {{0.0f, 0.0f, 0.0f}, 1.8f};
}

}  // namespace

bool HasPreview(const items::Item& item) {
  const items::Look& look = item.look();
  return !look.parts().empty() || look.has_cloak() || look.has_pet() ||
         item.has_mount() || Forged(look);
}

ItemView ViewOf(const items::Item& item) {
  if (item.look().has_pet()) {
    return {.turn = 38.0f, .lift = 14.0f};
  }
  switch (item.equip().slot()) {
    case items::SLOT_HEAD:
      return {.turn = 52.0f, .lift = 3.0f};
    case items::SLOT_BACK:
      return {.turn = 180.0f, .lift = 6.0f};
    case items::SLOT_MOUNT:
      return {.turn = 62.0f, .lift = 8.0f};
    case items::SLOT_BODY:
      return {.turn = 10.0f, .lift = 4.0f};
    case items::SLOT_LEGS:
      return {.turn = 16.0f, .lift = 4.0f};
    case items::SLOT_FEET:
      return {.turn = 74.0f, .lift = 14.0f};
    case items::SLOT_OFF_HAND:
      return {.turn = -26.0f, .lift = 6.0f};
    default:
      return {};
  }
}

ItemPreviews::ItemPreviews(ItemTable items)
    : items_(std::move(items)),
      pixels_(OnThePage() ? 256 : 512),
      program_(nullptr, "print.frag"),
      small_(LoadRenderTexture(kMeasured, kMeasured)),
      model_(LoadPictureWithDepth(2 * pixels_, 2 * pixels_)) {}

ItemPreviews::~ItemPreviews() {
  Clear();
  UnloadRenderTexture(model_);
  UnloadRenderTexture(small_);
}

void ItemPreviews::Clear() {
  for (const auto& [id, print] : prints_) {
    UnloadRenderTexture(print);
  }
  prints_.clear();
  State().prints = {};
}

void ItemPreviews::Reload(ItemTable items) {
  items_ = std::move(items);
  Clear();
}

void ItemPreviews::Render(const Renderer& renderer) {
  const std::vector<Figure>& figures = renderer.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return;
  }
  if (drawn_for_ != you->id) {
    Clear();
    drawn_for_ = you->id;
  }
  const double began = GetTime();
  const auto in_time = [&] { return GetTime() - began < kBudget; };
  ItemPrints& prints = State().prints;
  while (!prints.wanted_slots.empty() && in_time()) {
    const items::Slot slot =
        prints.wanted_slots.extract(prints.wanted_slots.begin()).value();
    if (const std::optional<uint32_t> first = FirstIn(slot)) {
      prints.by_slot.insert_or_assign(slot, Make(renderer, *you, *first));
    }
  }
  while (!prints.wanted_items.empty() && in_time()) {
    const uint32_t id =
        prints.wanted_items.extract(prints.wanted_items.begin()).value();
    const auto item = items_.by_id.find(id);
    if (item != items_.by_id.end() && HasPreview(item->second)) {
      prints.by_item.insert_or_assign(id, Make(renderer, *you, id));
    }
  }
}

std::optional<uint32_t> ItemPreviews::FirstIn(items::Slot slot) const {
  std::optional<uint32_t> first;
  for (const auto& [id, item] : items_.by_id) {
    if (item.equip().slot() == slot && HasPreview(item)) {
      first = std::min(first.value_or(id), id);
    }
  }
  return first;
}

Texture2D ItemPreviews::Make(const Renderer& renderer, const Figure& you,
                             uint32_t id) {
  auto print = prints_.find(id);
  if (print == prints_.end()) {
    print = prints_.emplace(id, Print(renderer, you, id)).first;
  }
  return print->second.texture;
}

void ItemPreviews::Draw(const Renderer& renderer, const Figure& you,
                        uint32_t id, const Shot& shot) const {
  const double near = rlGetCullDistanceNear();
  const double far = rlGetCullDistanceFar();
  rlSetClipPlanes(kNearest, 2.0 * kAway * shot.across);
  const items::Item& item = items_.by_id.at(id);
  if (!item.look().parts().empty() || item.look().has_cloak()) {
    Figure dummy;
    dummy.id = you.id;
    dummy.features = you.features;
    dummy.wearing = {id};
    dummy.body = false;
    renderer.DrawUnlit(dummy, shot.camera,
                       item.equip().slot() == items::SLOT_HEAD);
  } else {
    renderer.DrawUnlit(id, shot.camera);
  }
  rlSetClipPlanes(near, far);
}

std::optional<ItemPreviews::Shot> ItemPreviews::Fitted(const Renderer& renderer,
                                                       const Figure& you,
                                                       uint32_t id,
                                                       Shot shot) const {
  BeginTextureMode(small_);
  Draw(renderer, you, id, shot);
  EndTextureMode();
  const Image image = LoadImageFromTexture(small_.texture);
  const Rectangle drawn = GetImageAlphaBorder(image, 0.5f);
  UnloadImage(image);
  if (drawn.width < 1.0f || drawn.height < 1.0f) {
    return std::nullopt;
  }
  Camera3D& camera = shot.camera;
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  const Vector3 up = Vector3CrossProduct(right, ahead);
  // The first of a texture's rows is its lowest.
  const float x = (drawn.x + drawn.width / 2.0f) / kMeasured - 0.5f;
  const float y = (drawn.y + drawn.height / 2.0f) / kMeasured - 0.5f;
  const Vector3 middle =
      Vector3Add(camera.target, Vector3Add(Vector3Scale(right, x * shot.across),
                                           Vector3Scale(up, y * shot.across)));
  const float inked = 2.0f * kOuter;
  shot.across *=
      std::max(drawn.width, drawn.height) / kMeasured / (kFilled - inked);
  camera.target = middle;
  camera.position =
      Vector3Subtract(middle, Vector3Scale(ahead, kAway * shot.across));
  camera.fovy = shot.across;
  return shot;
}

RenderTexture2D ItemPreviews::Print(const Renderer& renderer, const Figure& you,
                                    uint32_t id) const {
  const items::Item& item = items_.by_id.at(id);
  const ItemView view = ViewOf(item);
  const auto [at, across] = MiddleOf(item);
  const float turn = view.turn * DEG2RAD;
  const float lift = view.lift * DEG2RAD;
  const Vector3 from{std::sin(turn) * std::cos(lift), std::sin(lift),
                     std::cos(turn) * std::cos(lift)};
  std::optional<Shot> shot = Shot{
      .camera = {.position = Vector3Add(at, Vector3Scale(from, kAway * across)),
                 .target = at,
                 .up = {0.0f, 1.0f, 0.0f},
                 .fovy = across,
                 .projection = CAMERA_ORTHOGRAPHIC},
      .across = across};
  // Again from nearer, where a pixel is less of it.
  for (int i = 0; i < 2 && shot; ++i) {
    shot = Fitted(renderer, you, id, *shot);
  }
  BeginTextureMode(model_);
  if (shot) {
    Draw(renderer, you, id, *shot);
  } else {
    ClearBackground(BLANK);
  }
  EndTextureMode();

  RenderTexture2D print = LoadPicture(pixels_, pixels_);
  program_.Set("ink", kInk);
  program_.Set("outer", kOuter);
  program_.Set("inner", kInner);
  program_.Set("gap", kGap);
  program_.Set("deepest", 2.0f * kAway);
  BeginTextureMode(print);
  ClearBackground(BLANK);
  rlDisableColorBlend();
  BeginShaderMode(program_.shader());
  program_.Set("depths", model_.depth);
  const auto drawn = static_cast<float>(model_.texture.width);
  const auto side = static_cast<float>(pixels_);
  DrawTexturePro(model_.texture, {0.0f, 0.0f, drawn, -drawn},
                 {0.0f, 0.0f, side, side}, {0.0f, 0.0f}, 0.0f, WHITE);
  EndShaderMode();
  rlEnableColorBlend();
  EndTextureMode();
  GenTextureMipmaps(&print.texture);
  SetTextureFilter(print.texture, TEXTURE_FILTER_TRILINEAR);
  return print;
}

std::optional<Texture2D> ItemPreviews::Of(uint32_t item) {
  ItemPrints& prints = State().prints;
  const auto found = prints.by_item.find(item);
  if (found != prints.by_item.end()) {
    return found->second;
  }
  prints.wanted_items.insert(item);
  return std::nullopt;
}

std::optional<Texture2D> ItemPreviews::Of(items::Slot slot) {
  ItemPrints& prints = State().prints;
  const auto found = prints.by_slot.find(slot);
  if (found != prints.by_slot.end()) {
    return found->second;
  }
  prints.wanted_slots.insert(slot);
  return std::nullopt;
}

}  // namespace nanommo
