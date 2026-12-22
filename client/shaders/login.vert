#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec2 uv;
out vec4 color;
out vec3 world;
out float depth;

void main() {
  uv = vertexTexCoord;
  color = vertexColor;
  world = vertexPosition;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
