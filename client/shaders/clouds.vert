#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 world;
out vec3 corner;
// The way out of the ball, for the looks of style.glsl.
out vec3 puffed;

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  puffed = mat3(matModel) * vertexPosition;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  int nth = gl_VertexID % 3;
  corner = vec3(nth == 0, nth == 1, nth == 2);
}
