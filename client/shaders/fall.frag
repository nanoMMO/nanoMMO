#version 330
// A fall's stream, in the colours of the land's sea. Streaks long along the
// flow and narrow across it move with the stream, slowly on the hill's top
// and fast down the fall. On water the streaks are foam, more of it the
// further it has fallen. On lava and ooze, which have a crust, they're plates
// of crust carried on the molten flow, which break up as it falls.

in vec3 world;
in vec3 normal;
in vec2 flow;
in float fallen;
in float side;
in float spring;
in float depth;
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

// How many streaks pass a point a second, along the stream, which the fall
// stretches long as it speeds up.
const float kStreaks = 1.4;

// sea.frag's hash.
uint Hash(uint x) {
  x ^= x >> 16u;
  x *= 0x7FEB352Du;
  x ^= x >> 15u;
  x *= 0x846CA68Bu;
  x ^= x >> 16u;
  return x;
}

// From 0 to 1, smooth between the corners of a square grid, each of which
// has a number of its own.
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
  // When this pixel's water left the source, which the streaks go by, so
  // that they move as fast as the water does, slowly on top and faster and
  // faster down the fall.
  float carried = flow.x - seconds;
  vec2 at = vec2(flow.y * 4.0, carried * kStreaks);
  float streak = 0.65 * Noise(at) + 0.35 * Noise(at * 2.3 + 7.0);
  // Its edges ragged, eaten into more as it falls and spreads.
  float ragged =
      0.9 - 0.3 * fallen * Noise(vec2(flow.y * 1.7, carried * 2.0) + 3.0);
  float soft = max(fwidth(side), 0.02);
  float body = (1.0 - smoothstep(ragged - soft, ragged + soft, side)) * spring;

  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  vec3 color;
  float alpha;
  if (plate > 0.0) {
    // Molten, glowing past white in its hottest streaks, under plates of
    // crust that the fall tears apart.
    float crusted = smoothstep(0.5 + 0.2 * fallen, 0.68 + 0.2 * fallen,
                               streak) * crust.a;
    float hot = Noise(at * vec2(1.0, 0.6) + 21.0);
    vec3 molten = seam.rgb * mix(0.6, seamGlow, hot * hot);
    color = mix(molten, crust.rgb * light, crusted);
    alpha = body;
  } else {
    // Clear where it runs smooth, and white with foam where it breaks, which
    // it does more and more as it falls.
    float foam = smoothstep(0.55 - 0.3 * fallen, 0.8 - 0.25 * fallen, streak);
    vec3 water = mix(shallow.rgb, deep.rgb, 0.4) * light +
                 emission * shallow.rgb;
    color = mix(water, edge.rgb * light, foam);
    alpha = mix(mix(shallow.a, 0.75, fallen), 0.95, foam) * body;
    // The sun off its face, where it comes back to the eye.
    vec3 eyeward = normalize(eye - world);
    float toward = max(dot(reflect(-normalize(sun), facing), eyeward), 0.0);
    color += sunlight * glint * 0.4 * pow(toward, 24.0) * (1.0 - foam);
  }
  pixel = vec4(mix(color, fogColor, fog), alpha);
}
