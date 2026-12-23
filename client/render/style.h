#ifndef NANOMMO_CLIENT_RENDER_STYLE_H_
#define NANOMMO_CLIENT_RENDER_STYLE_H_

#include <array>
#include <span>
#include <string_view>

#include <raylib.h>

#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Visual style of the world, selected in the settings. A row in Styles(), with
/// surface functions in style.glsl.
struct Style {
  /// Surface shading in style.glsl. kOwn is the standard shading.
  enum class Surface { kOwn, kFlat };

  /// Identifier in the settings file.
  const char* key = "";
  /// English name for the settings window.
  const char* name = "";
  Surface surface = Surface::kOwn;

  /// Fraction of the direct sunlight, [0, 1].
  float sun = 1.0f;
  /// Brightness of shaded areas relative to lit ones. They blend to `shade` by
  /// shade_turn, and `shade` to the zenith color by shade_sky, [0, 1].
  float shade_depth = 1.0f;
  std::array<float, 3> shade = {1.0f, 1.0f, 1.0f};
  float shade_turn = 0.0f;
  float shade_sky = 0.0f;
  /// Desaturation of the light at night, [0, 1].
  float calm = 0.0f;

  /// Outlines at depth edges, strength in [0, 1] and width in pixels at 1080p.
  float lines = 0.0f;
  float line_width = 1.0f;
  /// Outline color as a fraction of the surface's, [0, 1].
  float line_dark = 0.3f;
  /// Meters at which outlines fade to a third. They end at twice that distance.
  float line_reach = 60.0f;
  /// Threshold for lines at creases, as the change of the surface slope.
  float fold = 1.0f;

  /// Print style, [0, 1]. Strength of the palette on the land and on figures,
  /// length of the hatching at shadow edges, and strength of the paper texture.
  float inks = 0.0f;
  float figure_inks = 0.0f;
  float cuts = 0.0f;
  float paper = 0.0f;
  /// Blend of the outlines to the key ink. 0 darkens the surface color instead.
  float line_ink = 0.0f;
  /// Painted style of the land, [0, 1], with worn surfaces, lit edges, leaf
  /// dabs and a soft sky. Figures keep flat colors.
  float paint = 0.0f;
  /// Multiplied with the sunlight.
  std::array<float, 3> sun_tint = {1.0f, 1.0f, 1.0f};
  /// Outline color that replaces the land's key ink if own_line is set.
  std::array<float, 3> line_color = {0.0f, 0.0f, 0.0f};
  bool own_line = false;
  /// Neutral at 1 and 0.
  float saturation = 1.0f;
  float contrast = 0.0f;

  /// Whether finish.glsl is used, which needs the frame's depth texture.
  bool finishes() const;
};

/// Same order as in world.Inks.
enum class Ink {
  kPaper,
  kKey,
  kGround,
  kEarth,
  kFoliage,
  kShadow,
  kAccent,
  kSky
};

/// The standard style is at index 0.
std::span<const Style> Styles();

/// The standard style for an invalid index.
const Style& StyleAt(int index);

/// Index into Styles(), or 0 for an unknown key.
int StyleOf(std::string_view key);

/// Light on a white surface in the sun and in the shade, and at most.
struct StyleLight {
  std::array<float, 3> light;
  std::array<float, 3> shade;
  std::array<float, 3> full;
};
StyleLight LightOf(const Style& style, const Atmosphere& atmosphere);

/// Blends the fog color to paper for the print style.
Atmosphere StyledAir(const Style& style, Atmosphere atmosphere);

/// Ink for the current time of day and weather.
std::array<float, 3> InkOf(const Atmosphere& atmosphere, Ink ink);

/// Sets the uniforms of style.glsl.
void ShadeStyle(Shader shader, const Style& style, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_STYLE_H_
