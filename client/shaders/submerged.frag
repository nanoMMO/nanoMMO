#version 330
// A figure's own colors in light and shade, less what the liquid takes of them.
// Blended over the sea, which shows through more the deeper a part is.

in vec3 world;
in vec3 normal;
in vec3 own;
in float under;
in float behind;
flat in float nearest;
// Of red, green and blue, how much goes in a meter of the liquid, as the
// exponent.
uniform vec3 taken;
// In meters, how far down a part shows a third as well as at the surface.
uniform float clear;
// In meters, how far down a part begins to sink behind the surface and where it
// has sunk.
uniform vec2 sinks;
out vec4 pixel;

#include "style.glsl"

// In meters, added to the depth, since a wave covers what is at the surface.
const float kWave = 0.12;
const float kMost = 0.78;
// In meters, how far before the surface the nearest parts are drawn, and how
// far behind it a part is drawn a third as far before it. The parts of a
// figure hide one another in their order by this.
const float kBefore = 0.08;
const float kFades = 3.0;
// In meters. Farther away the first grows by the square, as the steps of the
// depth buffer do.
const float kFine = 8.0;
// In meters, how far behind the surface a part sinks that the liquid hides.
// finish.glsl would draw a line round it otherwise.
const float kSunk = 0.4;

// The depth of the surface less a small offset, which keeps the steps between
// skin and cloth. The whole depth, worked out here, would lose them to rounding.
float DepthBefore() {
  float away = 1.0 / gl_FragCoord.w;
  float surface = away / max(1.0 + behind, 0.05);
  float before = kBefore * max(1.0, surface * surface / (kFine * kFine)) *
                 exp(min(surface - away, 0.0) / kFades);
  before = mix(before, -kSunk, smoothstep(sinks.x, sinks.y, under)) /
           (surface * surface);
  // What is over the height of the sea, in a wave, keeps its own depth.
  return gl_FragCoord.z + 0.5 * nearest * (before - min(behind, 0.0) / away);
}

void main() {
  if (under < 0.0) {
    discard;
  }
  vec3 light = own * styleLight;
  vec3 shade = own * StyleShade();
  if (Printed()) {
    PrintInks(own, stylePrint.y, light, shade);
  }
  float lit = smoothstep(-0.02, 0.02, dot(normalize(normal), styleFrom));
  pixel = vec4(mix(shade, light, lit) * exp(-(under + kWave) * taken),
               kMost * exp(-under / clear));
  gl_FragDepth = DepthBefore();
}
