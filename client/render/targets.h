#ifndef NANOMMO_CLIENT_RENDER_TARGETS_H_
#define NANOMMO_CLIENT_RENDER_TARGETS_H_

#include <raylib.h>

namespace nanommo {

/// RGBA8 render target without the depth buffer of LoadRenderTexture(), which
/// takes as much memory as the picture. For 2D drawing.
RenderTexture2D LoadPicture(int width, int height);

/// The same with the depth in a texture, for shaders that read it.
RenderTexture2D LoadPictureWithDepth(int width, int height);

enum class FrameDepth { kNone, kBuffer, kTexture };

/// RGBA16F render target.
RenderTexture2D LoadFrame(int width, int height,
                          FrameDepth depth = FrameDepth::kBuffer);

/// Height in pixels of what is drawn to, a render target or the window.
int TargetHeight();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TARGETS_H_
