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

}  // namespace

float HighSun(const Atmosphere& atmosphere) {
  const auto& [x, y, z] = atmosphere.sun;
  const float length = std::max(std::hypot(x, y, z), 1e-3f);
  return Eased(0.2f, 0.5f, y / length) * (1.0f - atmosphere.moon);
}

StyleLight LightOf(const Atmosphere& atmosphere) {
  StyleLight lights{};
  // Shade tint with some of the zenith color, normalized to a luminance of 1.
  std::array<float, 3> turned{};
  const float sky = std::max(Luma(atmosphere.zenith), 1e-3f);
  const float own = std::max(Luma(kStyle.shade), 1e-3f);
  const float own_by_day = std::max(Luma(kStyle.shade_by_day), 1e-3f);
  const float high = HighSun(atmosphere);
  for (int i = 0; i < 3; ++i) {
    const float hue = std::lerp(kStyle.shade[i] / own,
                                kStyle.shade_by_day[i] / own_by_day, high);
    turned[i] = std::lerp(hue, std::min(atmosphere.zenith[i] / sky, 2.5f),
                          kStyle.shade_sky);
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
  // Moonlight is dim, with part of the color gone.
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
  // White under the clouds of a storm.
  constexpr std::array<float, 3> kStormy = {0.88f, 0.98f, 1.1f};
  std::array<float, 3> shown = atmosphere.inks[static_cast<std::size_t>(ink)];
  // Overcast desaturates and darkens the inks. Rain does more of it by day, and
  // turns them bluer.
  const float gloom = atmosphere.gloom * (1.0f - atmosphere.moon);
  const float gray = Luma(shown);
  const float dull = 0.15f * atmosphere.overcast + 0.25f * gloom;
  const float left = 1.0f - 0.2f * atmosphere.overcast - 0.1f * gloom;
  for (std::size_t i = 0; i < shown.size(); ++i) {
    shown[i] = std::lerp(shown[i], gray, dull) * left *
               std::lerp(1.0f, kStormy[i], gloom);
  }
  return shown;
}

std::array<float, 3> StoneInk(const Atmosphere& atmosphere) {
  constexpr std::array<float, 3> kSlate = {0.97f, 1.0f, 1.1f};
  std::array<float, 3> ink = InkOf(atmosphere, Ink::kShadow);
  const float gray = Luma(ink);
  const float turn = (1.0f - kStyle.stone_ink) * HighSun(atmosphere);
  for (std::size_t i = 0; i < ink.size(); ++i) {
    ink[i] = std::lerp(ink[i], gray * kSlate[i], turn);
  }
  return ink;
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

void LightStyle(const Uniforms& shader, const Atmosphere& atmosphere) {
  const StyleLight lights = LightOf(atmosphere);
  shader.Set("styleLight", lights.light);
  shader.Set("styleShade", lights.shade);
  shader.Set("styleFull", lights.full);
}

void ShadeStyle(const Uniforms& shader, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock) {
  LightStyle(shader, atmosphere);
  shader.Set("styleSun", atmosphere.sun);
  shader.Set("styleFrom", atmosphere.light_from.value_or(atmosphere.sun));
  shader.Set("styleSky", atmosphere.sky);
  const Vector3 eye = camera.position;
  shader.Set("styleEye", eye);
  shader.Set("styleClock", clock);
  shader.Set("styleSoft", std::max(atmosphere.overcast, atmosphere.veil));
  // Silver pools fade with the moon near the horizon, where dawn is in the inks
  // already.
  const Vector2 pools = {
      atmosphere.pools * (1.0f - atmosphere.overcast) *
          (1.0f - atmosphere.moon),
      atmosphere.moon * Eased(0.04f, 0.28f, atmosphere.sun[1])};
  shader.Set("stylePools", pools);
  const std::array<float, 4> print = {kStyle.inks * atmosphere.inked,
                                      kStyle.figure_inks * atmosphere.inked,
                                      kStyle.cuts, atmosphere.moon};
  shader.Set("stylePrint", print);
  if (print[0] <= 0.0f) {
    return;
  }
  // Screen-space up, for the vertical gradient of the print kStyle.
  const Vector3 ahead = Vector3Normalize(Vector3Subtract(camera.target, eye));
  const Vector3 up = Vector3Normalize(
      Vector3CrossProduct(Vector3CrossProduct(ahead, camera.up), ahead));
  shader.Set("styleAhead", ahead);
  const std::array<float, 4> top = {
      up.x, up.y, up.z, 1.0f / std::tan(camera.fovy * DEG2RAD / 2.0f)};
  shader.Set("styleTop", top);
  shader.Set("styleStone", StoneInk(atmosphere));
  std::array<std::array<float, 3>, 8> inks{};
  for (std::size_t i = 0; i < inks.size(); ++i) {
    inks[i] = InkOf(atmosphere, static_cast<Ink>(i));
  }
  shader.SetAll("styleInks", inks);
  shader.SetAll("styleInksByDay", atmosphere.inks_by_day);
}

}  // namespace nanommo
