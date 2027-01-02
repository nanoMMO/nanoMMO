#version 330
// A land in the shadow map.
in vec3 vertexPosition;
// Triangles::Hem() puts a smaller w than 1 on the widest part of a crown.
in vec4 vertexNormal;
in vec4 vertexColor;
// As in world.vert.
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
// The way to the light, at least 27 degrees up.
uniform vec3 toward;
// Where the light through the corner crosses the height of kCanopy, in meters.
// It's the same for all leaves on a ray of light.
out vec2 crosses;
// From -1 to 1, how squarely the leaves meet the light.
out float meets;
// 1 at the widest part of a crown.
out float hem;
out float alpha;

// Meters over the sea, about where the crowns are. What comes through them then
// moves over the ground with their shadow as the sun goes round.
const float kCanopy = 15.0;

#include "round.glsl"
#include "sway.glsl"

void main() {
  vec3 at = vertexPosition;
  if (vertexTangent.w <= 1.5) {
    at = Swayed(at, vertexTangent.zw);
  }
  vec3 world = (matModel * vec4(at, 1.0)).xyz;
  crosses = world.xz + toward.xz * ((kCanopy - world.y) / toward.y);
  meets = dot(mat3(matNormal) * Rounded(vertexNormal.xyz), toward);
  hem = vertexNormal.w < 0.6 ? 1.0 : 0.0;
  alpha = vertexColor.a;
  gl_Position = mvp * vec4(at, 1.0);
}
