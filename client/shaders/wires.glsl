// The view for nerds, which shows each triangle's edges over the picture or
// alone. A change of look goes out over the ground as a wave.

// The wave's middle, and in meters how far it has come and how far it goes.
uniform vec4 wave;
// The look behind the wave and the look ahead of it, which are 0 for the
// picture, 1 with its wires and 2 for the wires alone, and then a wire's width
// in pixels.
uniform vec3 wires;

const vec3 kBlank = vec3(0.010, 0.014, 0.024);
const vec3 kFront = vec3(0.3, 0.8, 1.0);

// How much of the pixel a wire covers, and how far the look is to wires alone.
vec2 wired = vec2(0.0);

// In meters past the wave's front, or under 0 ahead of it.
float Behind(vec2 at) {
  return wave.z - distance(at, wave.xy);
}

// The corner is 1 at one of the triangle's corners and 0 at its other two. The
// glow is the wave's front, from 0 to 1, and far is the fog, from 0 to 1.
vec3 WiredAs(vec3 shown, vec3 own, vec3 corner, float look, float glow,
             float far) {
  vec3 change = max(fwidth(corner), vec3(1e-6));
  vec3 near = corner / change;
  float edge = min(near.x, min(near.y, near.z));
  float thick = wires.z * (1.0 + 1.6 * glow);
  float line = 1.0 - smoothstep(thick - 0.6, thick + 0.6, edge);
  // Triangles a few pixels across would fill in.
  float dense = max(change.x, max(change.y, change.z));
  line *= mix(1.0, 0.18, smoothstep(0.08, 0.45, dense));
  float lined = min(look, 1.0);
  float alone = max(look - 1.0, 0.0);
  vec3 ink = mix(own, own / max(max(own.r, own.g), max(own.b, 0.3)), 0.7);
  vec3 over = mix(shown, vec3(1.0), 0.4) + 0.06;
  vec3 under = mix(mix(shown, 0.74 * shown, lined), kBlank, alone);
  vec3 drawn = mix(over, mix(ink, kBlank, far), alone);
  wired = vec2(line * lined, alone);
  return mix(under, drawn, line * lined) + kFront * glow * (0.3 + 1.5 * line);
}

vec3 Wired(vec3 shown, vec3 own, vec3 corner, float behind, float far) {
  if (wires.x + wires.y <= 0.0) {
    return shown;
  }
  // The front fades out at the end of its way.
  float going = 1.0 - smoothstep(0.75 * wave.w, wave.w, wave.z);
  float front = exp(-behind * behind / 5.0);
  // The new look comes in over the 20 m behind the front.
  float trail = behind > 0.0 ? exp(-behind / 9.0) : 1.0;
  float look = mix(wires.x, wires.y, trail);
  float glow = going * max(front, behind > 0.0 ? 0.45 * trail : 0.0);
  return WiredAs(shown, own, corner, look, glow, far);
}
