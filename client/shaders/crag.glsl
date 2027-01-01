// Bare rock on the hills of a land, in blocks some 3 m across. A block leans
// a different way, which puts it in the light or in the shade as a whole.
//
//   ~~~~\_,~~~~~\__,~~    turf with a ragged edge, whose shade is on the rock
//     \~~~/ \~    /       and which grows along the cracks of level rock
//   __/  \    \__/  \_    blocks, lighter along the edges toward the sun
//     \   \___/  \__/     bare cracks on a steep side
//
// The mesh has the color of the rock at its corners with the share of rock in
// the alpha, and the color of the turf in the second texture coordinates.

const float kBareFrom = 186.0 / 255.0;
const float kBareTo = 246.0 / 255.0;

struct Crag {
  // 0 on turf and 1 on rock.
  float shows;
  // What it's lit by.
  vec3 facing;
  // Multiplies the color of the rock.
  float tone;
};

vec3 CragDice(vec3 cell) {
  vec3 p = fract(cell * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yxz + 33.33);
  return fract((p.xxy + p.yxx) * p.zyx);
}

// `share` is from 0 to 1, `toward` is the way to the sun, and `pixel_size` is
// in meters.
Crag CragAt(vec3 at, vec3 facing, vec3 toward, float share, float pixel_size) {
  Crag crag = Crag(0.0, facing, 1.0);
  // Tongues of turf some meters long, whose rims are uneven as well.
  float level = smoothstep(0.7, 0.92, facing.y);
  float past = share - 0.5 +
               mix(0.5, 1.15, level) * (StyleNoise(at * 0.24 + 5.0) - 0.54) +
               0.32 * (StyleNoise(at * 1.1) - 0.5);
  float soft = clamp(0.5 * pixel_size, 0.012, 0.2);
  if (past < -0.1) {
    return crag;
  }
  // In meters, the size of a block. Their middles keep to the inner half of
  // their cells, which leaves eight cells to look in.
  const vec3 kBlock = vec3(3.4, 1.7, 2.6);
  // Bends the edges, and makes some blocks much larger than others.
  vec3 bent = at + vec3(2.6, 0.0, 2.6) *
                       (vec3(StyleNoise(at * 0.37 + 3.0), 0.5,
                             StyleNoise(at * 0.37 + 23.0)) - 0.5);
  float rough = StyleNoise(at * 3.7 + 9.0) - 0.5;
  bent.xz += 0.22 * rough;
  vec3 where = bent / kBlock;
  vec3 home = floor(where - 0.5);
  float nearest = 99.0;
  float second = 99.0;
  vec3 to = vec3(0.0);
  vec3 beside = vec3(0.0);
  vec3 lean = vec3(0.0);
  for (int k = 0; k < 8; ++k) {
    vec3 cell = home + vec3(k & 1, (k >> 1) & 1, k >> 2);
    vec3 dice = CragDice(cell);
    vec3 way = (cell + 0.25 + 0.5 * dice - where) * kBlock;
    float far = dot(way, way);
    if (far < nearest) {
      second = nearest;
      beside = to;
      nearest = far;
      to = way;
      lean = dice - 0.5;
    } else if (far < second) {
      second = far;
      beside = way;
    }
  }
  float tint = lean.x + 0.5;
  vec3 between = beside - to;
  float apart = max(length(between), 1e-3);
  // Meters to the edge of the block.
  float edge = 0.5 * (second - nearest) / apart;
  // Turf grows along the cracks, less so away from its edge.
  past += 0.16 * rough - 0.72 * level * exp(-edge / 0.13);
  crag.shows = smoothstep(-soft, soft, past);

  float close = 1.0 - smoothstep(0.05, 0.3, pixel_size);
  float open = 0.012 + 0.05 * max(rough + 0.1, 0.0);
  float crack = (1.0 - smoothstep(open, open + 0.015 + pixel_size, edge)) *
                close;
  float rim = (1.0 - smoothstep(0.09, 0.1 + pixel_size, edge + 0.08 * rough)) *
              close;
  // Little on level ground, where a single block in the shade is like a hole.
  lean *= mix(0.35, 1.0, close) * (1.0 - 0.65 * level);
  crag.facing = normalize(facing + lean);
  crag.tone = 0.86 + 0.26 * tint;
  // Weathered patches.
  float worn = StyleNoise(at * vec3(1.1, 2.3, 1.1) + 41.0) + 0.6 * rough;
  crag.tone *= 1.0 - 0.065 * close * smoothstep(0.55, 0.565, worn);
  crag.tone *= 1.0 + 0.2 * rim * dot(between, toward) / apart;
  crag.tone *= 1.0 - 0.5 * crack;
  // The shade of the turf's lip.
  crag.tone *= mix(0.74, 1.0, smoothstep(0.04, 0.04 + soft, past));
  return crag;
}
