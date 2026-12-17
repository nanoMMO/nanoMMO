#version 330
// Keeps what's past white, from none of a colour whose brightest channel is
// `soft` short of it, to all of one at twice as bright.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float soft;
out vec4 finalColor;

void main() {
  vec3 color = texture(texture0, fragTexCoord).rgb;
  float brightest = max(color.r, max(color.g, color.b));
  finalColor = vec4(color * clamp((brightest - 1.0 + soft) / (1.0 + soft), 0.0, 1.0), 1.0);
}
