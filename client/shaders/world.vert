#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Where in the model, which is a unit across, and how big it's drawn.
out vec3 local;
out vec3 extent;

void main() {
  normal = mat3(matNormal) * vertexNormal;
  color = vertexColor;
  local = vertexPosition;
  extent = vec3(length(matModel[0].xyz), length(matModel[1].xyz),
                length(matModel[2].xyz));
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
