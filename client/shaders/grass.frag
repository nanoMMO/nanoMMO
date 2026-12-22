#version 330
// The vertex shader lights a blade, which leaves little for each pixel.

in vec3 shown;
in vec3 ink;
in vec3 which;
in vec2 where;
in float fogged;
out vec4 color;

#include "wires.glsl"

void main() {
  color = vec4(Wired(shown, ink, which, Behind(where), fogged), 1.0);
}
