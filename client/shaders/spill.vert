#version 330
// Water of the fountains, built by Spills in spills.cc.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord2;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
out vec3 world;
out vec3 normal;
// Seconds from the source, and meters across the stream.
out vec2 flow;
// Middle of the pool, in x and z.
out vec2 middle;
// Radius at which water lands in the pool, in meters.
out float lands;
// [0, 1], for 1 m down the fall, the edge of a ribbon, a pool, and its part
// that no water lands in.
out float fallen;
out float side;
out float pool;
out float calm;
out float depth;
out vec3 corner;

void main() {
  world = vertexPosition;
  normal = vertexNormal;
  flow = vertexTexCoord;
  middle = vertexTexCoord2;
  lands = vertexTangent.w;
  fallen = vertexColor.r;
  side = vertexColor.g;
  calm = vertexColor.b;
  pool = vertexColor.a;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
  corner = vertexTangent.xyz;
}
