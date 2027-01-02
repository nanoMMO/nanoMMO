#version 330
// The frame with the bloom and the light shafts, bent by the heat over lava.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform float strength;
uniform sampler2D shafts;
// Black while they're off.
uniform vec3 shaft_light;
// Which way the heat bends the frame, from 0 to 1 each way, and how much.
uniform sampler2D heat;
uniform vec3 lift;
uniform vec3 gamma;
uniform vec3 gain;
uniform float vibrance;
uniform float contrast;
// How much darker the corners of the frame are, from 0 to 1.
uniform float corners;
// From 0 to 1, a heavy blow's jolt.
uniform float jolt;
// Tones of an impact frame, with the strength in alpha.
uniform vec4 flash_light;
uniform vec3 flash_dark;
uniform float aspect;
out vec4 finalColor;

#include "finish.glsl"

// As a share of the frame, the most the heat moves it.
const float kBend = 0.004;
// A blow's wave moves it further, and doesn't rise as the heat does.
const float kBlow = 0.015;
// As a share of the frame, how far a jolt splits red and blue.
const float kSplit = 0.014;

void main() {
  // The heat rises a little way up the screen, fading as it goes.
  vec3 bend = vec3(0.0);
  for (int i = 0; i < 4; ++i) {
    vec4 below = texture(heat, fragTexCoord - vec2(0.0, 0.015 * float(i)));
    below.b *= (1.0 - 0.22 * float(i)) * step(0.75, below.a);
    if (below.b > bend.b) {
      bend = below.rgb;
    }
  }
  vec2 at = fragTexCoord + (bend.rg * 2.0 - 1.0) * bend.b * kBend;
  vec4 blow = texture(heat, fragTexCoord);
  if (blow.a > 0.25 && blow.a < 0.75) {
    at = fragTexCoord + (blow.rg * 2.0 - 1.0) * blow.b * kBlow;
  }
  vec3 color = texture(texture0, at).rgb;
  if (jolt > 0.0) {
    vec2 apart = (fragTexCoord - 0.5) * jolt * kSplit;
    color.r = texture(texture0, at + apart).r;
    color.b = texture(texture0, at - apart).b;
  }
  color += texture(bloom, fragTexCoord).rgb * strength;
  color += texture(shafts, fragTexCoord).rgb * shaft_light;
  // Cutting each channel at white would turn a bright orange yellow.
  float brightest = max(color.r, max(color.g, color.b));
  color /= max(brightest, 1.0);
  // What's far past white goes pale in the middle, as a flame does.
  color = mix(color, vec3(1.0), clamp(0.12 * (brightest - 1.2), 0.0, 0.5));
  color = gain * (color + lift * (1.0 - color));
  color = pow(max(color, vec3(0.0)), 1.0 / max(gamma, vec3(0.01)));
  // Further from grey, the dull colors the most, which spares the skin and
  // what's bright already.
  float grey = dot(color, vec3(0.3, 0.59, 0.11));
  float spread = max(color.r, max(color.g, color.b)) -
                 min(color.r, min(color.g, color.b));
  color = max(mix(vec3(grey), color, 1.0 + vibrance * (1.0 - spread)), 0.0);
  color = min(color, 1.0);
  color = mix(color, color * color * (3.0 - 2.0 * color), contrast);
  vec2 off = (fragTexCoord - 0.5) * vec2(aspect, 1.0);
  float edge = smoothstep(0.35, 0.95, length(off));
  color *= mix(vec3(1.0), vec3(0.3, 0.08, 0.06), jolt * edge);
  // The blue goes last, which cools them.
  color *= 1.0 - corners * vec3(1.0, 0.92, 0.7) *
                     smoothstep(0.42, 1.05, length(off));
  color = Finished(color, at, texture(texture0, at).a);
  if (flash_light.a > 0.0) {
    float tone = dot(color, vec3(0.3, 0.59, 0.11));
    vec3 flat_tone = mix(flash_dark, flash_light.rgb, smoothstep(0.4, 0.46, tone));
    color = mix(color, flat_tone, flash_light.a);
  }
  finalColor = vec4(color, 1.0);
}
