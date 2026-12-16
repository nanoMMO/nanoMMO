#version 330
// A quad's colour is its vertices', and its glow above that rides in the first
// texture coordinate, letting glows past white bloom. Far off it fades into the
// fog, or out altogether where it's added onto what's behind.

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
