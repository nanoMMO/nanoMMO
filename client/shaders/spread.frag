#version 330
// Spreads a half as it doubles, over the nine of its pixels around each one,
// so that the light fades out smoothly, where doubling alone would leave
// blocks.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 pixel;
out vec4 finalColor;

void main() {
  vec3 sum = vec3(0.0);
  for (int x = -1; x <= 1; x++) {
    for (int y = -1; y <= 1; y++) {
      float weight = (2.0 - abs(float(x))) * (2.0 - abs(float(y)));
      sum += texture(texture0, fragTexCoord + vec2(x, y) * pixel).rgb * weight;
    }
  }
  finalColor = vec4(sum / 16.0, 1.0);
}
