#version 330
// Water that runs, from a stream over an edge and down to where it lands, in
// the inks of the river. It carries strokes of bare paper, few and thin where it
// runs level, which widen and join the faster it goes. Lava and ooze are in the
// tones of their melt, under scabs of crust.

in vec3 world;
in vec3 normal;
in vec2 flow;
in float fast;
in float side;
in float spring;
in float thinned;
in float foot;
in float closed;
in float depth;
in vec3 corner;
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform vec3 zenith;
uniform float fogNear;
uniform float fogFar;
uniform float glint;
uniform float emission;
uniform float seconds;
uniform vec4 crust;
uniform float plate;
uniform vec4 seam;
uniform float seamGlow;
// As in world.frag.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowTexel;
uniform float shadowDepth;
uniform float shadowStrength;
// All of it at 0, what stays whole before the camera at 1, and what thins out
// at 2, which is blended and leaves no depth.
uniform int drawn;
out vec4 pixel;

#include "wires.glsl"
#include "style.glsl"
#include "fall.glsl"
#include "parting.glsl"

// Light left in a shadow on the water, as in sea.frag.
const float kShaded = 0.55;
// The frame's alpha, for an outline round the water and none in the folds.
const float kMark = 0.96;
// The two parts overlap from here to 1, where the blended one takes the mark
// off. A break in the depth would draw a line round the opening otherwise.
const float kRim = 0.99;

// An edge that stays sharp however near it's seen, and soft far away.
float Cut(float at, float value) {
  float soft = clamp(fwidth(value), 0.01, 0.2);
  return smoothstep(at - soft, at + soft, value);
}

// Sunlight past the shadow map, from 0 to 1.
float Sunned() {
  if (shadowStrength <= 0.0) {
    return 1.0;
  }
  vec4 seen = lightSpace * vec4(world, 1.0);
  vec3 at = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 border = abs(at.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.88, 1.0, max(border.x, border.y));
  if (fade <= 0.0 || at.z >= 1.0) {
    return 1.0;
  }
  float texel = 1.0 / float(textureSize(shadowMap, 0).x);
  float bias = 2.0 * shadowTexel / shadowDepth;
  float lit = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 shift = texel * (vec2(float(i & 1), float(i >> 1)) * 1.5 - 0.75);
    lit += texture(shadowMap, vec3(at.xy + shift, at.z - bias));
  }
  return mix(1.0, 0.25 * lit, shadowStrength * fade);
}

// Strokes that the water carries, `columns` to a meter across and `turns` to a
// second along. `carried` is in seconds, as in main.
float Strokes(float carried, float columns, float turns, float share,
              float wide) {
  float across = flow.y * columns;
  float along = carried * turns + 3.0 * PrintDice(floor(across) + 0.5);
  return PrintStrokes(vec2(along, across), share, wide, mix(2.6, 400.0, fast));
}

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // When this pixel's water left the source, which the strokes move by.
  float carried = flow.x - seconds;
  float falls = smoothstep(0.1, 0.4, fast);

  // The sides of a sheet are ragged, more so where it's fast. A cut through a
  // closed body would leave a front and a back as two sheets. It parts as it
  // thins out.
  float ragged = mix(0.85, 0.93, falls) -
                 0.3 * falls * Noise(vec2(carried * 2.6, 5.0 * sign(flow.y)));
  float body = (1.0 - (1.0 - closed) * Cut(ragged, side)) * spring;
  body *= 1.0 - Strokes(carried + 31.0, 1.3, 0.5, 0.9 * thinned,
                        0.42 * sqrt(thinned));
  body *= 1.0 - Cut(0.72 + 0.28 * PrintDice(floor(flow.y * 5.0)), thinned);
  // The foot frays into tongues.
  body *= 1.0 - Cut(1.0 - 0.45 * Noise(vec2(flow.y * 4.5, carried * 3.0)),
                    foot);
  // Not a stream, which would show the bed before the player's feet.
  float left =
      drawn == 0 || closed < 0.5 ? 1.0 : LeftBy(world, leavesGive);
  bool other = drawn == 1 ? left < kRim
                          : drawn == 2 && (left >= 1.0 ||
                                           Covered(gl_FragCoord.xyz));

  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  float lit = mix(kShaded, 1.0, Sunned()) *
              mix(1.0, 0.72, falls * (1.0 - Cut(0.16, sunlit)));

  // Foam along the banks, on the strokes and all over at the foot.
  float strokes =
      max(Strokes(carried, 3.6, 0.9, mix(0.45, 0.85, fast),
                  mix(0.06, 0.34, fast)),
          Strokes(carried + 17.0, 1.4, 0.45, 1.3 * fast, 0.42 * sqrt(fast)));
  float landing = Cut(1.05 - 1.2 * foot,
                      Noise(vec2(flow.y * 3.0, carried * 2.2)));
  float bank = 0.75 * (1.0 - falls) *
               Cut(0.77 + 0.09 * (Noise(vec2(carried * 2.2, flow.y * 1.5)) - 0.5),
                   side);
  float foam = max(max(bank, landing), mix(0.6, 1.0, falls) * strokes);

  vec3 color;
  if (plate > 0.0) {
    // The tones of the melt in sea.frag, hottest in the middle and where it
    // lands, under scabs of crust that tear as it speeds up.
    float hot = 0.55 * Noise(vec2(flow.y * 2.6, carried * 0.8) + 21.0) +
                0.45 * Noise(vec2(flow.y * 6.1, carried * 1.3) + 3.0) +
                0.3 * (0.6 - side) + 0.3 * foot;
    color = mix(shallow.rgb, deep.rgb, Cut(0.36, hot));
    color = mix(color, seam.rgb * 1.15, Cut(0.58, hot));
    color = mix(color, seam.rgb * seamGlow, Cut(0.76, hot));
    float scab = Noise(vec2(flow.y * 3.4, carried * 0.55) + 57.0);
    color = mix(color, crust.rgb * light * lit,
                Cut(mix(0.52, 0.74, falls), scab) * (1.0 - Cut(0.3, foot)));
  } else {
    float middle = 1.0 - smoothstep(0.25, 0.8, side);
    vec3 water = mix(shallow.rgb, deep.rgb, 0.35 + 0.6 * middle) * light +
                 emission * shallow.rgb;
    water = mix(water, zenith, 0.14 * glint) * lit;
    vec3 white = min(edge.rgb * light, vec3(1.0)) * lit;
    vec3 pale = mix(water, white, 0.45);
    if (Printed()) {
      float full = max(StyleLuma(styleFull), 1e-3);
      water = PrintBands(water, world, full);
      white = PrintFoam(full, 1.0 - lit);
      pale = mix(water, white, 0.42);
    }
    // The river's second ink, in broad strokes under the white ones.
    float tone = Strokes(carried + 53.0, 1.1, 0.35, 1.6 * fast,
                         0.5 * sqrt(fast));
    color = mix(mix(water, pale, tone), white, foam);
  }
  vec3 falling = Wired(mix(color, fogColor, fog), shallow.rgb, corner,
                       Behind(world.xz), fog);
  // After the derivatives above, which the pixels beside it need.
  if (body < 0.5 || other) {
    discard;
  }
  float mark = max(mix(kMark, 0.12, wired.y), wired.x);
  pixel = vec4(falling, drawn == 2 ? left * min(mark / kMark, 1.0) : mark);
}
