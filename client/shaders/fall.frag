#version 330
// Ridges, furrows and strokes of foam on falling water, the river's inks on
// water that runs level, and plates of crust on lava and ooze.

in vec3 world;
in vec3 normal;
in vec3 aside;
in vec2 flow;
in float fallen;
in float side;
in float spring;
in float thinned;
in float foot;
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
out vec4 pixel;

#include "wires.glsl"
#include "style.glsl"
#include "fall.glsl"

// Light left in a shadow on the water, as in sea.frag.
const float kShaded = 0.55;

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

// Coverage of the ripples, thin strokes that taper at both ends and run with
// the water. `carried` is in seconds, as in main.
float Ripples(float carried) {
  vec2 cells = vec2(flow.y * 3.6, carried * 0.9);
  float column = floor(cells.x);
  cells.y += 3.0 * PrintDice(column + 0.5);
  float dice = PrintDice(column * 13.0 + mod(floor(cells.y), 512.0) * 57.0);
  vec2 inside = fract(cells) - 0.5;
  inside.x += 0.3 * (PrintDice(dice * 91.0) - 0.5) +
              0.12 * sin(6.0 * inside.y + 9.0 * dice);
  float reach = 0.22 + 0.26 * PrintDice(dice * 37.0);
  float taper = max(1.0 - abs(inside.y) / reach, 0.0);
  float size = max(fwidth(flow.y * 3.6), 1e-4);
  float wide = clamp(0.06 * taper, 0.6 * size, 2.6 * size);
  return step(0.55, dice) * step(0.001, taper) *
         (1.0 - smoothstep(0.6 * wide, wide, abs(inside.x))) *
         (1.0 - smoothstep(45.0, 100.0, depth));
}

// Water that runs level, drawn as sea.frag draws a river, with the deep color
// along its middle and a line of foam at the banks.
vec3 Level(vec3 light, float carried) {
  float sunned = Sunned();
  float middle = 1.0 - smoothstep(0.25, 0.8, side);
  vec3 water = mix(shallow.rgb, deep.rgb, 0.35 + 0.6 * middle) * light +
               emission * shallow.rgb;
  water = mix(water, zenith, 0.14 * glint) * mix(kShaded, 1.0, sunned);
  vec3 white = min(edge.rgb * light, vec3(1.0)) * mix(kShaded, 1.0, sunned);
  float ragged = 0.77 + 0.09 * (Noise(vec2(carried * 2.2, flow.y * 1.5)) - 0.5);
  float foam = 0.75 * Cut(ragged, side);
  if (Printed()) {
    float full = max(StyleLuma(styleFull), 1e-3);
    water = PrintBands(water, world, full);
    white = styleInks[kPaper] * min(full, 1.0) * mix(kShaded, 1.0, sunned);
  }
  return mix(water, white, max(foam, 0.6 * Ripples(carried)));
}

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // When this pixel's water left the source, which the strokes move by.
  float carried = flow.x - seconds;
  vec2 at = vec2(flow.y * 4.4, carried * 1.6);
  float streak = 0.65 * Noise(at) + 0.35 * Noise(at * 2.3 + 7.0);
  // Shorter strokes for the fast water far down, which would stretch them.
  vec2 fast = at * vec2(1.0, 4.5);
  streak = mix(streak, 0.65 * Noise(fast) + 0.35 * Noise(fast * 2.3 + 7.0),
               smoothstep(0.05, 0.3, thinned));
  float height = Strands(flow, seconds);

  float body = (1.0 - Cut(0.85, side)) * spring;
  if (thinned > 0.0) {
    // It parts into strands, and those into drops.
    float strands = Noise(vec2(flow.y * 2.1 + 11.0, carried * 0.5));
    float drops = Noise(vec2(flow.y * 5.0, carried * 7.0) + 5.0);
    float left = mix(strands, drops, 0.2 + 0.4 * thinned);
    body *= Cut(mix(-0.15, 0.88, pow(thinned, 1.4)), left);
  }
  // The foot frays into tongues of foam.
  body *= 1.0 - Cut(1.0 - 0.45 * Noise(vec2(flow.y * 4.5, carried * 3.0)),
                    foot);
  if (body < 0.3) {
    discard;
  }

  // The slope of the ridges turns the normal of the body.
  float slope = (Strands(flow + vec2(0.0, 0.12), seconds) -
                 Strands(flow - vec2(0.0, 0.12), seconds)) /
                0.24;
  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  facing = normalize(facing - 0.9 * fallen * slope * aside);
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  float shaded =
      fallen * max(1.0 - Cut(0.36, height), 0.85 * (1.0 - Cut(0.16, sunlit)));
  vec3 color;
  float alpha;
  if (plate > 0.0) {
    float crusted = smoothstep(0.5 + 0.2 * fallen, 0.68 + 0.2 * fallen,
                               streak) * crust.a;
    float hot = Noise(at * vec2(1.0, 0.6) + 21.0);
    vec3 molten = seam.rgb * mix(0.6, seamGlow, hot * hot);
    color = mix(molten * mix(1.0, 0.7, shaded), crust.rgb * light, crusted);
    alpha = body;
  } else {
    // The sky comes back off the water, as off the sea.
    vec3 water = mix(shallow.rgb, deep.rgb, 0.6) * light +
                 emission * shallow.rgb + 0.6 * glint * zenith;
    water = mix(water, 0.68 * water, shaded);
    // Strokes on the ridges, and foam all over at the foot.
    float crest = smoothstep(0.42, 0.72, height);
    float bar = mix(0.64, 0.55 - 0.3 * crest, fallen) - 0.8 * foot * foot;
    float foam = Cut(bar, streak);
    vec3 white = min(1.2 * edge.rgb * light, vec3(1.0));
    color = mix(water, mix(white, 0.7 * white + 0.25 * zenith, shaded), foam);
    alpha = body * mix(mix(0.92, 1.0, fallen), 1.0, foam);
    // It breaks up into foam where it gets steep, and where it lands.
    float broken = max(smoothstep(0.12, 0.35, fallen),
                       max(smoothstep(0.0, 0.1, thinned),
                           max(smoothstep(0.0, 0.2, foot), 1.0 - spring)));
    if (broken < 1.0) {
      color = mix(Level(light, carried), color, broken);
    }
  }
  vec3 falling = Wired(mix(color, fogColor, fog), shallow.rgb, corner,
                       Behind(world.xz), fog);
  pixel = vec4(falling, max(mix(alpha, 0.12, wired.y), wired.x));
}
