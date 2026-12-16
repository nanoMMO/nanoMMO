#include "client/render/postprocess.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>

#include "client/render/glsl.h"

namespace nanommo {

namespace {

// How much of the bloom goes on the frame. The halves add up, so it's a
// fraction.
constexpr float kStrength = 0.25f;

// Like raylib's LoadRenderTexture, with half a float to each of a pixel's
// channels, which can go past white, where raylib's eight bits stop at it.
RenderTexture2D LoadFrame(int width, int height) {
  constexpr int kFormat = PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
  RenderTexture2D frame{};
  frame.id = rlLoadFramebuffer();
  frame.texture = {.id = rlLoadTexture(nullptr, width, height, kFormat, 1),
                   .width = width,
                   .height = height,
                   .mipmaps = 1,
                   .format = kFormat};
  frame.depth = {.id = rlLoadTextureDepth(width, height, true),
                 .width = width,
                 .height = height};
  rlFramebufferAttach(frame.id, frame.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  rlFramebufferAttach(frame.id, frame.depth.id, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_RENDERBUFFER, 0);
  return frame;
}

// Draws a texture over the whole of a target. OpenGL keeps a texture's rows
// from the bottom up, so it's drawn with a negative height, which flips it the
// right way up.
void DrawOver(const Texture2D& texture, float width, float height) {
  DrawTexturePro(texture,
                 {0.0f, 0.0f, static_cast<float>(texture.width),
                  -static_cast<float>(texture.height)},
                 {0.0f, 0.0f, width, height}, {0.0f, 0.0f}, 0.0f, WHITE);
}

void DrawInto(const RenderTexture2D& target, const Texture2D& texture) {
  BeginTextureMode(target);
  DrawOver(texture, static_cast<float>(target.texture.width),
           static_cast<float>(target.texture.height));
  EndTextureMode();
}

}  // namespace

// raylib's own vertex shader passes the texture's coordinates on.
PostProcess::PostProcess()
    : bright_(LoadGlslFiles(nullptr, "bright.frag")),
      spread_(LoadGlslFiles(nullptr, "spread.frag")),
      combine_(LoadGlslFiles(nullptr, "combine.frag")),
      fxaa_(LoadGlslFiles(nullptr, "fxaa.frag")) {}

PostProcess::~PostProcess() {
  UnloadRenderTexture(frame_);
  for (const RenderTexture2D& half : halves_) {
    UnloadRenderTexture(half);
  }
  UnloadShader(bright_);
  UnloadShader(spread_);
  UnloadRenderTexture(picture_);
  UnloadShader(combine_);
  UnloadShader(fxaa_);
}

void PostProcess::Reshade() {
  UnloadShader(bright_);
  UnloadShader(spread_);
  UnloadShader(combine_);
  UnloadShader(fxaa_);
  bright_ = LoadGlslFiles(nullptr, "bright.frag");
  spread_ = LoadGlslFiles(nullptr, "spread.frag");
  combine_ = LoadGlslFiles(nullptr, "combine.frag");
  fxaa_ = LoadGlslFiles(nullptr, "fxaa.frag");
}

void PostProcess::Begin(const GraphicsSettings& graphics) {
  // In pixels, as a high-DPI screen has more of them than points. It's made
  // again when the window changes size.
  Begin(graphics, GetRenderWidth(), GetRenderHeight());
}

void PostProcess::Begin(const GraphicsSettings& graphics, int width,
                        int height) {
  graphics_ = graphics;
  if (frame_.texture.width != width || frame_.texture.height != height) {
    Resize(width, height);
  }
  BeginTextureMode(frame_);
}

void PostProcess::Resize(int width, int height) {
  UnloadRenderTexture(frame_);
  frame_ = LoadFrame(width, height);
  // Halving a texture with the bilinear filter averages each two by two block
  // of its pixels.
  SetTextureFilter(frame_.texture, TEXTURE_FILTER_BILINEAR);
  // Eight bits a channel, as it's past the bloom, and white is as bright as
  // the screen goes. FXAA reads it between its pixels.
  UnloadRenderTexture(picture_);
  picture_ = LoadRenderTexture(width, height);
  SetTextureFilter(picture_.texture, TEXTURE_FILTER_BILINEAR);
  for (RenderTexture2D& half : halves_) {
    width = std::max(width / 2, 1);
    height = std::max(height / 2, 1);
    UnloadRenderTexture(half);
    half = LoadFrame(width, height);
    SetTextureFilter(half.texture, TEXTURE_FILTER_BILINEAR);
  }
}

void PostProcess::End() { EndTextureMode(); }

void PostProcess::Bloom() {
  // What's bright, in a frame half the size.
  BeginShaderMode(bright_);
  DrawInto(halves_[0], frame_.texture);
  EndShaderMode();
  // Halved again and again, so that the smallest half spreads its light the
  // widest, for few pixels.
  for (int i = 1; i < kHalves; ++i) {
    DrawInto(halves_[i], halves_[i - 1].texture);
  }
  // And added back up, from the smallest, each spread as it doubles.
  BeginBlendMode(BLEND_ADDITIVE);
  BeginShaderMode(spread_);
  for (int i = kHalves - 1; i > 0; --i) {
    const Texture2D& texture = halves_[i].texture;
    const Vector2 pixel = {1.0f / static_cast<float>(texture.width),
                           1.0f / static_cast<float>(texture.height)};
    SetShaderValue(spread_, GetShaderLocation(spread_, "pixel"), &pixel,
                   SHADER_UNIFORM_VEC2);
    DrawInto(halves_[i - 1], texture);
  }
  EndShaderMode();
  EndBlendMode();
}

void PostProcess::Draw() { Show(nullptr); }

void PostProcess::DrawOnto(const RenderTexture2D& into) { Show(&into); }

void PostProcess::Show(const RenderTexture2D* into) {
  if (graphics_.bloom) {
    Bloom();
  }
  // FXAA smooths the picture as the screen would show it, so the frame and its
  // bloom go into the picture first.
  if (graphics_.antialias) {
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
  // The frame goes to the screen fitted to its points, as raylib draws in
  // points. The sea and glows leave the frame see-through, and both shaders
  // write it opaque to cover what's on screen.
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
}

void PostProcess::Combine(float width, float height) {
  BeginShaderMode(combine_);
  SetShaderValueTexture(combine_, GetShaderLocation(combine_, "bloom"),
                        halves_[0].texture);
  const float strength = graphics_.bloom ? kStrength : 0.0f;
  SetShaderValue(combine_, GetShaderLocation(combine_, "strength"), &strength,
                 SHADER_UNIFORM_FLOAT);
  DrawOver(frame_.texture, width, height);
  EndShaderMode();
}

}  // namespace nanommo
