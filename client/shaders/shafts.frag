#version 330
// Light shafts, as a radial blur: each pixel gathers the bright pixels on its
// way to the sun on screen, fading with each step, which streaks the sky's
// light out past the trees, the hills and the figures in front of it.

in vec2 fragTexCoord;
uniform sampler2D texture0;
// The sun on screen, from 0 to 1 across and up, which can lie past an edge.
uniform vec2 sun;
// The frame's width over its height, which keeps the sun's glow round.
uniform float aspect;
out vec4 finalColor;

const int kSteps = 64;
// How much of the way to the sun the steps go, and how much each gives up of
// what the one before gave.
const float kReach = 0.9;
const float kDecay = 0.97;
const vec3 luma = vec3(0.2126, 0.7152, 0.0722);

void main() {
  vec2 step = (sun - fragTexCoord) * kReach / float(kSteps);
  vec2 at = fragTexCoord;
  float weight = 1.0;
  vec3 sum = vec3(0.0);
  for (int i = 0; i < kSteps; i++) {
    at += step;
    if (at.x < 0.0 || at.x > 1.0 || at.y < 0.0 || at.y > 1.0) {
      break;
    }
    vec3 color = texture(texture0, at).rgb;
    // The sky and the sun's glow, and the bright things near the sun alone,
    // which leaves snow and white walls across the screen out of it.
    float bright = smoothstep(0.4, 1.1, dot(color, luma));
    vec2 apart = (at - sun) * vec2(aspect, 1.0);
    float near = exp(-dot(apart, apart) * 3.0);
    sum += color * bright * near * weight;
    weight *= kDecay;
  }
  finalColor = vec4(sum / float(kSteps), 1.0);
}
