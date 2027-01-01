#ifndef NANOMMO_CLIENT_RENDER_DEPTH_LAYER_H_
#define NANOMMO_CLIENT_RENDER_DEPTH_LAYER_H_

#include <raylib.h>

#include "client/render/uniforms.h"

namespace nanommo {

/// Depth texture of the size of the active framebuffer, for the depth of a few
/// meshes alone. Blending them where they match it blends their nearest surface
/// once, in any order of their triangles.
class DepthLayer {
 public:
  /// Texture unit that no other pass of the scene uses.
  static constexpr int kSlot = 9;

  DepthLayer() = default;
  ~DepthLayer();

  DepthLayer(const DepthLayer&) = delete;
  DepthLayer& operator=(const DepthLayer&) = delete;

  /// Clears the texture and redirects drawing to it, with the same view. False
  /// if the GPU can't.
  bool Begin();
  /// Restores the framebuffer, and binds the texture to kSlot.
  void End();

  void Shade(const Uniforms& shader) const;

 private:
  void Resize(int width, int height);

  int width_ = 0;
  int height_ = 0;
  unsigned int framebuffer_ = 0;
  unsigned int depth_ = 0;
  unsigned int outer_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_DEPTH_LAYER_H_
