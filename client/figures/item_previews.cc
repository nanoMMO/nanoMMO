#include "client/figures/item_previews.h"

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
#include "client/render/glsl.h"
#include "client/ui/ui_state.h"

namespace nanommo {

namespace {

constexpr int kMeasured = 128;
constexpr int kDrawn = 1024;
constexpr int kEachFrame = 6;
// In widths of the picture, from the camera to what's in its middle.
constexpr float kAway = 2.0f;
constexpr double kNearest = 0.001;

constexpr std::array<float, 4> kInk = {0.086f, 0.067f, 0.055f, 1.0f};
constexpr float kOuter = 0.017f;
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

RenderTexture2D LoadWithDepth(int pixels) {
  RenderTexture2D target{};
  target.id = rlLoadFramebuffer();
  target.texture = {.id = rlLoadTexture(nullptr, pixels, pixels,
                                        PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1),
                    .width = pixels,
                    .height = pixels,
                    .mipmaps = 1,
                    .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  target.depth = {.id = rlLoadTextureDepth(pixels, pixels, false),
                  .width = pixels,
                  .height = pixels,
                  .mipmaps = 1};
  rlFramebufferAttach(target.id, target.texture.id,
                      RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
  rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(target.texture, TEXTURE_WRAP_CLAMP);
  SetTextureWrap(target.depth, TEXTURE_WRAP_CLAMP);
  return target;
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
      return {.turn = 66.0f, .lift = 12.0f};
    default:
      return {};
  }
}

ItemPreviews::ItemPreviews(ItemTable items)
    : items_(std::move(items)),
      shader_(LoadGlslFiles(nullptr, "print.frag")),
      small_(LoadRenderTexture(kMeasured, kMeasured)),
      model_(LoadWithDepth(kDrawn)) {}

ItemPreviews::~ItemPreviews() {
  Clear();
  UnloadRenderTexture(model_);
  UnloadRenderTexture(small_);
  UnloadShader(shader_);
}

void ItemPreviews::Clear() {
  for (const auto& [id, print] : prints_) {
    UnloadRenderTexture(print);
  }
  prints_.clear();
  State().prints.clear();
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
  int made = 0;
  for (const auto& [id, item] : items_.by_id) {
    if (HasPreview(item) && !prints_.contains(id)) {
      const RenderTexture2D print = Print(renderer, *you, id);
      prints_.emplace(id, print);
      State().prints.insert_or_assign(
          id, ItemPrint{.slot = item.equip().slot(), .picture = print.texture});
      if (++made == kEachFrame) {
        return;
      }
    }
  }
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

  RenderTexture2D print = LoadRenderTexture(kPixels, kPixels);
  const auto set = [this](const char* name, const auto& value, int type) {
    SetShaderValue(shader_, GetShaderLocation(shader_, name), &value, type);
  };
  constexpr float kDeepest = 2.0f * kAway;
  set("ink", kInk, SHADER_UNIFORM_VEC4);
  set("outer", kOuter, SHADER_UNIFORM_FLOAT);
  set("inner", kInner, SHADER_UNIFORM_FLOAT);
  set("gap", kGap, SHADER_UNIFORM_FLOAT);
  set("deepest", kDeepest, SHADER_UNIFORM_FLOAT);
  BeginTextureMode(print);
  ClearBackground(BLANK);
  rlDisableColorBlend();
  BeginShaderMode(shader_);
  SetShaderValueTexture(shader_, GetShaderLocation(shader_, "depths"),
                        model_.depth);
  DrawTexturePro(
      model_.texture,
      {0.0f, 0.0f, static_cast<float>(kDrawn), -static_cast<float>(kDrawn)},
      {0.0f, 0.0f, static_cast<float>(kPixels), static_cast<float>(kPixels)},
      {0.0f, 0.0f}, 0.0f, WHITE);
  EndShaderMode();
  rlEnableColorBlend();
  EndTextureMode();
  GenTextureMipmaps(&print.texture);
  SetTextureFilter(print.texture, TEXTURE_FILTER_TRILINEAR);
  return print;
}

std::optional<Texture2D> ItemPreviews::Of(uint32_t item) {
  const std::map<uint32_t, ItemPrint>& prints = State().prints;
  const auto found = prints.find(item);
  return found != prints.end() ? std::optional(found->second.picture)
                               : std::nullopt;
}

std::optional<Texture2D> ItemPreviews::Of(items::Slot slot) {
  for (const auto& [id, print] : State().prints) {
    if (print.slot == slot) {
      return print.picture;
    }
  }
  return std::nullopt;
}

}  // namespace nanommo
