#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
// Meters along the stroke, and from -1 at one side to 1 at the other.
out vec2 along;
// The alpha is how much of it is left.
out vec4 color;
flat out int style;
flat out vec3 how;
out float depth;

void main() {
  along = vertexTexCoord;
  color = vertexColor;
  style = int(vertexTangent.x * 255.0 + 0.5);
  how = vec3(vertexTangent.y * 4.0, vertexTangent.zw);
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
