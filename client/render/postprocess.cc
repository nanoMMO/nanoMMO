#include "client/render/postprocess.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/render/style.h"

namespace nanommo {

namespace {

constexpr float kShafts = 3.0f;

// Shares the depth of the frame, which occludes the distortion.
RenderTexture2D LoadHeat(const RenderTexture2D& frame, bool sampled) {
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
  rlFramebufferAttach(
      heat.id, frame.depth.id, RL_ATTACHMENT_DEPTH,
      sampled ? RL_ATTACHMENT_TEXTURE2D : RL_ATTACHMENT_RENDERBUFFER, 0);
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

RenderTexture2D LoadFrame(int width, int height, bool sampled) {
  constexpr int kFormat = PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
  RenderTexture2D frame{};
  frame.id = rlLoadFramebuffer();
  frame.texture = {.id = rlLoadTexture(nullptr, width, height, kFormat, 1),
                   .width = width,
                   .height = height,
                   .mipmaps = 1,
                   .format = kFormat};
  frame.depth = {.id = rlLoadTextureDepth(width, height, !sampled),
                 .width = width,
                 .height = height};
  rlFramebufferAttach(frame.id, frame.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  rlFramebufferAttach(
      frame.id, frame.depth.id, RL_ATTACHMENT_DEPTH,
      sampled ? RL_ATTACHMENT_TEXTURE2D : RL_ATTACHMENT_RENDERBUFFER, 0);
  return frame;
}

PostProcess::PostProcess()
    : bright_(LoadGlslFiles(nullptr, "bright.frag")),
      spread_(LoadGlslFiles(nullptr, "spread.frag")),
      combine_(LoadGlslFiles(nullptr, "combine.frag")),
      fxaa_(LoadGlslFiles(nullptr, "fxaa.frag")),
      shafts_shader_(LoadGlslFiles(nullptr, "shafts.frag")) {}

PostProcess::~PostProcess() {
  UnloadHeat(heat_);
  UnloadRenderTexture(frame_);
  for (const RenderTexture2D& half : halves_) {
    UnloadRenderTexture(half);
  }
  UnloadShader(bright_);
  UnloadShader(spread_);
  UnloadRenderTexture(picture_);
  UnloadShader(combine_);
  UnloadShader(fxaa_);
  UnloadRenderTexture(shafts_);
  UnloadShader(shafts_shader_);
}

void PostProcess::Reshade() {
  UnloadShader(bright_);
  UnloadShader(spread_);
  UnloadShader(combine_);
  UnloadShader(fxaa_);
  UnloadShader(shafts_shader_);
  bright_ = LoadGlslFiles(nullptr, "bright.frag");
  spread_ = LoadGlslFiles(nullptr, "spread.frag");
  combine_ = LoadGlslFiles(nullptr, "combine.frag");
  fxaa_ = LoadGlslFiles(nullptr, "fxaa.frag");
  shafts_shader_ = LoadGlslFiles(nullptr, "shafts.frag");
}

void PostProcess::Begin(const GraphicsSettings& graphics) {
  // Pixels, which differ from points on a high-DPI screen.
  Begin(graphics, GetRenderWidth(), GetRenderHeight());
}

void PostProcess::Begin(const GraphicsSettings& graphics, int width,
                        int height) {
  graphics_ = graphics;
  const bool sampled = StyleAt(graphics.style).finishes();
  if (frame_.texture.width != width || frame_.texture.height != height ||
      sampled != sampled_) {
    sampled_ = sampled;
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
  frame_ = LoadFrame(width, height, sampled_);
  // Point filter, since interpolated directions are wrong at the edges.
  heat_ = LoadHeat(frame_, sampled_);
  SetTextureFilter(heat_.texture, TEXTURE_FILTER_POINT);
  SetTextureWrap(heat_.texture, TEXTURE_WRAP_CLAMP);
  SetTextureFilter(frame_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(frame_.texture, TEXTURE_WRAP_CLAMP);
  UnloadRenderTexture(picture_);
  picture_ = LoadRenderTexture(width, height);
  SetTextureFilter(picture_.texture, TEXTURE_FILTER_BILINEAR);
  UnloadRenderTexture(shafts_);
  shafts_ = LoadFrame(std::max(width / 4, 1), std::max(height / 4, 1));
  SetTextureFilter(shafts_.texture, TEXTURE_FILTER_BILINEAR);
  // Clamp, or light at the upper edge would wrap to the lower one.
  SetTextureWrap(shafts_.texture, TEXTURE_WRAP_CLAMP);
  for (RenderTexture2D& half : halves_) {
    width = std::max(width / 2, 1);
    height = std::max(height / 2, 1);
    UnloadRenderTexture(half);
    half = LoadFrame(width, height);
    SetTextureFilter(half.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(half.texture, TEXTURE_WRAP_CLAMP);
  }
}

void PostProcess::End() { EndTextureMode(); }

void PostProcess::set_sun(const Camera3D& camera,
                          const Atmosphere& atmosphere) {
  shaft_light_ = {};
  camera_ = camera;
  bloom_ = atmosphere.bloom;
  soft_bloom_ = atmosphere.soft_bloom;
  bloom_reach_ = atmosphere.bloom_reach;
  lift_ = atmosphere.lift;
  gamma_ = atmosphere.gamma;
  gain_ = atmosphere.gain;
  const std::array<float, 3> key = InkOf(atmosphere, Ink::kKey);
  line_ink_ = {key[0], key[1], key[2], atmosphere.inked};
  vibrance_ = atmosphere.vibrance;
  contrast_ = atmosphere.contrast;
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
  BeginShaderMode(bright_);
  SetShaderValue(bright_, GetShaderLocation(bright_, "soft"), &soft_bloom_,
                 SHADER_UNIFORM_FLOAT);
  DrawInto(halves_[0], frame_.texture);
  EndShaderMode();
  for (int i = 1; i < kHalves; ++i) {
    DrawInto(halves_[i], halves_[i - 1].texture);
  }
  BeginBlendMode(BLEND_ADDITIVE);
  BeginShaderMode(spread_);
  for (int i = kHalves - 1; i > 0; --i) {
    const Texture2D& texture = halves_[i].texture;
    const Vector2 pixel = {bloom_reach_ / static_cast<float>(texture.width),
                           bloom_reach_ / static_cast<float>(texture.height)};
    SetShaderValue(spread_, GetShaderLocation(spread_, "pixel"), &pixel,
                   SHADER_UNIFORM_VEC2);
    AddInto(halves_[i - 1], texture);
  }
  EndShaderMode();
  EndBlendMode();
}

void PostProcess::Shafts() {
  BeginShaderMode(shafts_shader_);
  SetShaderValue(shafts_shader_, GetShaderLocation(shafts_shader_, "sun"),
                 &sun_, SHADER_UNIFORM_VEC2);
  const float aspect = static_cast<float>(frame_.texture.width) /
                       static_cast<float>(frame_.texture.height);
  SetShaderValue(shafts_shader_, GetShaderLocation(shafts_shader_, "aspect"),
                 &aspect, SHADER_UNIFORM_FLOAT);
  DrawInto(shafts_, frame_.texture);
  EndShaderMode();
}

bool PostProcess::shafts_on() const {
  return graphics_.light_shafts &&
         shaft_light_[0] + shaft_light_[1] + shaft_light_[2] > 0.0f;
}

void PostProcess::Draw() { Show(nullptr); }

void PostProcess::DrawOnto(const RenderTexture2D& into) { Show(&into); }

void PostProcess::Show(const RenderTexture2D* into) {
  if (graphics_.bloom) {
    Bloom();
  }
  if (shafts_on()) {
    Shafts();
  }
  const bool veiled = into == nullptr && veil_ > 0.0f;
  // FXAA needs the final tone-mapped image.
  if (graphics_.antialias || veiled) {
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
  if (graphics_.antialias) {
    BeginShaderMode(fxaa_);
    const Vector2 pixel = {1.0f / static_cast<float>(picture_.texture.width),
                           1.0f / static_cast<float>(picture_.texture.height)};
    SetShaderValue(fxaa_, GetShaderLocation(fxaa_, "pixel"), &pixel,
                   SHADER_UNIFORM_VEC2);
    DrawOver(picture_.texture, width, height);
    EndShaderMode();
  } else {
    Combine(width, height);
  }
  if (into != nullptr) {
    EndTextureMode();
  }
  if (veiled) {
    Veil(width, height);
  }
}

// Reuses halves_, which are free after Combine().
void PostProcess::Veil(float width, float height) {
  constexpr int kDeepest = 3;
  constexpr float kDark = 0.5f;
  // Opacity of a warm black layer, which also reduces saturation.
  constexpr float kSoot = 0.56f;
  DrawInto(halves_[0], picture_.texture);
  for (int i = 1; i <= kDeepest; ++i) {
    DrawInto(halves_[i], halves_[i - 1].texture);
  }
  BeginShaderMode(spread_);
  for (int i = kDeepest; i > 1; --i) {
    const Texture2D& texture = halves_[i].texture;
    const Vector2 pixel = {1.0f / static_cast<float>(texture.width),
                           1.0f / static_cast<float>(texture.height)};
    SetShaderValue(spread_, GetShaderLocation(spread_, "pixel"), &pixel,
                   SHADER_UNIFORM_VEC2);
    DrawInto(halves_[i - 1], texture);
  }
  EndShaderMode();
  const auto channel = [](float share) {
    return static_cast<unsigned char>(
        std::lround(255.0f * std::clamp(share, 0.0f, 1.0f)));
  };
  const unsigned char light = channel(1.0f - kDark * veil_);
  const bool part = veil_until_ < 1.0f;
  if (part) {
    BeginScissorMode(0, 0, static_cast<int>(width * veil_until_),
                     static_cast<int>(height));
  }
  DrawOver(halves_[1].texture, width, height,
           {light, light, light, channel(1.6f * veil_)});
  DrawRectangleV({0.0f, 0.0f}, {width, height},
                 {18, 16, 15, channel(kSoot * veil_)});
  if (part) {
    EndScissorMode();
  }
}

void PostProcess::Combine(float width, float height) {
  BeginShaderMode(combine_);
  SetShaderValueTexture(combine_, GetShaderLocation(combine_, "bloom"),
                        halves_[0].texture);
  const float strength = graphics_.bloom ? bloom_ : 0.0f;
  SetShaderValue(combine_, GetShaderLocation(combine_, "strength"), &strength,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValueTexture(combine_, GetShaderLocation(combine_, "shafts"),
                        shafts_.texture);
  const std::array<float, 3> light =
      shafts_on() ? shaft_light_ : std::array<float, 3>{};
  SetShaderValue(combine_, GetShaderLocation(combine_, "shaft_light"),
                 light.data(), SHADER_UNIFORM_VEC3);
  SetShaderValueTexture(combine_, GetShaderLocation(combine_, "heat"),
                        heat_.texture);
  SetShaderValue(combine_, GetShaderLocation(combine_, "lift"), lift_.data(),
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(combine_, GetShaderLocation(combine_, "gamma"), gamma_.data(),
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(combine_, GetShaderLocation(combine_, "gain"), gain_.data(),
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(combine_, GetShaderLocation(combine_, "vibrance"), &vibrance_,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(combine_, GetShaderLocation(combine_, "contrast"), &contrast_,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(combine_, GetShaderLocation(combine_, "jolt"), &jolt_,
                 SHADER_UNIFORM_FLOAT);
  Vector4 flash = ColorNormalize(flash_light_);
  flash.w = flash_;
  const Vector4 dark = ColorNormalize(flash_dark_);
  SetShaderValue(combine_, GetShaderLocation(combine_, "flash_light"), &flash,
                 SHADER_UNIFORM_VEC4);
  SetShaderValue(combine_, GetShaderLocation(combine_, "flash_dark"), &dark,
                 SHADER_UNIFORM_VEC3);
  const float aspect = static_cast<float>(frame_.texture.width) /
                       static_cast<float>(std::max(frame_.texture.height, 1));
  SetShaderValue(combine_, GetShaderLocation(combine_, "aspect"), &aspect,
                 SHADER_UNIFORM_FLOAT);
  Finish();
  DrawOver(frame_.texture, width, height);
  EndShaderMode();
}

void PostProcess::Finish() {
  const Style& style = StyleAt(graphics_.style);
  const float finish = style.finishes() && sampled_ ? 1.0f : 0.0f;
  SetShaderValue(combine_, GetShaderLocation(combine_, "finish"), &finish,
                 SHADER_UNIFORM_FLOAT);
  if (finish <= 0.0f) {
    return;
  }
  const auto wide = static_cast<float>(frame_.texture.width);
  const auto high = static_cast<float>(frame_.texture.height);
  SetShaderValueTexture(combine_, GetShaderLocation(combine_, "depthMap"),
                        {.id = frame_.depth.id,
                         .width = frame_.texture.width,
                         .height = frame_.texture.height,
                         .mipmaps = 1,
                         .format = PIXELFORMAT_UNCOMPRESSED_R32});
  const Vector2 pixel = {1.0f / wide, 1.0f / high};
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishPixel"), &pixel,
                 SHADER_UNIFORM_VEC2);
  const auto near = static_cast<float>(rlGetCullDistanceNear());
  const auto far = static_cast<float>(rlGetCullDistanceFar());
  const float tall = std::tan(camera_.fovy * DEG2RAD / 2.0f);
  const Vector3 view = {near, far, 2.0f * tall / high};
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishView"), &view,
                 SHADER_UNIFORM_VEC3);
  const Matrix seen = MatrixMultiply(
      GetCameraMatrix(camera_),
      MatrixPerspective(camera_.fovy * DEG2RAD, wide / high, near, far));
  SetShaderValueMatrix(combine_, GetShaderLocation(combine_, "finishBack"),
                       MatrixInvert(seen));
  const float scale = high / 1080.0f;
  const std::array<float, 4> line = {style.lines,
                                     std::max(style.line_width * scale, 1.0f),
                                     style.line_dark, style.fold};
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishLine"),
                 line.data(), SHADER_UNIFORM_VEC4);
  constexpr float kFurther = 2.0f;
  const float reach = style.line_reach * (1.0f + kFurther * aloft_);
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishReach"), &reach,
                 SHADER_UNIFORM_FLOAT);
  const std::array<float, 4> ink =
      style.own_line
          ? std::array<float, 4>{style.line_color[0], style.line_color[1],
                                 style.line_color[2], style.line_ink}
          : std::array<float, 4>{line_ink_[0], line_ink_[1], line_ink_[2],
                                 style.line_ink * line_ink_[3]};
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishInk"), ink.data(),
                 SHADER_UNIFORM_VEC4);
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishPaper"),
                 &style.paper, SHADER_UNIFORM_FLOAT);
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishPaint"),
                 &style.paint, SHADER_UNIFORM_FLOAT);
  const Vector2 grade = {style.saturation, style.contrast};
  SetShaderValue(combine_, GetShaderLocation(combine_, "finishGrade"), &grade,
                 SHADER_UNIFORM_VEC2);
  wires_.Shade(combine_, frame_.texture.height);
}

}  // namespace nanommo
