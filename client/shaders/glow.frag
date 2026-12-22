#version 330
// The light that reaches each place, and where from, for lights to add up in.

in vec2 at;
flat in vec4 light;
flat in vec3 shine;
layout(location = 0) out vec4 color;
layout(location = 1) out vec4 from;

void main() {
  float fall = max(1.0 - length(at), 0.0);
  color = vec4(shine * fall * fall, 0.0);
  // Weighed by how bright each is, which leaves the brightest to say.
  float weight = max(color.r, max(color.g, color.b));
  from = vec4(-at.x * light.w, light.y, -at.y * light.w, 1.0) * weight;
}
