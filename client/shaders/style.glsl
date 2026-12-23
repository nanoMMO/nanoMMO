// The world's looks, which the player picks in the settings. A look draws the
// surfaces with its functions, in a separate file, and a shader hands
// what it has lit to one of the functions below just before the fog. Style in
// style.h has what goes in these, and finish.glsl has what a look does to the
// whole frame.

// 0 for the game's own and 1 for flat color.
uniform int style;
// On a white surface, the light in the open and the shade's own color.
uniform vec3 styleLight;
uniform vec3 styleShade;
// The most the sun and the sky give together, past which a light is a lamp's.
uniform vec3 styleFull;
// The way to the sun or the moon.
uniform vec3 styleSun;
// Where the light comes from, which a low sun leaves higher than its disc.
uniform vec3 styleFrom;
uniform vec3 styleEye;
// 1 for a look with lines, which the grass stays bare of.
uniform float styleLined;
// In seconds.
uniform float styleClock;
// From 0 to 1, how much paint the land takes, with its figures left flat.
uniform float stylePaint;

bool Painted() {
  return stylePaint > 0.0;
}

const int kOwn = 0;
const int kFlat = 1;

// What a surface is, which a look can draw in its own way.
const float kLand = 0.0;
const float kFigure = 1.0;
const float kLeaves = 2.0;
const float kBark = 3.0;
// Ground that has climbed what stands in it, which is drawn as if it lay flat.
const float kClimbed = 4.0;
// Leaves on a wall, which are in its light and its shadows.
const float kCreeper = 5.0;

float StyleLuma(vec3 color) {
  return dot(color, vec3(0.299, 0.587, 0.114));
}

float StyleDice(vec3 p) {
  p = fract(p * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yxz + 33.33);
  return fract((p.x + p.y) * p.z);
}

// Value noise, from 0 to 1.
float StyleNoise(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(
      mix(mix(StyleDice(i), StyleDice(i + vec3(1, 0, 0)), f.x),
          mix(StyleDice(i + vec3(0, 1, 0)), StyleDice(i + vec3(1, 1, 0)), f.x),
          f.y),
      mix(mix(StyleDice(i + vec3(0, 0, 1)), StyleDice(i + vec3(1, 0, 1)), f.x),
          mix(StyleDice(i + vec3(0, 1, 1)), StyleDice(i + vec3(1, 1, 1)), f.x),
          f.y),
      f.z);
}

#ifdef BARK
#include "bark.glsl"
#endif
#include "print.glsl"
#include "flat.glsl"
#include "paint.glsl"

// The normal a look lights by, which is the shape's rounded one for flat color.
vec3 StyleFacing(vec3 facing, vec3 rounded) {
  if (style != kFlat) {
    return facing;
  }
  vec3 round = normalize(rounded);
  return dot(round, facing) < 0.0 ? -round : round;
}

// `own` is the surface's color unlit, as it is among its neighbors, `lamps`
// is the light on it that isn't the sun's or the sky's, `aglow` is what it
// shines with, `facing` is what it was lit by, `sunny` is what the shadows
// leave of the sun there, `sheen` is 1 on hair and under 0 on paper, by the
// light it lets through, and `shut` is how shut in from the sky a place that
// stands still is, from 0 to 1.
vec3 Styled(vec3 lit, vec3 own, vec3 lamps, vec3 aglow, vec3 at, vec3 anchor,
            vec3 facing, float sunny, float sheen, float shut, float kind) {
  if (style == kFlat) {
    if (Painted() && kind != kFigure) {
      return PaintSurface(own, lamps, aglow, at, facing, sunny, shut, kind);
    }
    return FlatSurface(own, lamps, aglow, at, anchor, facing, sunny, sheen,
                       kind);
  }
  return lit;
}

// How much of the fog's color a place takes, from 0 to 1. `high` is how far
// over the sea the place is and `away` how far from the camera, in meters.
float StyledFog(float fog, float high, float away) {
  if (style == kFlat) {
    return FlatFog(fog, high, away);
  }
  return fog;
}


// A blade's color as the vertex shader lit and fogged it, and its own. The
// rest is as FlatGrass takes it.
vec3 StyledGrass(vec3 shown, vec3 blade, vec4 mass, float lightly, vec3 lamps,
                 vec2 where, float fogged, vec2 placed) {
  if (style == kFlat) {
    return mix(FlatGrass(shown, blade, mass, lightly, lamps, where), shown,
               FlatFog(fogged, placed.x, placed.y));
  }
  return shown;
}

#ifdef BARK
// A log's bark over what StyledGrass gave.
vec3 StyledLog(vec3 shown, Bark bark) {
  vec3 cut = shown * 0.5;
  if (style == kFlat && Printed()) {
    cut = mix(cut, styleInks[kKey], 0.35);
  }
  return mix(shown * (1.0 + 0.1 * bark.tone + 0.14 * bark.edge), cut,
             0.85 * bark.cut);
}
#endif

// What a blade writes for its alpha, which finish.glsl reads.
float StyledGrassMark() {
  return style != kOwn && styleLined > 0.5 ? 0.25 : 1.0;
}

// The same for a surface of the world. A crown of leaves is 4% short of
// opaque, which tells the lines to keep to its outline.
// What a pixel leaves in the frame's alpha for finish.glsl, which draws no
// line inside a crown and, for a painted land, a cleaner one round a figure.
float StyledMark(float kind) {
  if (style == kOwn || styleLined < 0.5) {
    return 1.0;
  }
  return kind == kLeaves || kind == kCreeper ? 0.96
         : kind == kFigure && Painted()      ? 0.98
                                             : 1.0;
}

// How much the water hides of what's under it, which a look with lines keeps
// a tenth short of all. That tells finish.glsl to draw no folds on it.
float StyledWaterMark(float hidden) {
  return style != kOwn && styleLined > 0.5 ? min(hidden, 0.9) : hidden;
}

// `added` is the water's color times how much it hides of what's under it.
vec3 StyledWater(vec3 added, float hidden, vec3 at) {
  if (style == kFlat) {
    return FlatWater(added / hidden, at) * hidden;
  }
  return added;
}

// `clear` is the share of the sky that a ceiling of cloud leaves open.
vec3 StyledSky(vec3 sky, vec3 look, vec3 horizon, vec3 zenith, float clear) {
  if (style == kFlat) {
    return FlatSky(sky, look, horizon, zenith, clear);
  }
  return sky;
}

// A cloud's color lit, its own, and the way out of the ball it's a part of.
vec3 StyledCloud(vec3 lit, vec3 own, vec3 out_of, vec3 toward) {
  if (style == kFlat) {
    return FlatCloud(own, out_of, toward);
  }
  return lit;
}
