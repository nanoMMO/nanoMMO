#version 330
// A fall's stream, a sheet that the client lays across the top of its hill
// and bends over the lip and down into its pool (Falls in falls.cc), which
// carries how long the water takes to come to each corner and how far across
// the stream it is.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 world;
out vec3 normal;
// In seconds, how long the water takes to come here from the source, and in
// metres, across the stream from its middle.
out vec2 flow;
// How far it has fallen, from 0 on the hill's top to 1 a metre down the fall,
// how far out to its edge, from 0 in its middle to 1, and how far it has
// welled up out of the ground at its source, from 0 to 1.
out float fallen;
out float side;
out float spring;
out float depth;

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  normal = mat3(matModel) * vertexNormal;
  flow = vertexTexCoord;
  fallen = vertexColor.r;
  side = vertexColor.g;
  spring = vertexColor.a;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
