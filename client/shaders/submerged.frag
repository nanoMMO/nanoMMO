#version 330
// A flat silhouette in the water's own color, darker the nearer it is to the
// surface. Blended by the lesser of the two colors, which keeps the parts of a
// figure that overlap in one tone.

in vec3 world;
uniform vec4 deep;
uniform vec3 sunlight;
uniform vec3 ambient;
out vec4 pixel;

#include "style.glsl"

// In meters, how far down it shows by a third.
const float kClear = 2.6;

void main() {
  if (world.y > 0.0) {
    discard;
  }
  vec3 water = StyledWater(deep.rgb * (ambient + 0.6 * sunlight), 1.0,
                           vec3(world.x, 0.0, world.z));
  float shown = exp(min(world.y, 0.0) / kClear);
  pixel = vec4(water * mix(1.1, 0.42, shown), 1.0);
}
