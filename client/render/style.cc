#include "client/render/style.h"

#include <algorithm>
#include <cmath>

#include "client/i18n/translations.h"

namespace nanommo {

namespace {

// The game's color by night, which the shade of flat color turns to.
constexpr std::array<float, 3> kViolet = {0.42f, 0.36f, 0.92f};

constexpr std::array<Style, 3> kStyles = {{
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
  return lines > 0.0f || saturation != 1.0f || contrast != 0.0f;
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
    direct[i] = style.sun * atmosphere.sunlight[i];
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

void ShadeStyle(Shader shader, const Style& style, const Atmosphere& atmosphere,
                Vector3 eye, float clock) {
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
  Set(shader, "styleSky", atmosphere.sky);
  Set(shader, "styleEye", {eye.x, eye.y, eye.z});
  Set(shader, "styleLined", style.lines > 0.0f ? 1.0f : 0.0f);
  Set(shader, "styleClock", clock);
}

}  // namespace nanommo
