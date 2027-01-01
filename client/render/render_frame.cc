#include "client/render/render_frame.h"

#include <array>
#include <limits>

#include <raymath.h>
#include <rlgl.h>

#include "client/scenery/chunks.h"

namespace nanommo {

namespace {

Vector3 LightFrom(const Atmosphere& atmosphere) {
  const std::array<float, 3> from =
      atmosphere.light_from.value_or(atmosphere.sun);
  return Vector3Normalize({from[0], from[1], from[2]});
}

}  // namespace

bool RenderFrame::InView(const BoundingBox& box) const {
  return InSight(box, steady.position, view_projection, atmosphere.fog_far);
}

bool RenderFrame::InView(Vector3 at, float reach) const {
  const Vector3 room{reach, reach, reach};
  return InSight({Vector3Subtract(at, room), Vector3Add(at, room)},
                 camera.position, view_projection,
                 std::numeric_limits<float>::max());
}

void RenderFrame::Count(int draws, int triangles) const {
  work->draws += draws;
  work->triangles += triangles;
}

void RenderFrame::Count(const MeshPass::Work& drawn) const {
  Count(drawn.draws, drawn.triangles);
}

void SetFog(const Uniforms& shader, const Atmosphere& atmosphere) {
  shader.Set("fogColor", atmosphere.sky);
  shader.Set("fogNear", atmosphere.fog_near);
  shader.Set("fogFar", atmosphere.fog_far);
}

void SetAtmosphere(const Uniforms& shader, const Atmosphere& atmosphere) {
  SetFog(shader, atmosphere);
  shader.Set("zenith", atmosphere.zenith);
  shader.Set("raining", atmosphere.raining);
  shader.Set("snowed", atmosphere.snowed);
  shader.Set("sun", atmosphere.sun);
  const Vector3 from = LightFrom(atmosphere);
  shader.Set("lightFrom", from);
  shader.Set("sunlight", atmosphere.sunlight);
  shader.Set("ambient", atmosphere.ambient);
  shader.Set("wetness", atmosphere.wetness);
  shader.Set("skyTint", atmosphere.sky_tint);
  shader.Set("groundTint", atmosphere.ground_tint);
  shader.Set("bounce", atmosphere.bounce);
  shader.Set("haze", atmosphere.haze);
  shader.Set("hazeHeight", atmosphere.haze_height);
  shader.Set("seaGlow", atmosphere.sea_glow);
  shader.Set("nearShare", atmosphere.near_share);
  shader.Set("lamplight", atmosphere.lamplight);
}

Atmosphere AboveLand(Atmosphere atmosphere) {
  constexpr float kClearer = 3.2f;
  atmosphere.fog_near *= kClearer;
  atmosphere.fog_far *= kClearer;
  return atmosphere;
}

void ResetExtras() {
  constexpr std::array<float, 4> kNone{};
  rlSetVertexAttributeDefault(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT,
                              kNone.data(), RL_SHADER_ATTRIB_VEC4, 4);
}

Unblended::Unblended() {
  rlDrawRenderBatchActive();
  rlDisableColorBlend();
}

Unblended::~Unblended() {
  rlDrawRenderBatchActive();
  rlEnableColorBlend();
}

AlphaMask::AlphaMask(bool written) : written_(written) { Set(written_); }

AlphaMask::~AlphaMask() { Set(!written_); }

void AlphaMask::Set(bool written) {
  rlDrawRenderBatchActive();
  rlColorMask(true, true, true, written);
}

}  // namespace nanommo
