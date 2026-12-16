#version 330
// Cel shading's outlines: each vertex pushed out along its normal, in metres,
// so that the model is drawn a little bigger.

in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float thickness;
out float depth;

void main() {
  vec3 normal = normalize(mat3(matNormal) * vertexNormal);
  vec4 at = matModel * vec4(vertexPosition, 1.0)
          + vec4(normal * thickness, 0.0);
  gl_Position = matProjection * matView * at;
  depth = gl_Position.w;
}
