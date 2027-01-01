#include "client/render/postprocess.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/finish.h"
#include "client/render/style.h"
#include "client/render/targets.h"

namespace nanommo {

namespace {

constexpr float kShafts = 3.0f;

// Shares the depth of the frame, which occludes the distortion.
RenderTexture2D LoadHeat(const RenderTexture2D& frame) {
  const int width = frame.texture.width;
  const int height = frame.texture.height;
  constexpr int kFormat = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
  RenderTexture2D heat{};
  heat.id = rlLoadFramebuffer();
  heat.texture = {.id = rlLoadTexture(nullptr, width, height, kFormat, 1),
                  .width = width,
                  .height = height,
                  .mipmaps = 1,
                  .format = kFormat};
  rlFramebufferAttach(heat.id, heat.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  rlFramebufferAttach(heat.id, frame.depth.id, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  return heat;
}

// Detach the shared depth first, since raylib would delete it too.
void UnloadHeat(const RenderTexture2D& heat) {
  if (heat.id == 0) {
    return;
  }
  rlFramebufferAttach(heat.id, 0, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_RENDERBUFFER, 0);
  UnloadRenderTexture(heat);
}

// OpenGL has the bottom row first. A negative height flips it.
void DrawOver(const Texture2D& texture, float width, float height,
              Color tint = WHITE) {
  DrawTexturePro(texture,
                 {0.0f, 0.0f, static_cast<float>(texture.width),
                  -static_cast<float>(texture.height)},
                 {0.0f, 0.0f, width, height}, {0.0f, 0.0f}, 0.0f, tint);
}

void AddInto(const RenderTexture2D& target, const Texture2D& texture) {
  BeginTextureMode(target);
  DrawOver(texture, static_cast<float>(target.texture.width),
           static_cast<float>(target.texture.height));
  EndTextureMode();
}

// Clear first. Blending over old contents would keep a NaN.
void DrawInto(const RenderTexture2D& target, const Texture2D& texture) {
  BeginTextureMode(target);
  ClearBackground(BLANK);
  EndTextureMode();
  AddInto(target, texture);
}

}  // namespace

PostProcess::PostProcess()
    : bright_(nullptr, "bright.frag"),
      spread_(nullptr, "spread.frag"),
      combine_(nullptr, "combine.frag"),
      fxaa_(nullptr, "fxaa.frag"),
      shafts_program_(nullptr, "shafts.frag") {}

PostProcess::~PostProcess() {
  UnloadHeat(heat_);
  UnloadRenderTexture(frame_);
  for (const RenderTexture2D& half : halves_) {
    UnloadRenderTexture(half);
  }
  UnloadRenderTexture(picture_);
  UnloadRenderTexture(shafts_);
}

void PostProcess::Reshade() {
  for (Program* program :
       {&bright_, &spread_, &combine_, &fxaa_, &shafts_program_}) {
    program->Reload();
  }
}

void PostProcess::Begin(const Drawing& drawing) {
  // Pixels, which differ from points on a high-DPI screen.
  const auto part = [&](int pixels) {
    return std::max(static_cast<int>(std::lround(static_cast<float>(pixels) *
                                                 drawing.resolution)),
                    1);
  };
  Begin(drawing, part(GetRenderWidth()), part(GetRenderHeight()));
}

void PostProcess::Begin(const Drawing& drawing, int width, int height) {
  drawing_ = drawing;
  if (frame_.texture.width != width || frame_.texture.height != height) {
    Resize(width, height);
  }
  // Also clears the shared depth of the frame.
  BeginTextureMode(heat_);
  ClearBackground(BLANK);
  EndTextureMode();
  BeginTextureMode(frame_);
}

void PostProcess::Resize(int width, int height) {
  UnloadHeat(heat_);
  UnloadRenderTexture(frame_);
  frame_ = LoadFrame(width, height, FrameDepth::kTexture);
  // Point filter, since interpolated directions are wrong at the edges.
  heat_ = LoadHeat(frame_);
  SetTextureFilter(heat_.texture, TEXTURE_FILTER_POINT);
  SetTextureWrap(heat_.texture, TEXTURE_WRAP_CLAMP);
  SetTextureFilter(frame_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(frame_.texture, TEXTURE_WRAP_CLAMP);
  UnloadRenderTexture(picture_);
  picture_ = LoadPicture(width, height);
  SetTextureFilter(picture_.texture, TEXTURE_FILTER_BILINEAR);
  UnloadRenderTexture(shafts_);
  shafts_ = LoadFrame(std::max(width / 4, 1), std::max(height / 4, 1),
                      FrameDepth::kNone);
  SetTextureFilter(shafts_.texture, TEXTURE_FILTER_BILINEAR);
  // Clamp, or light at the upper edge would wrap to the lower one.
  SetTextureWrap(shafts_.texture, TEXTURE_WRAP_CLAMP);
  for (RenderTexture2D& half : halves_) {
    width = std::max(width / 2, 1);
    height = std::max(height / 2, 1);
    UnloadRenderTexture(half);
    half = LoadFrame(width, height, FrameDepth::kNone);
    SetTextureFilter(half.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(half.texture, TEXTURE_WRAP_CLAMP);
  }
}

void PostProcess::End() { EndTextureMode(); }

void PostProcess::set_sun(const Camera3D& camera,
                          const Atmosphere& atmosphere) {
  shaft_light_ = {};
  camera_ = camera;
  atmosphere_ = atmosphere;
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 sun = {atmosphere.sun[0], atmosphere.sun[1], atmosphere.sun[2]};
  const float facing = Vector3DotProduct(ahead, sun);
  if (facing <= 0.05f || camera.projection != CAMERA_PERSPECTIVE) {
    return;
  }
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  const Vector3 up = Vector3CrossProduct(right, ahead);
  const float tall = std::tan(camera.fovy * DEG2RAD / 2.0f);
  const float aspect = frame_.texture.height > 0
                           ? static_cast<float>(frame_.texture.width) /
                                 static_cast<float>(frame_.texture.height)
                           : 1.0f;
  sun_ = {
      0.5f + Vector3DotProduct(sun, right) / facing / (tall * aspect) / 2.0f,
      0.5f + Vector3DotProduct(sun, up) / facing / tall / 2.0f};
  const float past = std::max({-sun_.x, sun_.x - 1.0f, -sun_.y, sun_.y - 1.0f});
  const float shown = 1.0f - std::clamp(past / 0.5f, 0.0f, 1.0f);
  const float risen = std::clamp(sun.y / 0.1f, 0.0f, 1.0f);
  for (int i = 0; i < 3; ++i) {
    shaft_light_[i] = atmosphere.sunlight[i] * kShafts * shown * risen;
  }
}

void PostProcess::Bloom() {
  BeginShaderMode(bright_.shader());
  bright_.Set("soft", atmosphere_.soft_bloom);
  DrawInto(halves_[0], frame_.texture);
  EndShaderMode();
  for (int i = 1; i < kHalves; ++i) {
    DrawInto(halves_[i], halves_[i - 1].texture);
  }
  BeginBlendMode(BLEND_ADDITIVE);
  BeginShaderMode(spread_.shader());
  for (int i = kHalves - 1; i > 0; --i) {
    const Texture2D& texture = halves_[i].texture;
    const Vector2 pixel = {
        atmosphere_.bloom_reach / static_cast<float>(texture.width),
        atmosphere_.bloom_reach / static_cast<float>(texture.height)};
    spread_.Set("pixel", pixel);
    AddInto(halves_[i - 1], texture);
  }
  EndShaderMode();
  EndBlendMode();
}

void PostProcess::Shafts() {
  BeginShaderMode(shafts_program_.shader());
  shafts_program_.Set("sun", sun_);
  const float aspect = static_cast<float>(frame_.texture.width) /
                       static_cast<float>(frame_.texture.height);
  shafts_program_.Set("aspect", aspect);
  DrawInto(shafts_, frame_.texture);
  EndShaderMode();
}

bool PostProcess::shafts_on() const {
  return drawing_.light_shafts &&
         shaft_light_[0] + shaft_light_[1] + shaft_light_[2] > 0.0f;
}

void PostProcess::Draw() { Show(nullptr); }

void PostProcess::DrawOnto(const RenderTexture2D& into) { Show(&into); }

void PostProcess::Show(const RenderTexture2D* into) {
  if (drawing_.bloom) {
    Bloom();
  }
  if (shafts_on()) {
    Shafts();
  }
  const bool scaled = into == nullptr && drawing_.resolution < 1.0f;
  // FXAA needs the final tone-mapped image.
  if (drawing_.antialias || scaled) {
    BeginTextureMode(picture_);
    Combine(static_cast<float>(picture_.texture.width),
            static_cast<float>(picture_.texture.height));
    EndTextureMode();
  }
  const float width = into != nullptr ? static_cast<float>(into->texture.width)
                                      : static_cast<float>(GetScreenWidth());
  const float height = into != nullptr
                           ? static_cast<float>(into->texture.height)
                           : static_cast<float>(GetScreenHeight());
  if (into != nullptr) {
    BeginTextureMode(*into);
  }
  // raylib's 2D drawing uses points.
  if (drawing_.antialias) {
    BeginShaderMode(fxaa_.shader());
    const Vector2 pixel = {1.0f / static_cast<float>(picture_.texture.width),
                           1.0f / static_cast<float>(picture_.texture.height)};
    fxaa_.Set("pixel", pixel);
    DrawOver(picture_.texture, width, height);
    EndShaderMode();
  } else if (scaled) {
    DrawOver(picture_.texture, width, height);
  } else {
    Combine(width, height);
  }
  if (into != nullptr) {
    EndTextureMode();
  }
}

void PostProcess::Combine(float width, float height) {
  BeginShaderMode(combine_.shader());
  combine_.Set("bloom", halves_[0].texture);
  const float strength = drawing_.bloom ? atmosphere_.bloom : 0.0f;
  combine_.Set("strength", strength);
  combine_.Set("shafts", shafts_.texture);
  const std::array<float, 3> light =
      shafts_on() ? shaft_light_ : std::array<float, 3>{};
  combine_.Set("shaft_light", light);
  combine_.Set("heat", heat_.texture);
  combine_.Set("lift", atmosphere_.lift);
  combine_.Set("gamma", atmosphere_.gamma);
  combine_.Set("gain", atmosphere_.gain);
  combine_.Set("vibrance", atmosphere_.vibrance);
  combine_.Set("contrast", atmosphere_.contrast);
  combine_.Set("jolt", jolt_);
  Vector4 flash = ColorNormalize(flash_light_);
  flash.w = flash_;
  const Vector4 dark = ColorNormalize(flash_dark_);
  combine_.Set("flash_light", flash);
  combine_.Set("flash_dark", Vector3{dark.x, dark.y, dark.z});
  const float aspect = static_cast<float>(frame_.texture.width) /
                       static_cast<float>(std::max(frame_.texture.height, 1));
  combine_.Set("aspect", aspect);
  combine_.Set("corners", kStyle.corners);
  ShadeFinish(combine_, frame_, camera_, atmosphere_, kStyle.line_width,
              aloft_);
  wires_.Shade(combine_, frame_.texture.height);
  DrawOver(frame_.texture, width, height);
  EndShaderMode();
}

}  // namespace nanommo
