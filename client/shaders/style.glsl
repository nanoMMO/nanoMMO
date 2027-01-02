// The look of the world. flat.glsl has the surfaces, print.glsl the inks of a
// land, and finish.glsl the lines and the paper of the whole frame. The values
// come from Style in style.h.

// On a white surface, the light in the open and the shade's color.
uniform vec3 styleLight;
uniform vec3 styleShade;
// The most the sun and the sky give together, past which a light is a lamp's.
uniform vec3 styleFull;
// The way to the sun or the moon.
uniform vec3 styleSun;
// Where the light comes from, which a low sun leaves higher than the disc.
uniform vec3 styleFrom;
uniform vec3 styleEye;
// In seconds.
uniform float styleClock;
// How far clouds or mist spread the light over the sky, from 0 to 1.
uniform float styleSoft;
// How far light and shade are apart under broken clouds, from 0 to 1, by day and
// by moonlight.
uniform vec2 stylePools;

// What a surface is.
const float kLand = 0.0;
const float kFigure = 1.0;
const float kLeaves = 2.0;
const float kBark = 3.0;
// Ground that has climbed what stands in it, which is drawn as if it lay flat.
const float kClimbed = 4.0;
// Leaves on a wall, which are in the light and the shadows of it.
const float kCreeper = 5.0;
// Snow on leaves.
const float kSnowed = 6.0;

float StyleLuma(vec3 color) {
  return dot(color, vec3(0.299, 0.587, 0.114));
}

// From 0 in the open to 1 in a room.
float styleIndoors = 0.0;
// How cold the shade of a room is, from 0 in the reach of the torches or by day
// to 1 in a corner at night.
float styleCold = 0.0;

// The light in the shade, which is violet from the sky outdoors. A room is in
// the shade as a whole, and would be violet all over.
vec3 StyleShade() {
  vec3 room = StyleLuma(styleShade) *
              mix(vec3(1.06, 1.0, 0.9), vec3(0.78, 1.06, 1.4), styleCold);
  return mix(styleShade, mix(room, styleShade, 0.08), styleIndoors);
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

// The rounded normal, on the side of the face that is seen.
vec3 StyleFacing(vec3 facing, vec3 rounded) {
  vec3 round = normalize(rounded);
  return dot(round, facing) < 0.0 ? -round : round;
}

// A blade's color as the vertex shader lit and fogged it, and the plain one.
// The rest is as FlatGrass takes it.
vec3 StyledGrass(vec3 shown, vec3 blade, vec4 mass, float lightly, vec3 lamps,
                 vec2 where, float fogged, vec2 placed) {
  return mix(FlatGrass(shown, blade, mass, lightly, lamps, where), shown,
             FlatFog(fogged, placed.x, placed.y));
}

#ifdef BARK
// A log's bark over what StyledGrass gave.
vec3 StyledLog(vec3 shown, Bark bark) {
  vec3 cut = shown * 0.5;
  if (Printed()) {
    cut = mix(cut, styleInks[kKey], 0.35);
  }
  return mix(shown * (1.0 + 0.1 * bark.tone + 0.14 * bark.edge), cut,
             0.85 * bark.cut);
}
#endif

// The alpha of the frame is a mask for the lines of finish.glsl. Grass takes
// none, and crowns, creepers and the land one round their outline. Water takes
// none at the folds.
const float kGrassMark = 0.25;
const float kOutlineMark = 0.96;

float StyledMark(float kind) {
  return kind == kLeaves || kind == kCreeper ? kOutlineMark : 1.0;
}

float StyledWaterMark(float hidden) {
  return min(hidden, 0.9);
}
