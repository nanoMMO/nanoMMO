#version 330
// The water that Falls in falls.cc lays over a hill or an island and drops
// off its edge.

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
// that has risen, and keeps its foot on the water.
uniform float settling;
out vec3 world;
out vec3 normal;
// The way to the right-hand side.
out vec3 aside;
// In seconds from the source, and in meters across the stream from its middle.
out vec2 flow;
// From 0 to 1, down the first meters of the fall, at the edge, out of the
// ground, thinned out in the air, and over the foot.
out float fallen;
out float side;
out float spring;
out float thinned;
out float foot;
out float depth;
out vec3 corner;

#include "fall.glsl"

void main() {
  fallen = vertexColor.r;
  side = vertexColor.g;
  spring = vertexColor.a;
  thinned = vertexColor.b;
  foot = vertexTexCoord2.y;
  flow = vertexTexCoord;
  float surge = vertexTangent.w * (2.0 * Strands(flow, seconds) - 1.0);
  vec3 at = vertexPosition + surge * vertexNormal;
  at.y -= settling * thinned;
  world = (matModel * vec4(at, 1.0)).xyz;
  normal = mat3(matModel) * vertexNormal;
  float turn = 6.2831853 * vertexTexCoord2.x;
  aside = vec3(cos(turn), 0.0, sin(turn));
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
  corner = vertexTangent.xyz;
}
