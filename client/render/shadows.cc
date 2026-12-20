#include "client/render/shadows.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <raymath.h>
#include <rlgl.h>

extern "C" void glTexParameteri(unsigned int target, unsigned int name,
                                int value);

namespace nanommo {

namespace {

// Texels along each side. A browser's or a phone's GPU draws half as many
// each way, a quarter of the work. The world's shader blends its reads over
// several centimetres, which a finer map would leave as grain.
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
constexpr int kSize = 1024;
#else
constexpr int kSize = 2048;
#endif

// From OpenGL, which raylib links but whose depth comparison it leaves out.
constexpr unsigned int kTexture2d = 0x0DE1;
constexpr unsigned int kCompareMode = 0x884C;
constexpr int kCompareToTexture = 0x884E;

// In metres, half the side of the square the map covers, across the sun's
// view, which makes a texel 2.1 centimetres wide at 2048. Its middle is
// ahead of what the camera looks at, along the ground, as the camera sees
// more of the world ahead of the player than behind.
constexpr float kReach = 22.0f;
constexpr float kAhead = 14.0f;
// In metres along the sun's light, from the middle of the square. The map
// starts this far towards the sun, so that a hill or a tree up there still
// shades the square, and it ends this far past it, below the valleys a low
// sun lights across the square. The shadows' sun is 27° up at the lowest
// (ShadowSun), which takes the start 90 m up and the square's 44 m across
// 97 m of ground along the light.
constexpr float kTowardsSun = 200.0f;
constexpr float kPastMiddle = 150.0f;

}  // namespace

std::array<float, 3> ShadowSun(const std::array<float, 3>& sun) {
  const float across = std::hypot(sun[0], sun[2]);
  const float length = std::hypot(across, sun[1]);
  if (length <= 0.0f) {
    return {0.0f, 1.0f, 0.0f};
  }
  const float height = std::asin(std::clamp(sun[1] / length, -1.0f, 1.0f));
  if (height >= kShadowSunLowest) {
    return {sun[0] / length, sun[1] / length, sun[2] / length};
  }
  // Straight overhead's the one way without a way across, and that's high.
  const float flat = std::cos(kShadowSunLowest) / across;
  return {sun[0] * flat, std::sin(kShadowSunLowest), sun[2] * flat};
}

ShadowMap::ShadowMap()
    : size_(kSize), light_(MatrixIdentity()), outer_view_(MatrixIdentity()) {
  // A texture of depths, which raylib loads for a frame buffer, with no
  // colour to go with it, as the depth is what the world's shader reads.
  depth_ = rlLoadTextureDepth(size_, size_, false);
  if (depth_ == 0) {
    return;
  }
  framebuffer_ = rlLoadFramebuffer();
  if (framebuffer_ == 0) {
    rlUnloadTexture(depth_);
    depth_ = 0;
    return;
  }
  rlFramebufferAttach(framebuffer_, depth_, RL_ATTACHMENT_DEPTH,
                      RL_ATTACHMENT_TEXTURE2D, 0);
  if (!rlFramebufferComplete(framebuffer_)) {
    TraceLog(LOG_WARNING, "the GPU can't draw the sun's shadow map");
    // Which unloads the depth texture with it.
    rlUnloadFramebuffer(framebuffer_);
    framebuffer_ = 0;
    depth_ = 0;
    return;
  }
  // Read through a shadow sampler, the GPU compares the four texels around
  // a point with its depth and blends the answers, which smooths an edge
  // across a texel for the price of one read.
  rlTextureParameters(depth_, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
  rlTextureParameters(depth_, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
  rlEnableTexture(depth_);
  glTexParameteri(kTexture2d, kCompareMode, kCompareToTexture);
  rlDisableTexture();
}

// raylib unloads the depth texture with the frame buffer it's attached to.
ShadowMap::~ShadowMap() {
  if (framebuffer_ != 0) {
    rlUnloadFramebuffer(framebuffer_);
  }
}

void ShadowMap::Begin(const Camera3D& camera, const std::array<float, 3>& sun) {
  const std::array<float, 3> cast = ShadowSun(sun);
  const Vector3 toward = {cast[0], cast[1], cast[2]};
  toward_ = toward;
  // Up in the sun's view is up in the world, or north, for a sun overhead.
  const Vector3 up = std::abs(toward.y) > 0.99f ? Vector3{0.0f, 0.0f, -1.0f}
                                                : Vector3{0.0f, 1.0f, 0.0f};
  Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  ahead.y = 0.0f;
  Vector3 middle = camera.target;
  if (Vector3Length(ahead) > 0.001f) {
    middle = Vector3Add(middle, Vector3Scale(Vector3Normalize(ahead), kAhead));
  }
  // The middle moved onto a texel's corner, across the sun's view. Then each
  // texel covers the same patch of the world from one frame to the next,
  // and a shadow's edge doesn't crawl as the player walks.
  const float texel = 2.0f * kReach / static_cast<float>(size_);
  const Matrix turn = MatrixLookAt(Vector3Zero(), Vector3Negate(toward), up);
  Vector3 across = Vector3Transform(middle, turn);
  across.x = std::round(across.x / texel) * texel;
  across.y = std::round(across.y / texel) * texel;
  middle = Vector3Transform(across, MatrixInvert(turn));
  const Matrix view = MatrixLookAt(
      Vector3Add(middle, Vector3Scale(toward, kTowardsSun)), middle, up);
  const Matrix projection = MatrixOrtho(-kReach, kReach, -kReach, kReach, 0.0,
                                        kTowardsSun + kPastMiddle);
  light_ = MatrixMultiply(view, projection);

  // The world is drawn inside a frame of the post-processing's, which raylib
  // keeps no stack of, so we note it to come back to.
  rlDrawRenderBatchActive();
  outer_ = rlGetActiveFramebuffer();
  outer_width_ = outer_ != 0 ? rlGetFramebufferWidth() : GetRenderWidth();
  outer_height_ = outer_ != 0 ? rlGetFramebufferHeight() : GetRenderHeight();
  outer_view_ = rlGetMatrixModelview();
  // Unbound while we draw into it, as WebGL refuses a draw whose shader could
  // read the texture it writes to.
  rlActiveTextureSlot(kSlot);
  rlDisableTexture();
  rlActiveTextureSlot(0);
  rlEnableFramebuffer(framebuffer_);
  rlViewport(0, 0, size_, size_);
  rlEnableDepthMask();
  rlClearScreenBuffers();
  rlMatrixMode(RL_PROJECTION);
  rlPushMatrix();
  rlLoadIdentity();
  rlMultMatrixf(MatrixToFloatV(projection).v);
  rlMatrixMode(RL_MODELVIEW);
  rlLoadIdentity();
  rlMultMatrixf(MatrixToFloatV(view).v);
  rlEnableDepthTest();
}

void ShadowMap::End() {
  rlDrawRenderBatchActive();
  rlMatrixMode(RL_PROJECTION);
  rlPopMatrix();
  rlMatrixMode(RL_MODELVIEW);
  rlLoadIdentity();
  rlMultMatrixf(MatrixToFloatV(outer_view_).v);
  rlDisableDepthTest();
  rlEnableFramebuffer(outer_);
  rlViewport(0, 0, outer_width_, outer_height_);
  rlActiveTextureSlot(kSlot);
  rlEnableTexture(depth_);
  rlActiveTextureSlot(0);
}

bool ShadowMap::Covers(Vector3 at, float reach) const {
  const Vector3 seen = Vector3Transform(at, light_);
  const float edge = 1.0f + reach / kReach;
  return std::abs(seen.x) <= edge && std::abs(seen.y) <= edge;
}

void ShadowMap::Shade(Shader shader, float strength) const {
  const float shown = ready() ? strength : 0.0f;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowStrength"), &shown,
                 SHADER_UNIFORM_FLOAT);
  // Its own slot even without a map, as the GPU refuses to draw with a
  // shadow sampler on the slot of the shader's other texture.
  const int slot = kSlot;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowMap"), &slot,
                 SHADER_UNIFORM_INT);
  if (!ready()) {
    return;
  }
  SetShaderValueMatrix(shader, GetShaderLocation(shader, "lightSpace"), light_);
  const float texel = 2.0f * kReach / static_cast<float>(size_);
  SetShaderValue(shader, GetShaderLocation(shader, "shadowTexel"), &texel,
                 SHADER_UNIFORM_FLOAT);
  const float depth = kTowardsSun + kPastMiddle;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowDepth"), &depth,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "shadowSun"), &toward_,
                 SHADER_UNIFORM_VEC3);
}

void ShadowMap::Cast(Shader shader, bool casting) {
  const float value = casting ? 1.0f : 0.0f;
  SetShaderValue(shader, GetShaderLocation(shader, "casting"), &value,
                 SHADER_UNIFORM_FLOAT);
}

}  // namespace nanommo
