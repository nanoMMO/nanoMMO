#include "client/render/depth_layer.h"

#include <raylib.h>
#include <rlgl.h>

namespace nanommo {

DepthLayer::~DepthLayer() { Resize(0, 0); }

void DepthLayer::Resize(int width, int height) {
  if (framebuffer_ != 0) {
    // Also deletes the attached depth texture.
    rlUnloadFramebuffer(framebuffer_);
    framebuffer_ = 0;
    depth_ = 0;
  }
  width_ = width;
  height_ = height;
  if (width == 0 || height == 0) {
    return;
  }
  depth_ = rlLoadTextureDepth(width, height, false);
  framebuffer_ = rlLoadFramebuffer();
  rlFramebufferAttach(framebuffer_, depth_, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  if (!rlFramebufferComplete(framebuffer_)) {
    TraceLog(LOG_WARNING, "the GPU can't draw the depth of the faded trunks");
    rlUnloadFramebuffer(framebuffer_);
    framebuffer_ = 0;
    depth_ = 0;
  }
}

bool DepthLayer::Begin() {
  // raylib doesn't restore nested framebuffers.
  rlDrawRenderBatchActive();
  outer_ = rlGetActiveFramebuffer();
  const int width = outer_ != 0 ? rlGetFramebufferWidth() : GetRenderWidth();
  const int height = outer_ != 0 ? rlGetFramebufferHeight() : GetRenderHeight();
  // Unbind the texture, since WebGL rejects a feedback loop.
  rlActiveTextureSlot(kSlot);
  rlDisableTexture();
  rlActiveTextureSlot(0);
  if (width != width_ || height != height_) {
    Resize(width, height);
    rlEnableFramebuffer(outer_);
  }
  if (framebuffer_ == 0) {
    return false;
  }
  rlEnableFramebuffer(framebuffer_);
  rlEnableDepthMask();
  rlClearScreenBuffers();
  return true;
}

void DepthLayer::End() {
  rlDrawRenderBatchActive();
  rlEnableFramebuffer(outer_);
  rlActiveTextureSlot(kSlot);
  rlEnableTexture(depth_);
  rlActiveTextureSlot(0);
}

void DepthLayer::Shade(Shader shader) const {
  SetShaderValue(shader, GetShaderLocation(shader, "layerDepth"), &kSlot,
                 SHADER_UNIFORM_INT);
}

}  // namespace nanommo
