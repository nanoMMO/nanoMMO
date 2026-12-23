#version 330
// The light that reaches each place, and where from, for lights to add up in.

in vec2 at;
flat in vec4 light;
flat in vec4 shine;
// How far a light gets before a wall, as a share of its reach, by the way.
uniform sampler2D sights;
layout(location = 0) out vec4 color;
layout(location = 1) out vec4 from;

void main() {
  float far = length(at);
  float fall = max(1.0 - far, 0.0);
  fall *= fall;
  float wall = texture(sights, vec2(atan(at.y, at.x) / 6.2831853, fract(abs(shine.a)))).r;
  // In meters, for the wall itself to be lit and the edge to be soft.
  fall *= 1.0 - smoothstep(0.2, 0.9, (far - wall) * light.w);
  color = vec4(shine.rgb * fall, 0.0);
  // Weighed by how bright each is, which leaves the brightest to say.
  float weight = max(color.r, max(color.g, color.b));
  from = vec4(-at.x * light.w, light.y, -at.y * light.w, 1.0) * weight;
  // How much of it the land has already, and twice that for the figures' own.
  color.a = weight * (shine.a < -1.0 ? 2.0 : shine.a < 0.0 ? 1.0 : 0.0);
}
