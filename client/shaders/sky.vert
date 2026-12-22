#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
out vec3 direction;
out vec3 corner;

void main() {
  direction = vertexPosition;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  int nth = gl_VertexID % 3;
  corner = vec3(nth == 0, nth == 1, nth == 2);
}
