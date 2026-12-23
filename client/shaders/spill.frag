#version 330
// Streaks of foam on a fountain's water, or flat ink for the print style.

in vec3 world;
in vec3 normal;
in vec2 flow;
in vec2 middle;
in float lands;
in float fallen;
in float side;
in float pool;
in float calm;
in float depth;
in vec3 corner;
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float glint;
uniform float emission;
uniform float seconds;
uniform vec3 eye;
// GlowMap in glow.h.
uniform highp sampler2D glowColor;
uniform vec3 glowPlace;
out vec4 pixel;

#include "wires.glsl"
#include "style.glsl"

const float kTurn = 6.2831853;

float Noise(vec2 at) { return StyleNoise(vec3(at, 0.5)); }

vec3 Lamps(vec2 ground) {
  if (glowPlace.z <= 0.0) {
    return vec3(0.0);
  }
  vec2 at = (ground - glowPlace.xy) * glowPlace.z + 0.5;
  vec2 border = abs(at - 0.5);
  return texture(glowColor, at).rgb *
         (1.0 - smoothstep(0.44, 0.5, max(border.x, border.y)));
}

// [0, 1], for a line of half the width `wide` whose middle is `off` away, on
// pixels of `size`. All in meters.
float Line(float off, float wide, float taper, float size) {
  float kept = clamp(wide, 0.6 * size, 2.4 * size) * sqrt(taper);
  return step(0.001, taper) * clamp((kept - abs(off)) / size + 0.5, 0.0, 1.0);
}

// Coverage of the long strokes that fall with the water of a ribbon.
float Strokes(float carried) {
  // Per meter across, and per second of the fall.
  vec2 cells = vec2(flow.y * 9.0, carried * 1.6);
  float column = floor(cells.x);
  cells.y += 3.0 * PrintDice(column + 0.5);
  float dice = PrintDice(column * 13.0 + mod(floor(cells.y), 512.0) * 57.0);
  vec2 inside = fract(cells) - 0.5;
  float reach = 0.28 + 0.2 * PrintDice(dice * 37.0);
  float taper = max(1.0 - abs(inside.y) / reach, 0.0);
  float off = (inside.x + 0.4 * (PrintDice(dice * 91.0) - 0.5)) / 9.0;
  return step(0.45, dice) *
         Line(off, 0.012, taper, max(fwidth(flow.y), 1e-5));
}

// Coverage of the arcs that spread over a pool from where the water lands.
float Arcs() {
  // Meters, meters per second, and meters along the ring.
  const float kApart = 0.3;
  const float kSpreads = 0.22;
  const float kArc = 1.1;
  vec2 from = world.xz - middle;
  float far = length(from);
  float away = abs(far - lands);
  float rings = (away - kSpreads * seconds) / kApart;
  float ring = mod(floor(rings), 512.0);
  float off = (fract(rings) - 0.5) * kApart;
  float cells = max(floor(kTurn * lands / kArc), 3.0);
  float around = (atan(from.y, from.x) / kTurn + 0.5) * cells;
  float shifted = around + cells * PrintDice(ring + 0.5);
  float cell = mod(floor(shifted), cells);
  float dice = PrintDice(cell * 13.0 + ring * 57.0);
  float reach = 0.25 + 0.25 * PrintDice(dice * 37.0);
  float taper = max(1.0 - abs(fract(shifted) - 0.5) / reach, 0.0);
  float size = max(fwidth(away), 1e-5);
  float thins = mix(0.3, 0.75, smoothstep(0.2, 1.6, away));
  // Rings closer than 3 pixels merge.
  return step(thins, dice) * Line(off, 0.011, taper, size) *
         (1.0 - smoothstep(0.2, 0.33, size / kApart));
}

// Two tones of the river's ink in PrintWater, with strokes of bare paper.
vec3 PrintSpill(vec3 water, float carried) {
  vec3 ink = mix(styleInks[kSky], styleInks[kShadow], 0.35);
  vec3 pale = mix(styleInks[kSky], styleInks[kPaper], 0.45);
  float tone;
  float strokes;
  if (pool > 0.5) {
    float wave = 0.12 * sin(5.0 * atan(world.z - middle.y, world.x - middle.x) +
                            0.7 * seconds);
    float off = abs(length(world.xz - middle) - lands) - 0.2 - wave;
    float size = max(fwidth(off), 1e-4);
    tone = 1.0 - smoothstep(-size, size, off);
    strokes = Arcs();
  } else {
    float broad = Noise(vec2(flow.y * 5.0, carried * 0.8));
    float size = clamp(fwidth(broad), 0.01, 0.2);
    // Deeper along the edges of a ribbon.
    tone = smoothstep(0.42 - size, 0.42 + size, broad - 0.35 * side * side);
    strokes = Strokes(carried);
  }
  vec3 printed = mix(mix(ink, pale, tone), water, 0.3);
  float full = min(StyleLuma(styleFull), 1.0);
  vec3 lamps = Lamps(world.xz);
  float lit = clamp(2.0 * StyleLuma(lamps), 0.0, 1.0) * (1.0 - full);
  vec3 paper = styleInks[kPaper] * full;
  vec3 warm = lamps / max(StyleLuma(lamps), 1e-3) * mix(full, 0.75, lit);
  return mix(printed, mix(paper, warm, lit), 0.75 * strokes);
}

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // Seconds since the water here left the source, less the clock.
  float carried = flow.x - seconds;
  float ragged =
      0.9 - 0.3 * fallen * Noise(vec2(flow.y * 1.7, carried * 2.0) + 3.0);
  float soft = max(fwidth(side), 0.02);
  float body = 1.0 - smoothstep(ragged - soft, ragged + soft, side);

  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  vec3 water = mix(shallow.rgb, deep.rgb, 0.4) * light;
  vec3 color;
  float alpha;
  if (style == kFlat && Printed()) {
    // It writes depth, which hides the outlines behind it.
    if (body < 0.5) {
      discard;
    }
    color = PrintSpill(water, carried);
    alpha = pool > 0.5 ? 0.78 : 1.0;
  } else {
    vec2 at = vec2(flow.y * 4.0, carried * 1.4);
    float streak = 0.65 * Noise(at) + 0.35 * Noise(at * 2.3 + 7.0);
    float foam = smoothstep(0.55 - 0.3 * fallen + 0.17 * calm,
                            0.8 - 0.25 * fallen + 0.02 * calm, streak);
    color = mix(water + emission * shallow.rgb, edge.rgb * light, foam);
    alpha = mix(mix(shallow.a * (1.0 - 0.4 * calm), 0.75, fallen), 0.95,
                foam) * body;
    vec3 eyeward = normalize(eye - world);
    float toward = max(dot(reflect(-normalize(sun), facing), eyeward), 0.0);
    color += sunlight * glint * 0.4 * pow(toward, 24.0) * (1.0 - foam);
  }
  vec3 falling = Wired(mix(color, fogColor, fog), shallow.rgb, corner,
                       Behind(world.xz), fog);
  pixel = vec4(falling, max(mix(alpha, 0.12, wired.y), wired.x));
}
