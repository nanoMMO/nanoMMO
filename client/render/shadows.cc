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

// Texels per side. Half on phones and in the browser.
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
constexpr int kSize = 1024;
#else
constexpr int kSize = 2048;
#endif

// GL_TEXTURE_2D and depth comparison enums, missing in rlgl.
constexpr unsigned int kTexture2d = 0x0DE1;
constexpr unsigned int kCompareMode = 0x884C;
constexpr int kCompareToTexture = 0x884E;

// Meters. Limits of the map's half width, and the ground shown ahead with it.
constexpr float kLeastReach = 24.0f;
constexpr float kMostReach = 48.0f;
constexpr float kShown = 12.0f;
// Meters. The camera's target is a chest, this far above the ground.
constexpr float kChest = 1.2f;
// Meters along the light, enough for hills and valleys outside the map.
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
  const float flat = std::cos(kShadowSunLowest) / across;
  return {sun[0] * flat, std::sin(kShadowSunLowest), sun[2] * flat};
}

ShadowSpan SpanOf(const Camera3D& camera, float aspect) {
  const float across = std::hypot(camera.position.x - camera.target.x,
                                  camera.position.z - camera.target.z);
  const float up = camera.position.y - camera.target.y;
  const float half = 0.5f * camera.fovy * DEG2RAD;
  // Down to the lower edge of the screen, short of level.
  const float down = std::max(std::atan2(up, across) + half, 0.1f);
  const float high = std::max(up, 0.0f) + kChest;
  const float behind = std::max(across - high / std::tan(down), 0.0f);
  const float aside = high / std::sin(std::min(down, 0.5f * PI)) *
                      std::cos(half) * std::tan(half) * aspect;
  const float reach =
      std::clamp(std::hypot(behind + kShown, aside) / kShadowWhole, kLeastReach,
                 kMostReach);
  const float whole = kShadowWhole * reach;
  const float ahead =
      std::sqrt(std::max(whole * whole - aside * aside, 0.0f)) - behind;
  return {.reach = reach, .ahead = std::max(ahead, 0.0f)};
}

ShadowMap::ShadowMap()
    : size_(kSize),
      reach_(kLeastReach),
      light_(MatrixIdentity()),
      outer_view_(MatrixIdentity()) {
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
    // Also deletes the attached depth texture.
    rlUnloadFramebuffer(framebuffer_);
    framebuffer_ = 0;
    depth_ = 0;
    return;
  }
  // Hardware PCF, linear filtering of four depth comparisons.
  rlTextureParameters(depth_, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
  rlTextureParameters(depth_, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
  rlEnableTexture(depth_);
  glTexParameteri(kTexture2d, kCompareMode, kCompareToTexture);
  rlDisableTexture();
}

ShadowMap::~ShadowMap() {
  if (framebuffer_ != 0) {
    rlUnloadFramebuffer(framebuffer_);
  }
}

void ShadowMap::Begin(const Camera3D& camera, const std::array<float, 3>& sun) {
  const std::array<float, 3> cast = ShadowSun(sun);
  const Vector3 toward = {cast[0], cast[1], cast[2]};
  toward_ = toward;
  const Vector3 up = std::abs(toward.y) > 0.99f ? Vector3{0.0f, 0.0f, -1.0f}
                                                : Vector3{0.0f, 1.0f, 0.0f};
  Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  ahead.y = 0.0f;
  Vector3 middle = camera.target;
  const ShadowSpan span =
      SpanOf(camera, static_cast<float>(GetRenderWidth()) /
                         static_cast<float>(std::max(GetRenderHeight(), 1)));
  reach_ = span.reach;
  if (Vector3Length(ahead) > 0.001f) {
    middle =
        Vector3Add(middle, Vector3Scale(Vector3Normalize(ahead), span.ahead));
  }
  // Snap to texels, which avoids shimmering edges as the camera moves.
  const float texel = 2.0f * reach_ / static_cast<float>(size_);
  const Matrix turn = MatrixLookAt(Vector3Zero(), Vector3Negate(toward), up);
  Vector3 across = Vector3Transform(middle, turn);
  across.x = std::round(across.x / texel) * texel;
  across.y = std::round(across.y / texel) * texel;
  middle = Vector3Transform(across, MatrixInvert(turn));
  const Matrix view = MatrixLookAt(
      Vector3Add(middle, Vector3Scale(toward, kTowardsSun)), middle, up);
  const Matrix projection = MatrixOrtho(-reach_, reach_, -reach_, reach_, 0.0,
                                        kTowardsSun + kPastMiddle);
  light_ = MatrixMultiply(view, projection);

  // raylib doesn't restore nested framebuffers.
  rlDrawRenderBatchActive();
  outer_ = rlGetActiveFramebuffer();
  outer_width_ = outer_ != 0 ? rlGetFramebufferWidth() : GetRenderWidth();
  outer_height_ = outer_ != 0 ? rlGetFramebufferHeight() : GetRenderHeight();
  outer_view_ = rlGetMatrixModelview();
  // Unbind the map, since WebGL rejects a feedback loop.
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
  const float edge = 1.0f + reach / reach_;
  return std::abs(seen.x) <= edge && std::abs(seen.y) <= edge;
}

void ShadowMap::Shade(Shader shader, float strength) const {
  const float shown = ready() ? strength : 0.0f;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowStrength"), &shown,
                 SHADER_UNIFORM_FLOAT);
  // Set without a map too, since two sampler types can't share unit 0.
  const int slot = kSlot;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowMap"), &slot,
                 SHADER_UNIFORM_INT);
  if (!ready()) {
    return;
  }
  SetShaderValueMatrix(shader, GetShaderLocation(shader, "lightSpace"), light_);
  const float texel = 2.0f * reach_ / static_cast<float>(size_);
  SetShaderValue(shader, GetShaderLocation(shader, "shadowTexel"), &texel,
                 SHADER_UNIFORM_FLOAT);
  const float depth = kTowardsSun + kPastMiddle;
  SetShaderValue(shader, GetShaderLocation(shader, "shadowDepth"), &depth,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "shadowSun"), &toward_,
                 SHADER_UNIFORM_VEC3);
}

}  // namespace nanommo
