#version 330
// Timothy Lottes' FXAA, in its short form.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 pixel;
out vec4 finalColor;

// How bright each channel looks to us.
const vec3 luma = vec3(0.299, 0.587, 0.114);

float Brightness(vec2 at) {
  return dot(texture(texture0, fragTexCoord + at * pixel).rgb, luma);
}

void main() {
  float nw = Brightness(vec2(-1.0, -1.0));
  float ne = Brightness(vec2(1.0, -1.0));
  float sw = Brightness(vec2(-1.0, 1.0));
  float se = Brightness(vec2(1.0, 1.0));
  float middle = Brightness(vec2(0.0));
  float darkest = min(middle, min(min(nw, ne), min(sw, se)));
  float brightest = max(middle, max(max(nw, ne), max(sw, se)));
  // The edge runs at right angles to the change in brightness.
  vec2 along = vec2((sw + se) - (nw + ne), (nw + sw) - (ne + se));
  float reduce = max((nw + ne + sw + se) / 32.0, 1.0 / 128.0);
  float scale = 1.0 / (min(abs(along.x), abs(along.y)) + reduce);
  along = clamp(along * scale, -8.0, 8.0) * pixel;
  vec3 near = 0.5 * (texture(texture0, fragTexCoord - along / 6.0).rgb +
                     texture(texture0, fragTexCoord + along / 6.0).rgb);
  vec3 ends = texture(texture0, fragTexCoord - along / 2.0).rgb +
              texture(texture0, fragTexCoord + along / 2.0).rgb;
  vec3 far = 0.5 * near + 0.25 * ends;
  // Reaching further can cross into another edge.
  float reached = dot(far, luma);
  bool crossed = reached < darkest || reached > brightest;
  finalColor = vec4(crossed ? near : far, 1.0);
}
