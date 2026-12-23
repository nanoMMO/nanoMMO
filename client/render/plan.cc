#include "client/render/plan.h"

#include <cmath>

#include <rlgl.h>

namespace nanommo {

Plan::Plan(int pixels, float across, int pictures, int format)
    : pixels_(pixels), across_(across), pictures_(pictures) {
  framebuffer_ = rlLoadFramebuffer();
  if (framebuffer_ == 0) {
    return;
  }
  for (int i = 0; i < pictures_; ++i) {
    textures_[i] = rlLoadTexture(nullptr, pixels_, pixels_, format, 1);
    for (const int filter : {RL_TEXTURE_MIN_FILTER, RL_TEXTURE_MAG_FILTER}) {
      rlTextureParameters(textures_[i], filter, RL_TEXTURE_FILTER_LINEAR);
    }
    for (const int wrap : {RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_T}) {
      rlTextureParameters(textures_[i], wrap, RL_TEXTURE_WRAP_CLAMP);
    }
    rlFramebufferAttach(framebuffer_, textures_[i],
                        RL_ATTACHMENT_COLOR_CHANNEL0 + i,
                        RL_ATTACHMENT_TEXTURE2D, 0);
  }
  if (!rlFramebufferComplete(framebuffer_)) {
    TraceLog(LOG_WARNING, "the GPU can't draw a plan of the land");
    rlUnloadFramebuffer(framebuffer_);
    framebuffer_ = 0;
    return;
  }
  corners_ = rlLoadVertexArray();
}

Plan::~Plan() {
  for (const unsigned int texture : textures_) {
    if (texture != 0) {
      rlUnloadTexture(texture);
    }
  }
  if (framebuffer_ != 0) {
    rlUnloadFramebuffer(framebuffer_);
    rlUnloadVertexArray(corners_);
  }
}

void Plan::Begin(Vector2 middle) {
  // Snap to texels, which avoids shimmering as the camera moves.
  const float pixel = across_ / static_cast<float>(pixels_);
  middle_ = {std::round(middle.x / pixel) * pixel,
             std::round(middle.y / pixel) * pixel};
  // raylib doesn't restore nested framebuffers.
  rlDrawRenderBatchActive();
  outer_ = rlGetActiveFramebuffer();
  outer_width_ = outer_ != 0 ? rlGetFramebufferWidth() : GetRenderWidth();
  outer_height_ = outer_ != 0 ? rlGetFramebufferHeight() : GetRenderHeight();
  rlEnableFramebuffer(framebuffer_);
  rlActiveDrawBuffers(pictures_);
  rlViewport(0, 0, pixels_, pixels_);
  rlDisableDepthTest();
}

void Plan::End() {
  rlDrawRenderBatchActive();
  rlEnableFramebuffer(outer_);
  rlViewport(0, 0, outer_width_, outer_height_);
}

void Plan::Fill(Shader shader) const {
  rlDrawRenderBatchActive();
  rlDisableColorBlend();
  rlEnableShader(shader.id);
  rlEnableVertexArray(corners_);
  rlDrawVertexArray(0, 3);
  rlDisableVertexArray();
  rlDisableShader();
  rlEnableColorBlend();
}

void Plan::DrawSquares(Shader shader, int squares) const {
  constexpr int kCorners = 6;
  rlDisableBackfaceCulling();
  rlEnableShader(shader.id);
  rlEnableVertexArray(corners_);
  rlDrawVertexArrayInstanced(0, kCorners, squares);
  rlDisableVertexArray();
  rlDisableShader();
  rlEnableBackfaceCulling();
}

void Plan::Bind(int picture, int slot) const {
  rlActiveTextureSlot(slot);
  rlEnableTexture(textures_[picture]);
  rlActiveTextureSlot(0);
}

}  // namespace nanommo
