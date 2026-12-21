#version 330
// The first texture coordinate has the glow past white.

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec4 color;
out float glow;
out float depth;

void main() {
  color = vertexColor;
  glow = vertexTexCoord.x;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
