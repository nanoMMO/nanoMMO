#version 330
// The frame, with the bloom and the light shafts added on top.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform float strength;
uniform sampler2D shafts;
// The sun's light the shafts take, black while they're off.
uniform vec3 shaft_light;
out vec4 finalColor;

void main() {
  vec3 color = texture(texture0, fragTexCoord).rgb;
  color += texture(bloom, fragTexCoord).rgb * strength;
  color += texture(shafts, fragTexCoord).rgb * shaft_light;
  // The screen cuts each channel at white on its own, which turns a bright
  // orange yellow, so a colour past white is scaled down to it as a whole.
  float brightest = max(color.r, max(color.g, color.b));
  finalColor = vec4(color / max(brightest, 1.0), 1.0);
}
