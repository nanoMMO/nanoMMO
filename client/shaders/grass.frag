#version 330
// The vertex shader lights a blade, which leaves little for each pixel.

in vec3 shown;
in vec3 ink;
in vec3 which;
in vec2 where;
in float fogged;
in vec4 mass;
in float lightly;
in vec3 lamped;
in vec2 placed;
in vec3 rise;
#ifdef BARK
in highp vec2 grain;
#endif
out vec4 color;

#include "wires.glsl"
#include "style.glsl"

void main() {
  vec3 blade = StyledGrass(shown, ink, mass, lightly, lamped, where, fogged,
                           placed) * rise;
#ifdef BARK
  barkGrain = grain;
  barkPixel = vec3(fwidth(grain), 0.0);
  if (grain.x > 0.5) {
    barkPixel.z = BarkMeters(barkPixel.x);
    blade = StyledLog(blade, BarkAt(1.0 - lightly, 0.0));
  }
#endif
  color = vec4(Wired(blade, ink, which, Behind(where), fogged),
               kGrassMark);
}
