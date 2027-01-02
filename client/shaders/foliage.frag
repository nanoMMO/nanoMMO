#version 330
// The vertex shader finds how a leaf stands to the light, which leaves the inks
// for each pixel.

in vec3 own;
in vec4 stands;
in vec4 lamped;
in vec3 misted;
in vec4 placed;
in vec3 which;
in vec2 where;
uniform vec4 snowed;
out vec4 color;

#include "wires.glsl"
#include "style.glsl"

void main() {
  vec3 leaf = FlatLeaf(own, stands, lamped, vec4(snowed.rgb, placed.w));
  leaf = mix(leaf, misted, FlatFog(placed.z, placed.x, placed.y));
  // Lines round each leaf up close, which would run together from afar.
  float mark = StyledMark(kLeaves) - 0.3 * smoothstep(14.0, 45.0, placed.y);
  color = vec4(Wired(leaf, own, which, Behind(where), placed.z), mark);
}
