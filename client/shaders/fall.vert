#version 330
// The sheet that Falls in falls.cc lays over its hill and into its pool.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 world;
out vec3 normal;
// In seconds from the source, and in meters across the stream from its middle.
out vec2 flow;
// From 0 to 1, a meter down the fall, at the edge and out of the ground.
out float fallen;
out float side;
out float spring;
// From 0 to 1, where the fall of a floating island has thinned out to nothing.
out float thinned;
out float depth;
out vec3 corner;

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  normal = mat3(matModel) * vertexNormal;
  flow = vertexTexCoord;
  fallen = vertexColor.r;
  side = vertexColor.g;
  spring = vertexColor.a;
  thinned = vertexColor.b;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
  corner = vertexTangent.xyz;
}
