// The surface of a lobe, as the union of balls about its middle.

// Middles and radii, for a lobe of about radius 1.
uniform vec4 bumps[22];

vec3 Turned(vec4 turn, vec3 v) {
  return v + 2.0 * cross(turn.xyz, cross(turn.xyz, v) + turn.w * v);
}

// Distance to the surface in a direction. `lumps` is the height of the bumps in
// [0, 1].
float Bulge(vec3 way, float lumps, out vec3 normal) {
  float most = 0.3;
  vec3 middle = vec3(0.0);
  for (int i = 0; i < 22; ++i) {
    vec3 at = bumps[i].xyz * mix(0.4, 1.0, lumps);
    float radius = bumps[i].w + (1.0 - lumps) * 0.6 * length(bumps[i].xyz);
    float along = dot(way, at);
    float inside = radius * radius - dot(at, at) + along * along;
    float far = inside > 0.0 ? along + sqrt(inside) : 0.0;
    if (far > most) {
      most = far;
      middle = at;
    }
  }
  normal = normalize(most * way - middle);
  return most;
}
