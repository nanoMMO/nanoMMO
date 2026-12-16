#version 330
// A light from above and to the side, with enough of it everywhere that the
// side in shadow still shows its shape.

in vec3 normal;
uniform vec4 colDiffuse;
out vec4 color;
void main() {
  float light = max(dot(normalize(normal), normalize(vec3(0.4, 1.0, 0.3))), 0.0);
  color = vec4(colDiffuse.rgb * (0.45 + 0.55 * light), colDiffuse.a);
}
