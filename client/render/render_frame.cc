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

void SetFog(Shader shader, const Atmosphere& atmosphere) {
  SetShaderValue(shader, GetShaderLocation(shader, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "fogNear"),
                 &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "fogFar"),
                 &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
}

void SetAtmosphere(Shader shader, const Atmosphere& atmosphere) {
  SetFog(shader, atmosphere);
  SetShaderValue(shader, GetShaderLocation(shader, "zenith"),
                 atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "raining"),
                 &atmosphere.raining, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "snowed"),
                 atmosphere.snowed.data(), SHADER_UNIFORM_VEC4);
  SetShaderValue(shader, GetShaderLocation(shader, "sun"),
                 atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  const Vector3 from = LightFrom(atmosphere);
  SetShaderValue(shader, GetShaderLocation(shader, "lightFrom"), &from,
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "sunlight"),
                 atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "ambient"),
                 atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "wetness"),
                 &atmosphere.wetness, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "skyTint"),
                 atmosphere.sky_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "groundTint"),
                 atmosphere.ground_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "bounce"),
                 atmosphere.bounce.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "haze"), &atmosphere.haze,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "hazeHeight"),
                 &atmosphere.haze_height, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "seaGlow"),
                 atmosphere.sea_glow.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "nearShare"),
                 atmosphere.near_share.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "lamplight"),
                 &atmosphere.lamplight, SHADER_UNIFORM_FLOAT);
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
