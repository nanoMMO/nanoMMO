#version 330
// The frame, with the bloom and the light shafts added on top, bent where the
// air shimmers over lava.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform float strength;
uniform sampler2D shafts;
// The sun's light the shafts take, black while they're off.
uniform vec3 shaft_light;
// Which way the heat over lava bends the frame, across and up from 0 to 1, and
// how much, from none to kBend.
uniform sampler2D heat;
out vec4 finalColor;

// As a share of the frame across and up, the most the heat moves it.
const float kBend = 0.004;

void main() {
  // The heat rises a little way up the screen from the lava, fading as it
  // goes.
  vec3 bend = vec3(0.0);
  for (int i = 0; i < 4; ++i) {
    vec3 below = texture(heat, fragTexCoord - vec2(0.0, 0.015 * float(i))).rgb;
    below.b *= 1.0 - 0.22 * float(i);
    if (below.b > bend.b) {
      bend = below;
    }
  }
  vec2 at = fragTexCoord + (bend.rg * 2.0 - 1.0) * bend.b * kBend;
  vec3 color = texture(texture0, at).rgb;
  color += texture(bloom, fragTexCoord).rgb * strength;
  color += texture(shafts, fragTexCoord).rgb * shaft_light;
  // The screen cuts each channel at white on its own, which turns a bright
  // orange yellow, so a colour past white is scaled down to it as a whole.
  float brightest = max(color.r, max(color.g, color.b));
  finalColor = vec4(color / max(brightest, 1.0), 1.0);
}
