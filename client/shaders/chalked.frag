#version 330
// Turns a print on paper into chalk on a dark ground. Shades between the ink
// and the paper are swapped, and the other colors stay.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
// 1 to leave the paper out, 0 to draw it dark.
uniform float bare;
out vec4 pixel;

const vec3 kInk = vec3(0.086, 0.067, 0.055);
const vec3 kPaper = vec3(0.898, 0.839, 0.710);
const vec3 kSoot = vec3(0.086, 0.067, 0.059);
const vec3 kChalk = vec3(0.925, 0.878, 0.78);

void main() {
  vec4 color = texture(texture0, fragTexCoord) * fragColor;
  vec3 range = kPaper - kInk;
  float paper = clamp(dot(color.rgb - kInk, range) / dot(range, range), 0.0,
                      1.0);
  float hue = smoothstep(0.1, 0.25,
                         distance(color.rgb, kInk + paper * range));
  vec3 drawn = mix(mix(kChalk, kSoot, paper), color.rgb, hue);
  pixel = vec4(drawn, color.a * mix(1.0, max(1.0 - paper, hue), bare));
}
