#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
out vec3 normal;
out vec3 color;
// How much light it gives off, how glossy it is, and how much of it is left.
out vec3 how;
out vec3 world;
out float depth;

void main() {
  normal = vertexNormal;
  color = vertexColor.rgb;
  how = vertexTangent.xyz;
  world = vertexPosition;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
