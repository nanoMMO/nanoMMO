#version 330
// Streaks of foam on water, and plates of crust on lava and ooze.

in vec3 world;
in vec3 normal;
in vec2 flow;
in float fallen;
in float side;
in float spring;
in float thinned;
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
uniform vec4 crust;
uniform float plate;
uniform vec4 seam;
uniform float seamGlow;
out vec4 pixel;

#include "wires.glsl"

// How many pass a point a second.
uniform float streaks;
// 1 for the stream of a floating island, which falls through the open air.
uniform float airy;
// With airy, 1 for the part that hides what's behind it and 0 for the rest.
uniform float solid;

// sea.frag's hash.
uint Hash(uint x) {
  x ^= x >> 16u;
  x *= 0x7FEB352Du;
  x ^= x >> 15u;
  x *= 0x846CA68Bu;
  x ^= x >> 16u;
  return x;
}

// Value noise, from 0 to 1.
float Noise(vec2 at) {
  vec2 corner = floor(at);
  vec2 t = at - corner;
  t = t * t * (3.0 - 2.0 * t);
  float values[4];
  for (int i = 0; i < 4; ++i) {
    vec2 c = corner + vec2(float(i & 1), float(i >> 1));
    values[i] = float(Hash(uint(int(c.x)) * 73856093u ^
                           uint(int(c.y)) * 19349663u) >> 8u) /
                16777216.0;
  }
  return mix(mix(values[0], values[1], t.x), mix(values[2], values[3], t.x),
             t.y);
}

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // When this pixel's water left the source, which the streaks move by.
  float carried = flow.x - seconds;
  float level = airy * (1.0 - fallen);
  vec2 at = vec2(flow.y * mix(4.0, 3.6, level),
                 carried * streaks * mix(1.0, 0.45, level));
  float streak = 0.65 * Noise(at) + 0.35 * Noise(at * 2.3 + 7.0);
  float ragged =
      0.9 - 0.3 * fallen * Noise(vec2(flow.y * 1.7, carried * 2.0) + 3.0);
  float soft = max(fwidth(side), 0.02);
  float body = (1.0 - smoothstep(ragged - soft, ragged + soft, side)) * spring;
  if (thinned > 0.0) {
    // It parts into strands, and those into drops.
    float strands = Noise(vec2(flow.y * 2.1 + 11.0, carried * 0.5));
    float drops = Noise(vec2(flow.y * 5.0, carried * 9.0) + 5.0);
    float left = mix(strands, drops, 0.25 + 0.4 * thinned);
    float bar = mix(-0.15, 0.88, thinned * sqrt(thinned));
    body *= smoothstep(bar, bar + 0.1, left);
  }

  // Of the way down. The outline at its end falls right under the lip.
  const float kWhole = 0.04;
  if (airy > 0.0 && (thinned < kWhole && body > 0.5) != (solid > 0.5)) {
    discard;
  }

  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  vec3 color;
  float alpha;
  if (plate > 0.0) {
    float crusted = smoothstep(0.5 + 0.2 * fallen, 0.68 + 0.2 * fallen,
                               streak) * crust.a;
    float hot = Noise(at * vec2(1.0, 0.6) + 21.0);
    vec3 molten = seam.rgb * mix(0.6, seamGlow, hot * hot);
    color = mix(molten, crust.rgb * light, crusted);
    alpha = body;
  } else {
    vec2 border = vec2(0.55 - 0.3 * fallen, 0.8 - 0.25 * fallen);
    // Cut out as strokes near the camera.
    float cut = 0.5 * (border.x + border.y);
    float thin = clamp(fwidth(streak), 0.015, 0.125);
    border = mix(border, vec2(cut - thin, cut + thin), airy);
    float foam = smoothstep(border.x, border.y, streak);
    vec3 water = mix(shallow.rgb, deep.rgb, 0.4) * light +
                 emission * shallow.rgb;
    color = mix(water, edge.rgb * light, foam);
    float thick = mix(0.75, 0.9, airy);
    alpha = mix(mix(shallow.a, thick, fallen), 0.95, foam);
    // Opaque up to the lip, from where it clears along the flow.
    alpha = mix(alpha, 1.0, airy * (1.0 - smoothstep(kWhole, 0.2, thinned))) *
            body;
    vec3 eyeward = normalize(eye - world);
    float toward = max(dot(reflect(-normalize(sun), facing), eyeward), 0.0);
    color += sunlight * glint * 0.4 * pow(toward, 24.0) * (1.0 - foam);
  }
  vec3 falling = Wired(mix(color, fogColor, fog), shallow.rgb, corner,
                       Behind(world.xz), fog);
  pixel = vec4(falling, max(mix(alpha, 0.12, wired.y), wired.x));
}
