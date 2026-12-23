#version 330
// Figures under water, seen from over it. A corner keeps its place in the
// picture, with a wobble, and takes the depth of the surface over it, for what
// stands before the water to hide it.

in vec3 vertexPosition;
uniform mat4 mvp;
uniform vec3 eye;
uniform float seconds;
// In meters, the waves' and the liquid's.
uniform float height;
out vec3 world;
// In meters, how far under the surface.
out float under;

#include "instances.glsl"

void main() {
  world = PlaceAt(InstancePlace(), vertexPosition);
  vec3 seen = world;
  vec3 water = InstanceTexel(3).xyz;
  under = dot(water, vec3(world.x, 1.0, world.z)) - world.y;
  float sway = 0.07 * clamp(under, 0.0, 1.5);
  seen.xz += sway * vec2(sin(world.z * 3.1 + seconds * 2.1),
                         sin(world.x * 2.7 - seconds * 1.7));
  gl_Position = mvp * vec4(seen, 1.0);
  float share = clamp((height - eye.y) / min(seen.y - eye.y, -0.01), 0.0, 1.0);
  vec4 surface = mvp * vec4(mix(eye, seen, share), 1.0);
  gl_Position.z = surface.z / surface.w * gl_Position.w;
}
