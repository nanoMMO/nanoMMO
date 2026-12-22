#version 330
// The vertex shader lights a blade, which leaves little for each pixel.

in vec3 shown;
out vec4 color;

void main() {
  color = vec4(shown, 1.0);
}
