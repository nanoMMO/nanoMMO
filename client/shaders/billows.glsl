// The surface of a lobe, as the union of balls about its middle.

// Middles and radii, for a lobe of about radius 1.
uniform vec4 bumps[22];

vec3 Turned(vec4 turn, vec3 v) {
  return v + 2.0 * cross(turn.xyz, cross(turn.xyz, v) + turn.w * v);
}

// Distance to the surface in a direction. `lumps` is the height of the bumps in
// [0, 1]. `crease` is how far the surface is over the ball next to it, 0 in the
// crease between two.
float Bulge(vec3 way, float lumps, out vec3 normal, out float crease) {
  float most = 0.0;
  float next = 0.0;
  vec3 middle = vec3(0.0);
  for (int i = 0; i < 22; ++i) {
    vec3 at = bumps[i].xyz * mix(0.4, 1.0, lumps);
    float radius = bumps[i].w + (1.0 - lumps) * 0.6 * length(bumps[i].xyz);
    float along = dot(way, at);
    float inside = radius * radius - dot(at, at) + along * along;
    float far = inside > 0.0 ? along + sqrt(inside) : 0.0;
    if (far > most) {
      next = most;
      most = far;
      middle = at;
    } else {
      next = max(next, far);
    }
  }
  most = max(most, 0.3);
  normal = normalize(most * way - middle);
  crease = most - next;
  return most;
}
