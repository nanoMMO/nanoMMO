#version 330
// What the clouds leave of the sun in red, and the floating islands in green, by
// where that light would meet the sea.

in vec2 at;
// The middle's x and z, the height and the width, or 0 for none.
uniform vec4 clouds[64];
uniform vec3 place;
uniform vec2 slant;
uniform float shade;
const int kIslands = 12;
uniform int islandCount;
// The middle's x and z, the height that shades and half the length.
uniform vec4 islands[kIslands];
// The way of the length, the width as a share of it, and a number for the
// outline.
uniform vec4 islandWays[kIslands];
uniform float islandShade;
out vec4 pixel;

void main() {
  vec2 ground = place.xy + (at - 0.5) / place.z;
  float left = 1.0;
  for (int i = 0; i < 64; ++i) {
    vec4 cloud = clouds[i];
    if (cloud.w <= 0.0) {
      break;
    }
    // Where the way to the sun passes the ball's height.
    float away = length(ground + slant * cloud.z - cloud.xy);
    left *= 1.0 - shade * (1.0 - smoothstep(0.3, 1.1, away / cloud.w));
  }
  float under = 1.0;
  for (int i = 0; i < islandCount; ++i) {
    vec4 way = islandWays[i];
    vec2 from = ground + slant * islands[i].z - islands[i].xy;
    vec2 on = vec2(dot(from, way.xy),
                   dot(from, vec2(-way.y, way.x)) / way.z) / islands[i].w;
    float round = atan(on.y, on.x + 1e-4);
    float away = length(on) * (1.0 + 0.09 * sin(3.0 * round + way.w) +
                               0.06 * sin(5.0 * round + 2.7 * way.w));
    under *= smoothstep(0.72, 1.12, away);
  }
  // Light at the border, which the texture repeats outward.
  vec2 border = abs(at - 0.5);
  float ends = smoothstep(0.42, 0.49, max(border.x, border.y));
  pixel = vec4(max(max(left, 1.0 - shade), ends),
               max(mix(1.0, under, islandShade), ends), 0.0, 1.0);
}
