#version 330
// Keeps what's past white, fading in from `soft` below it.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float soft;
out vec4 finalColor;

void main() {
  // The blur would spread a pixel that isn't a number over the whole frame.
  vec3 color = texture(texture0, fragTexCoord).rgb;
  color = dot(color, vec3(1.0)) < 1e4 ? color : vec3(0.0);
  float brightest = max(color.r, max(color.g, color.b));
  finalColor = vec4(color * clamp((brightest - 1.0 + soft) / (1.0 + soft), 0.0, 1.0), 1.0);
}
