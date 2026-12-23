#version 330
// A square round each light, from above.

// The places and the reaches, in meters, and the colors, each with its row in
// sights, below 0 for a light that the land is painted with and 1 less than
// that for one on the figures alone.
uniform vec4 lights[64];
uniform vec4 colors[64];
// The middle's x and z, and a meter as a share of the picture.
uniform vec3 place;
out vec2 at;
flat out vec4 light;
flat out vec4 shine;

void main() {
  light = lights[gl_InstanceID];
  shine = colors[gl_InstanceID];
  int corner = gl_VertexID % 6;
  at = vec2(corner == 1 || corner == 2 || corner == 4 ? 1.0 : -1.0,
            corner == 2 || corner == 4 || corner == 5 ? 1.0 : -1.0);
  vec2 ground = light.xz + at * light.w;
  gl_Position = vec4(2.0 * (ground - place.xy) * place.z, 0.0, 1.0);
}
