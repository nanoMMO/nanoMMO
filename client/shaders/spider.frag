#version 330

in vec3 normal;
uniform vec4 colDiffuse;
out vec4 color;
void main() {
  float light = max(dot(normalize(normal), normalize(vec3(0.4, 1.0, 0.3))), 0.0);
  color = vec4(colDiffuse.rgb * (0.45 + 0.55 * light), colDiffuse.a);
}
