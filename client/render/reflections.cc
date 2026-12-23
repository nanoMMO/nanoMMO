#include "client/render/reflections.h"

#include <algorithm>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/postprocess.h"

namespace nanommo {

namespace {

constexpr int kShare = 2;

}  // namespace

// Flipping `up` too keeps the triangle winding, and mirrors left and right.
Camera3D Mirrored(const Camera3D& camera, float height) {
  Camera3D mirrored = camera;
  mirrored.position.y = 2.0f * height - camera.position.y;
  mirrored.target.y = 2.0f * height - camera.target.y;
  mirrored.up.y = -camera.up.y;
  return mirrored;
}

// Eric Lengyel's oblique near plane.
Matrix CutBelow(const Matrix& projection, const Matrix& view, float height) {
  const Matrix back = MatrixInvert(view);
  // Planes transform by the inverse transpose.
  const Vector4 plane = {back.m1, back.m5, back.m9, back.m13 - height};
  const auto sign = [](float x) { return x < 0.0f ? -1.0f : 1.0f; };
  const Vector4 corner = {(sign(plane.x) + projection.m8) / projection.m0,
                          (sign(plane.y) + projection.m9) / projection.m5,
                          -1.0f, (1.0f + projection.m10) / projection.m14};
  const float scale = 2.0f / (plane.x * corner.x + plane.y * corner.y +
                              plane.z * corner.z + plane.w * corner.w);
  Matrix cut = projection;
  cut.m2 = plane.x * scale;
  cut.m6 = plane.y * scale;
  cut.m10 = plane.z * scale + 1.0f;
  cut.m14 = plane.w * scale;
  return cut;
}

Reflections::~Reflections() { UnloadRenderTexture(picture_); }

bool Reflections::Begin() {
  // raylib doesn't restore nested framebuffers.
  rlDrawRenderBatchActive();
  outer_ = rlGetActiveFramebuffer();
  outer_width_ = outer_ != 0 ? rlGetFramebufferWidth() : GetRenderWidth();
  outer_height_ = outer_ != 0 ? rlGetFramebufferHeight() : GetRenderHeight();
  const int width = std::max(outer_width_ / kShare, 1);
  const int height = std::max(outer_height_ / kShare, 1);
  if (width != width_ || height != height_) {
    Resize(width, height);
    rlEnableFramebuffer(outer_);
  }
  if (picture_.id == 0) {
    return false;
  }
  rlEnableFramebuffer(picture_.id);
  rlViewport(0, 0, width_, height_);
  rlEnableDepthMask();
  return true;
}

void Reflections::End() {
  rlDrawRenderBatchActive();
  rlEnableFramebuffer(outer_);
  rlViewport(0, 0, outer_width_, outer_height_);
}

void Reflections::Resize(int width, int height) {
  UnloadRenderTexture(picture_);
  width_ = width;
  height_ = height;
  picture_ = LoadFrame(width, height);
  if (!rlFramebufferComplete(picture_.id)) {
    TraceLog(LOG_WARNING, "the GPU can't draw the water's reflections");
    UnloadRenderTexture(picture_);
    picture_ = {};
    return;
  }
  SetTextureFilter(picture_.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureWrap(picture_.texture, TEXTURE_WRAP_CLAMP);
}

}  // namespace nanommo
