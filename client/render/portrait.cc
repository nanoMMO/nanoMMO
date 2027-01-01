#include "client/render/portrait.h"

#include <raylib.h>
#include <rlgl.h>

#include "client/render/finish.h"
#include "client/render/targets.h"

namespace nanommo {

namespace {

// Pixels drawn for one of the picture, along each side. portrait.frag takes the
// mean of 2x2.
constexpr int kFiner = 2;

// Of the light line round the figure, as a share of the picture's height.
constexpr float kContour = 0.0022f;

// Half of Style::line_width, which leaves the color of a thin blade.
constexpr float kLineWidth = 0.6f;

}  // namespace

Portrait::Portrait() : program_(nullptr, "portrait.frag") {}

Portrait::~Portrait() {
  UnloadRenderTexture(picture_);
  UnloadRenderTexture(model_);
}

void Portrait::Resize(int width, int height) {
  UnloadRenderTexture(picture_);
  UnloadRenderTexture(model_);
  model_ = LoadPictureWithDepth(kFiner * width, kFiner * height);
  picture_ = LoadPicture(width, height);
  SetTextureFilter(picture_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(picture_.texture, TEXTURE_WRAP_CLAMP);
}

void Portrait::Draw(const Renderer& renderer, const Figure& figure,
                    const Camera3D& camera, int width, int height) {
  if (picture_.texture.width != width || picture_.texture.height != height) {
    Resize(width, height);
  }
  BeginTextureMode(model_);
  renderer.DrawPreview(figure, camera);
  EndTextureMode();
  BeginTextureMode(picture_);
  ClearBackground(BLANK);
  rlDisableColorBlend();
  BeginShaderMode(program_.shader());
  ShadeFinish(program_, model_, camera, renderer.PreviewAir(), kLineWidth,
              0.0f);
  program_.Set("contour", kContour);
  const auto wide = static_cast<float>(width);
  const auto high = static_cast<float>(height);
  DrawTexturePro(model_.texture, {0.0f, 0.0f, kFiner * wide, -kFiner * high},
                 {0.0f, 0.0f, wide, high}, {0.0f, 0.0f}, 0.0f, WHITE);
  EndShaderMode();
  rlEnableColorBlend();
  EndTextureMode();
}

}  // namespace nanommo
