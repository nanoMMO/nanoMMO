#version 330
// The water that Falls in falls.cc lays over a hill or an island and drops
// off the edge.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord2;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform float seconds;
// In meters down for all of `thinned`, which stretches the fall of an island
// that has risen, and keeps the foot on the water.
uniform float settling;
out vec3 world;
out vec3 normal;
// In seconds from the source, and in meters across the stream from the middle.
out vec2 flow;
// From 0 to 1, how fast it goes, at the edge, out of the ground, thinned out in
// the air, and over the foot.
out float fast;
out float side;
out float spring;
out float thinned;
out float foot;
// 1 on the closed body of a fall, 0 on a sheet over the ground.
out float closed;
out float depth;
out vec3 corner;

#include "fall.glsl"

void main() {
  fast = vertexColor.r;
  side = vertexColor.g;
  spring = vertexColor.a;
  thinned = vertexColor.b;
  foot = vertexTexCoord2.x;
  closed = vertexTexCoord2.y;
  flow = vertexTexCoord;
  float surge = vertexTangent.w * (2.0 * Strands(flow, seconds) - 1.0);
  vec3 at = vertexPosition + surge * vertexNormal;
  at.y -= settling * thinned;
  world = (matModel * vec4(at, 1.0)).xyz;
  normal = mat3(matModel) * vertexNormal;
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
  corner = vertexTangent.xyz;
}
