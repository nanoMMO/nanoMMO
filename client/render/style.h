#ifndef NANOMMO_CLIENT_RENDER_STYLE_H_
#define NANOMMO_CLIENT_RENDER_STYLE_H_

#include <array>

#include <raylib.h>

#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Look of the world, a woodblock print. The surface functions are in
/// style.glsl.
struct Style {
  /// Fraction of the direct sunlight, [0, 1].
  float sun = 0.8f;
  /// Brightness of shaded areas relative to lit ones. They blend to `shade` by
  /// shade_turn, and `shade` to the zenith color by shade_sky, [0, 1].
  float shade_depth = 0.62f;
  std::array<float, 3> shade = {0.42f, 0.36f, 0.92f};
  /// The same under a high sun, and the fraction of the hue of the shadow ink
  /// that stone and snow keep there, [0, 1].
  std::array<float, 3> shade_by_day = {0.44f, 0.46f, 0.58f};
  float stone_ink = 0.15f;
  float shade_turn = 0.42f;
  float shade_sky = 0.3f;
  /// Desaturation of the light at night, [0, 1].
  float calm = 0.5f;

  /// Outlines at depth edges, strength in [0, 1] and width in pixels at 1080p.
  float lines = 0.95f;
  float line_width = 1.25f;
  /// Outline color as a fraction of the surface's, [0, 1].
  float line_dark = 0.34f;
  /// Meters at which outlines fade to a third. They end at twice that distance.
  float line_reach = 55.0f;
  /// Threshold for lines at creases, as the change of the surface slope.
  float fold = 1.15f;
  /// Blend of the outlines to the key ink, [0, 1].
  float line_ink = 0.8f;

  /// Strength of the palette on the land and on figures, length of the hatching
  /// at shadow edges, and strength of the paper texture, [0, 1].
  float inks = 0.85f;
  float figure_inks = 0.22f;
  float cuts = 0.34f;
  float paper = 1.0f;

  /// Neutral at 1.
  float saturation = 1.1f;
  /// How much darker the corners of the frame are, [0, 1].
  float corners = 0.3f;
};

inline constexpr Style kStyle;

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

/// Light on a white surface in the sun and in the shade, and at most.
struct StyleLight {
  std::array<float, 3> light;
  std::array<float, 3> shade;
  std::array<float, 3> full;
};
StyleLight LightOf(const Atmosphere& atmosphere);

/// Blends the fog color to paper in a land with inks.
Atmosphere StyledAir(Atmosphere atmosphere);

/// Ink for the current time of day and weather.
std::array<float, 3> InkOf(const Atmosphere& atmosphere, Ink ink);

/// 1 under a high sun, down to 0 for a low one and for the moon.
float HighSun(const Atmosphere& atmosphere);

/// Ink for the shade of surfaces without a hue. Slate under a high sun, and the
/// shadow ink at other hours.
std::array<float, 3> StoneInk(const Atmosphere& atmosphere);

/// Sets the light of style.glsl alone, for what stands in another light than
/// the rest of the frame.
void LightStyle(const Uniforms& shader, const Atmosphere& atmosphere);

/// Sets the uniforms of style.glsl.
void ShadeStyle(const Uniforms& shader, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_STYLE_H_
