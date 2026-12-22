#ifndef NANOMMO_CLIENT_RENDER_STYLE_H_
#define NANOMMO_CLIENT_RENDER_STYLE_H_

#include <array>
#include <span>
#include <string_view>

#include <raylib.h>

#include "client/scenery/atmosphere.h"

namespace nanommo {

/// A look of the world, which the player picks in the settings. One is a row of
/// Styles() and, for its surfaces, functions of its own in style.glsl.
struct Style {
  /// Which of style.glsl's surfaces draws the world.
  enum class Surface { kOwn, kFlat };

  /// In the settings file.
  const char* key = "";
  /// In the settings window, in English.
  const char* name = "";
  Surface surface = Surface::kOwn;

  /// From 0 to 1, how much of the sun a surface in the light takes.
  float sun = 1.0f;
  /// The shade as a share of the light, and the color it turns to by
  /// `shade_turn`, from 0 to 1, which the sky overhead tints by `shade_sky`.
  float shade_depth = 1.0f;
  std::array<float, 3> shade = {1.0f, 1.0f, 1.0f};
  float shade_turn = 0.0f;
  float shade_sky = 0.0f;
  /// From 0 to 1, how much of its color the light gives up under a moon.
  float calm = 0.0f;

  /// From 0 to 1, how strong the lines are where the depth breaks, with their
  /// width in pixels on a frame 1080 high.
  float lines = 0.0f;
  float line_width = 1.0f;
  /// How dark a line is beside the surface it borders, from 0 to 1.
  float line_dark = 0.3f;
  /// In meters, where a line has thinned to a third, with twice as far for
  /// where it's gone.
  float line_reach = 60.0f;
  /// How sharp a fold takes a line, as the change in a face's slope.
  float fold = 1.0f;

  /// A print's part, each from 0 to 1. How far the land's colors and a
  /// figure's are pulled to the land's inks, how long the strokes are that
  /// are cut across the edge of a shade, and how much of the paper's fiber
  /// and the block's grain shows.
  float inks = 0.0f;
  float figure_inks = 0.0f;
  float cuts = 0.0f;
  float paper = 0.0f;
  /// How much of the key ink a line takes, where 0 leaves it a dark of what
  /// it borders.
  float line_ink = 0.0f;
  /// From 0 to 1, how much paint the land takes, which is wear on its
  /// surfaces, stones lit at their edges, crowns in dabs of leaves and a soft
  /// sky. Figures stay in flat color with a clean line, apart from it.
  float paint = 0.0f;
  /// What the sun's light is multiplied by.
  std::array<float, 3> sun_tint = {1.0f, 1.0f, 1.0f};
  /// The color of a line for a look that has its own, which `line_ink` takes
  /// in place of the land's key ink.
  std::array<float, 3> line_color = {0.0f, 0.0f, 0.0f};
  bool own_line = false;
  /// 1 and 0 leave the picture's colors and its contrast alone.
  float saturation = 1.0f;
  float contrast = 0.0f;

  /// Whether it does something to the whole frame, for which the post
  /// processing keeps the frame's depth.
  bool finishes() const;
};

/// A land's inks, in the order world.proto has them.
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

/// The game's own first.
std::span<const Style> Styles();

/// The game's own for a number that isn't one's place in Styles().
const Style& StyleAt(int index);

/// Its place in Styles(), or 0 for a key that isn't one's.
int StyleOf(std::string_view key);

/// What a look lights a white surface with in the open and in the shade, and
/// the most that the sun and the sky give together.
struct StyleLight {
  std::array<float, 3> light;
  std::array<float, 3> shade;
  std::array<float, 3> full;
};
StyleLight LightOf(const Style& style, const Atmosphere& atmosphere);

/// The air as a look draws it, which for a print fades to bare paper.
Atmosphere StyledAir(const Style& style, Atmosphere atmosphere);

/// A land's ink as it shows under the weather at this hour.
std::array<float, 3> InkOf(const Atmosphere& atmosphere, Ink ink);

/// For a shader that includes style.glsl.
void ShadeStyle(Shader shader, const Style& style, const Atmosphere& atmosphere,
                const Camera3D& camera, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_STYLE_H_
