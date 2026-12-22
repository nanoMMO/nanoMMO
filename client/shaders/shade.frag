#version 330
// What the clouds leave of the sun, by where its light would meet the sea.

in vec2 at;
// The middle's x and z, the height and the width, or 0 for none.
uniform vec4 clouds[64];
uniform vec3 place;
uniform vec2 slant;
uniform float shade;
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
  pixel = vec4(vec3(max(left, 1.0 - shade)), 1.0);
}
