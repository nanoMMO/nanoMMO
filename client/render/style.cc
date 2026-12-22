#include "client/render/style.h"

#include <algorithm>
#include <cmath>

#include <raymath.h>

#include "client/i18n/translations.h"

namespace nanommo {

namespace {

// The game's color by night, which the shade of flat color turns to.
constexpr std::array<float, 3> kViolet = {0.42f, 0.36f, 0.92f};

// Wine, for the shade of a painted afternoon.
constexpr std::array<float, 3> kWine = {0.62f, 0.36f, 0.68f};

constexpr std::array<Style, 5> kStyles = {{
    {.key = "original", .name = N_("Original")},
    {.key = "flat",
     .name = N_("Flat color"),
     .surface = Style::Surface::kFlat,
     .sun = 0.8f,
     .shade_depth = 0.7f,
     .shade = kViolet,
     .shade_turn = 0.42f,
     .shade_sky = 0.3f,
     .calm = 0.5f,
     .saturation = 1.06f},
    {.key = "inked",
     .name = N_("Flat color with lines"),
     .surface = Style::Surface::kFlat,
     .sun = 0.8f,
     .shade_depth = 0.7f,
     .shade = kViolet,
     .shade_turn = 0.42f,
     .shade_sky = 0.3f,
     .calm = 0.5f,
     .lines = 0.9f,
     .line_width = 1.1f,
     .line_dark = 0.34f,
     .line_reach = 45.0f,
     .fold = 1.15f,
     .saturation = 1.06f},
    {.key = "print",
     .name = N_("Woodblock print"),
     .surface = Style::Surface::kFlat,
     .sun = 0.8f,
     .shade_depth = 0.7f,
     .shade = kViolet,
     .shade_turn = 0.42f,
     .shade_sky = 0.3f,
     .calm = 0.5f,
     .lines = 0.95f,
     .line_width = 1.25f,
     .line_dark = 0.34f,
     .line_reach = 55.0f,
     .fold = 1.15f,
     .inks = 0.85f,
     .figure_inks = 0.22f,
     .cuts = 0.34f,
     .paper = 1.0f,
     .line_ink = 0.8f,
     .saturation = 1.1f},
    {.key = "painted",
     .name = N_("Painted"),
     .surface = Style::Surface::kFlat,
     .sun = 0.95f,
     .shade_depth = 0.55f,
     .shade = kWine,
     .shade_turn = 0.64f,
     .shade_sky = 0.12f,
     .calm = 0.4f,
     .lines = 0.85f,
     .line_width = 0.9f,
     .line_dark = 0.3f,
     .line_reach = 30.0f,
     .fold = 1.2f,
     .line_ink = 0.75f,
     .paint = 1.0f,
     .sun_tint = {1.17f, 1.0f, 0.8f},
     .line_color = {0.2f, 0.09f, 0.07f},
     .own_line = true,
     .saturation = 1.15f,
     .contrast = 0.12f},
}};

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

bool Style::finishes() const {
  return lines > 0.0f || saturation != 1.0f || contrast != 0.0f || paper > 0.0f;
}

std::span<const Style> Styles() { return kStyles; }

const Style& StyleAt(int index) {
  return kStyles[index >= 0 && index < static_cast<int>(kStyles.size()) ? index
                                                                        : 0];
}

int StyleOf(std::string_view key) {
  const auto found = std::ranges::find(kStyles, key, &Style::key);
  return found != kStyles.end()
             ? static_cast<int>(std::distance(kStyles.begin(), found))
             : 0;
}

StyleLight LightOf(const Style& style, const Atmosphere& atmosphere) {
  StyleLight lights{};
  // The look's own color for the shade, a little of the sky's in it, at the
  // brightness of white.
  std::array<float, 3> turned{};
  const float sky = std::max(Luma(atmosphere.zenith), 1e-3f);
  const float own = std::max(Luma(style.shade), 1e-3f);
  for (int i = 0; i < 3; ++i) {
    turned[i] =
        std::lerp(style.shade[i] / own,
                  std::min(atmosphere.zenith[i] / sky, 2.5f), style.shade_sky);
  }
  std::array<float, 3> direct{};
  for (int i = 0; i < 3; ++i) {
    const float above = atmosphere.ambient[i] * atmosphere.sky_tint[i];
    const float below = atmosphere.ambient[i] * atmosphere.ground_tint[i] +
                        atmosphere.bounce[i];
    direct[i] = style.sun * style.sun_tint[i] * atmosphere.sunlight[i];
    lights.light[i] = direct[i] + above;
    lights.full[i] = 1.03f * (atmosphere.sunlight[i] + std::max(above, below));
  }
  const float bright = Luma(lights.light);
  // Under a ceiling of cloud little of the light is the sun's own, which
  // leaves the shade close to the light and close to its color.
  const float cast =
      0.3f + 0.7f * Eased(0.1f, 0.45f, Luma(direct) / std::max(bright, 1e-3f));
  // A moon's light is dim and blue, and gives up some of both.
  const float moonlit = (1.0f - Eased(0.3f, 0.75f, bright)) * style.calm;
  for (int i = 0; i < 3; ++i) {
    lights.light[i] =
        std::lerp(lights.light[i], bright, moonlit) * (1.0f - 0.3f * moonlit);
    lights.shade[i] =
        lights.light[i] * std::lerp(1.0f, style.shade_depth, cast) *
        std::lerp(1.0f, turned[i], style.shade_turn * cast * (1.0f - moonlit));
  }
  return lights;
}

std::array<float, 3> InkOf(const Atmosphere& atmosphere, Ink ink) {
  std::array<float, 3> shown = atmosphere.inks[static_cast<std::size_t>(ink)];
  // Under a ceiling of cloud a print is grayer and a little darker.
  const float gray = Luma(shown);
  for (float& part : shown) {
    part = std::lerp(part, gray, 0.4f * atmosphere.overcast) *
           (1.0f - 0.12f * atmosphere.overcast);
  }
  return shown;
}

Atmosphere StyledAir(const Style& style, Atmosphere atmosphere) {
  const float to = style.inks * atmosphere.inked;
  if (to <= 0.0f) {
    return atmosphere;
  }
  // The mist and the foot of the sky are the paper, as bright as the air
  // was.
  const std::array<float, 3> paper = InkOf(atmosphere, Ink::kPaper);
  const float as_bright = std::min(
      Luma(atmosphere.sky) / std::max(Luma(paper), 1e-3f) + 0.08f, 1.0f);
  for (std::size_t i = 0; i < 3; ++i) {
    atmosphere.sky[i] =
        std::lerp(atmosphere.sky[i], paper[i] * as_bright, 0.8f * to);
  }
  return atmosphere;
}

void ShadeStyle(Shader shader, const Style& style, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock) {
  const int surface = static_cast<int>(style.surface);
  SetShaderValue(shader, GetShaderLocation(shader, "style"), &surface,
                 SHADER_UNIFORM_INT);
  if (style.surface == Style::Surface::kOwn) {
    return;
  }
  const StyleLight lights = LightOf(style, atmosphere);
  Set(shader, "styleLight", lights.light);
  Set(shader, "styleShade", lights.shade);
  Set(shader, "styleFull", lights.full);
  Set(shader, "styleSun", atmosphere.sun);
  Set(shader, "styleFrom", atmosphere.light_from.value_or(atmosphere.sun));
  Set(shader, "styleSky", atmosphere.sky);
  const Vector3 eye = camera.position;
  Set(shader, "styleEye", {eye.x, eye.y, eye.z});
  Set(shader, "styleLined", style.lines > 0.0f ? 1.0f : 0.0f);
  Set(shader, "styleClock", clock);
  Set(shader, "stylePaint", style.paint);
  const std::array<float, 4> print = {style.inks * atmosphere.inked,
                                      style.figure_inks * atmosphere.inked,
                                      style.cuts, atmosphere.moon};
  SetShaderValue(shader, GetShaderLocation(shader, "stylePrint"), print.data(),
                 SHADER_UNIFORM_VEC4);
  if (print[0] <= 0.0f) {
    return;
  }
  // Where the top of the picture is, for what a print wipes down from it.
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
