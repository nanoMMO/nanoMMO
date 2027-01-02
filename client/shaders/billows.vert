#version 330
// Swells a ball into a lobe of a cloud, once per instance.
in vec3 vertexPosition;
// Middle and radius.
layout(location = 10) in vec4 place;
// Quaternion.
layout(location = 11) in vec4 turn;
// Heat, what's left, the height of the bumps and the seed.
layout(location = 12) in vec4 state;
// Middle of the fire, and the firelight on the smoke.
layout(location = 13) in vec4 core;
layout(location = 14) in vec4 smoke;
uniform mat4 mvp;
out vec3 way;
out vec3 world;
out float depth;
flat out vec4 turning;
flat out vec4 lobe;
flat out vec4 fire;
flat out vec3 soot;

#include "billows.glsl"

void main() {
  way = vertexPosition;
  vec3 normal;
  float far = Bulge(vertexPosition, state.z, normal);
  world = place.xyz + place.w * far * Turned(turn, vertexPosition);
  turning = turn;
  lobe = state;
  fire = core;
  soot = smoke.rgb;
  gl_Position = mvp * vec4(world, 1.0);
  depth = gl_Position.w;
}
