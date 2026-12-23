#version 330
// Each pixel gathers the bright ones on its way to the sun.

in vec2 fragTexCoord;
uniform sampler2D texture0;
// On screen, from 0 to 1, or past an edge.
uniform vec2 sun;
uniform float aspect;
out vec4 finalColor;

const int kSteps = 64;
// The share of the way to the sun the steps go, and each step's fade.
const float kReach = 0.9;
const float kDecay = 0.97;
const vec3 luma = vec3(0.2126, 0.7152, 0.0722);

void main() {
  vec2 step = (sun - fragTexCoord) * kReach / float(kSteps);
  // From a different part of a step for each pixel, which keeps something small
  // and bright from showing once per step.
  float part = fract(52.9829189 *
                     fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  vec2 at = fragTexCoord - step * part;
  float weight = 1.0;
  vec3 sum = vec3(0.0);
  for (int i = 0; i < kSteps; i++) {
    at += step;
    if (at.x < 0.0 || at.x > 1.0 || at.y < 0.0 || at.y > 1.0) {
      break;
    }
    vec3 color = texture(texture0, at).rgb;
    color = dot(color, vec3(1.0)) < 1e4 ? color : vec3(0.0);
    // Near the sun alone, which leaves out snow and white walls.
    float bright = smoothstep(0.4, 1.1, dot(color, luma));
    vec2 apart = (at - sun) * vec2(aspect, 1.0);
    float near = exp(-dot(apart, apart) * 3.0);
    sum += color * bright * near * weight;
    weight *= kDecay;
  }
  finalColor = vec4(sum / float(kSteps), 1.0);
}
