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
// The land's colour grade, which lifts the shadows, bends the middle tones and
// scales the whole, channel by channel.
uniform vec3 lift;
uniform vec3 gamma;
uniform vec3 gain;
// How hard a heavy blow jolts the frame, from none at 0 to the most at 1, and
// the frame's width over its height, which keeps the dark edges round.
uniform float jolt;
uniform float aspect;
out vec4 finalColor;

// As a share of the frame across and up, the most the heat moves it.
const float kBend = 0.004;
// As a share of the frame, how far apart a jolt splits red and blue at its
// corners.
const float kSplit = 0.014;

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
  // A jolt pulls red out and blue in from the middle, the more so further out.
  if (jolt > 0.0) {
    vec2 apart = (fragTexCoord - 0.5) * jolt * kSplit;
    color.r = texture(texture0, at + apart).r;
    color.b = texture(texture0, at - apart).b;
  }
  color += texture(bloom, fragTexCoord).rgb * strength;
  color += texture(shafts, fragTexCoord).rgb * shaft_light;
  // The screen cuts each channel at white on its own, which turns a bright
  // orange yellow, so a colour past white is scaled down to it as a whole.
  float brightest = max(color.r, max(color.g, color.b));
  color /= max(brightest, 1.0);
  color = gain * (color + lift * (1.0 - color));
  color = pow(max(color, vec3(0.0)), 1.0 / max(gamma, vec3(0.01)));
  // And it darkens the edges towards a deep red.
  vec2 off = (fragTexCoord - 0.5) * vec2(aspect, 1.0);
  float edge = smoothstep(0.35, 0.95, length(off));
  color *= mix(vec3(1.0), vec3(0.3, 0.08, 0.06), jolt * edge);
  finalColor = vec4(color, 1.0);
}
