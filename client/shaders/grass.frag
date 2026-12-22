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
out vec4 color;

#include "wires.glsl"
#include "style.glsl"

void main() {
  vec3 blade = StyledGrass(shown, ink, mass, lightly, lamped, where, fogged,
                           placed);
  color = vec4(Wired(blade, ink, which, Behind(where), fogged),
               StyledGrassMark());
}
