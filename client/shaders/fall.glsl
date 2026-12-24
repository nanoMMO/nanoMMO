// The strands of falling water, which fall.vert moves its body by and fall.frag
// shades.

// sea.frag's hash.
uint Hash(uint x) {
  x ^= x >> 16u;
  x *= 0x7FEB352Du;
  x ^= x >> 15u;
  x *= 0x846CA68Bu;
  x ^= x >> 16u;
  return x;
}

// Value noise, from 0 to 1.
float Noise(vec2 at) {
  vec2 corner = floor(at);
  vec2 t = at - corner;
  t = t * t * (3.0 - 2.0 * t);
  float values[4];
  for (int i = 0; i < 4; ++i) {
    vec2 c = corner + vec2(float(i & 1), float(i >> 1));
    values[i] = float(Hash(uint(int(c.x)) * 73856093u ^
                           uint(int(c.y)) * 19349663u) >> 8u) /
                16777216.0;
  }
  return mix(mix(values[0], values[1], t.x), mix(values[2], values[3], t.x),
             t.y);
}

// How far out the water is at a place, from 0 in a furrow to 1 on a ridge.
// Ridges stay along the fall, with clumps of water that come down them. `at` is
// in seconds from the source and in meters across.
float Strands(vec2 at, float seconds) {
  float ridges = Noise(vec2(at.y * 2.1 + 40.0, at.x * 0.45));
  float clumps = Noise(vec2(at.y * 1.2 + 80.0, (at.x - seconds) * 2.4));
  return 0.6 * ridges + 0.4 * clumps;
}
