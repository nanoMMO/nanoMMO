#include "client/render/style.h"

#include <algorithm>
#include <cmath>

#include <raymath.h>

namespace nanommo {

namespace {

float Luma(const std::array<float, 3>& color) {
  return 0.299f * color[0] + 0.587f * color[1] + 0.114f * color[2];
}

float Eased(float from, float to, float value) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

void Set(Shader shader, const char* name, const std::array<float, 3>& value) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value.data(),
                 SHADER_UNIFORM_VEC3);
}

void Set(Shader shader, const char* name, float value) {
  SetShaderValue(shader, GetShaderLocation(shader, name), &value,
                 SHADER_UNIFORM_FLOAT);
}

}  // namespace

StyleLight LightOf(const Atmosphere& atmosphere) {
  StyleLight lights{};
  // Shade tint with some of the zenith color, normalized to a luminance of 1.
  std::array<float, 3> turned{};
  const float sky = std::max(Luma(atmosphere.zenith), 1e-3f);
  const float own = std::max(Luma(kStyle.shade), 1e-3f);
  for (int i = 0; i < 3; ++i) {
    turned[i] =
        std::lerp(kStyle.shade[i] / own,
                  std::min(atmosphere.zenith[i] / sky, 2.5f), kStyle.shade_sky);
  }
  std::array<float, 3> direct{};
  for (int i = 0; i < 3; ++i) {
    const float above = atmosphere.ambient[i] * atmosphere.sky_tint[i];
    const float below = atmosphere.ambient[i] * atmosphere.ground_tint[i] +
                        atmosphere.bounce[i];
    direct[i] = kStyle.sun * atmosphere.sunlight[i];
    lights.light[i] = direct[i] + above;
    lights.full[i] = 1.03f * (atmosphere.sunlight[i] + std::max(above, below));
  }
  const float bright = Luma(lights.light);
  // Less contrast under overcast, where most light is diffuse.
  const float cast =
      0.3f + 0.7f * Eased(0.1f, 0.45f, Luma(direct) / std::max(bright, 1e-3f));
  // Moonlight is dim, and loses part of its color.
  const float moonlit = (1.0f - Eased(0.3f, 0.75f, bright)) * kStyle.calm;
  for (int i = 0; i < 3; ++i) {
    lights.light[i] =
        std::lerp(lights.light[i], bright, moonlit) * (1.0f - 0.3f * moonlit);
    lights.shade[i] =
        lights.light[i] * std::lerp(1.0f, kStyle.shade_depth, cast) *
        std::lerp(1.0f, turned[i], kStyle.shade_turn * cast * (1.0f - moonlit));
  }
  return lights;
}

std::array<float, 3> InkOf(const Atmosphere& atmosphere, Ink ink) {
  std::array<float, 3> shown = atmosphere.inks[static_cast<std::size_t>(ink)];
  // Overcast desaturates and darkens the inks.
  const float gray = Luma(shown);
  for (float& part : shown) {
    part = std::lerp(part, gray, 0.15f * atmosphere.overcast) *
           (1.0f - 0.2f * atmosphere.overcast);
  }
  return shown;
}

Atmosphere StyledAir(Atmosphere atmosphere) {
  const float to = kStyle.inks * atmosphere.inked;
  if (to <= 0.0f) {
    return atmosphere;
  }
  // Paper color at the luminance of the original fog.
  const std::array<float, 3> paper = InkOf(atmosphere, Ink::kPaper);
  const float as_bright = std::min(
      Luma(atmosphere.sky) / std::max(Luma(paper), 1e-3f) + 0.08f, 1.0f);
  for (std::size_t i = 0; i < 3; ++i) {
    atmosphere.sky[i] =
        std::lerp(atmosphere.sky[i], paper[i] * as_bright, 0.8f * to);
  }
  return atmosphere;
}

void ShadeStyle(Shader shader, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock) {
  const StyleLight lights = LightOf(atmosphere);
  Set(shader, "styleLight", lights.light);
  Set(shader, "styleShade", lights.shade);
  Set(shader, "styleFull", lights.full);
  Set(shader, "styleSun", atmosphere.sun);
  Set(shader, "styleFrom", atmosphere.light_from.value_or(atmosphere.sun));
  Set(shader, "styleSky", atmosphere.sky);
  const Vector3 eye = camera.position;
  Set(shader, "styleEye", {eye.x, eye.y, eye.z});
  Set(shader, "styleClock", clock);
  const std::array<float, 4> print = {kStyle.inks * atmosphere.inked,
                                      kStyle.figure_inks * atmosphere.inked,
                                      kStyle.cuts, atmosphere.moon};
  SetShaderValue(shader, GetShaderLocation(shader, "stylePrint"), print.data(),
                 SHADER_UNIFORM_VEC4);
  if (print[0] <= 0.0f) {
    return;
  }
  // Screen-space up, for the vertical gradient of the print kStyle.
  const Vector3 ahead = Vector3Normalize(Vector3Subtract(camera.target, eye));
  const Vector3 up = Vector3Normalize(
      Vector3CrossProduct(Vector3CrossProduct(ahead, camera.up), ahead));
  Set(shader, "styleAhead", {ahead.x, ahead.y, ahead.z});
  const std::array<float, 4> top = {
      up.x, up.y, up.z, 1.0f / std::tan(camera.fovy * DEG2RAD / 2.0f)};
  SetShaderValue(shader, GetShaderLocation(shader, "styleTop"), top.data(),
                 SHADER_UNIFORM_VEC4);
  std::array<std::array<float, 3>, 8> inks{};
  for (std::size_t i = 0; i < inks.size(); ++i) {
    inks[i] = InkOf(atmosphere, static_cast<Ink>(i));
  }
  SetShaderValueV(shader, GetShaderLocation(shader, "styleInks"), inks.data(),
                  SHADER_UNIFORM_VEC3, static_cast<int>(inks.size()));
  SetShaderValueV(shader, GetShaderLocation(shader, "styleInksByDay"),
                  atmosphere.inks_by_day.data(), SHADER_UNIFORM_VEC3,
                  static_cast<int>(atmosphere.inks_by_day.size()));
}

}  // namespace nanommo
