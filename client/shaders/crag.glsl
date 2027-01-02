// Bare rock on the hills of a land. On level ground it is cracked into blocks
// some 3 m across. On a slope its beds stick out as ledges, one over another.
//
//    \~~~/ \~    /      level, with turf along the cracks
//   __/ \___/ \_/_
//                  \____~~~    the top of a ledge, with turf at its back
//                  |  |  \     its face, with the cracks between two blocks
//                  |__|___\____~~~
//
// The mesh has the color of the rock at its corners with the share of rock in
// the alpha, and the color of the turf in the second texture coordinates.

// A triangle without rock has this alpha at its corners.
const float kSoil = 185.0 / 255.0;
const float kBareFrom = 186.0 / 255.0;
const float kBareTo = 246.0 / 255.0;
// A boulder has the share of moss on its top in the alpha.
const float kBoulderFrom = 121.0 / 255.0;
const float kBoulderTo = 184.0 / 255.0;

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

// A block seen from above, whose sides go straight down through all beds.
struct CragBlock {
  vec3 dice;
  // Meters to its side.
  float side;
};

CragBlock CragBlockAt(vec3 at, float rough) {
  // In meters. The middles keep to the inner half of their cells, which leaves
  // four cells to look in.
  const vec2 kSize = vec2(3.4, 2.6);
  // Bends the sides, and makes some blocks much larger than others.
  vec2 bent = at.xz + 2.6 * (vec2(StyleNoise(at * 0.37 + 3.0),
                                  StyleNoise(at * 0.37 + 23.0)) - 0.5) +
              0.2 * rough;
  vec2 where = bent / kSize;
  vec2 home = floor(where - 0.5);
  float nearest = 99.0;
  float second = 99.0;
  vec2 to = vec2(0.0);
  vec2 beside = vec2(0.0);
  CragBlock block = CragBlock(vec3(0.0), 0.0);
  for (int k = 0; k < 4; ++k) {
    vec2 cell = home + vec2(k & 1, k >> 1);
    vec3 dice = CragDice(vec3(cell, 7.0));
    vec2 way = (cell + 0.25 + 0.5 * dice.xy - where) * kSize;
    float far = dot(way, way);
    if (far < nearest) {
      second = nearest;
      beside = to;
      nearest = far;
      to = way;
      block.dice = dice;
    } else if (far < second) {
      second = far;
      beside = way;
    }
  }
  block.side = 0.5 * (second - nearest) / max(length(beside - to), 1e-3);
  return block;
}

// The ledge that a place on a slope belongs to.
struct CragLedge {
  vec3 dice;
  // 0 on its face and 1 on its top.
  float top;
  // Meters along the slope from its edge, and to the foot of the next one.
  float edge;
  float foot;
};

// `steep` is the sine of the slope.
CragLedge CragLedgeAt(vec3 at, CragBlock block, float rough, float steep,
                      float pixel_size) {
  const float kBed = 1.3;
  // The beds dip a little, and a block has slipped up or down along its sides.
  float bed = (at.y + dot(at.xz, vec2(0.09, -0.05)) +
               1.5 * StyleNoise(at * 0.17 + 31.0) + 0.1 * rough +
               0.8 * block.dice.z) / kBed;
  // Thin ones and thick ones.
  bed += 0.38 * sin(1.9 * bed);
  CragLedge ledge;
  ledge.dice = CragDice(vec3(floor(bed), 100.0 * block.dice.xy));
  bed = fract(bed);
  // A face takes up more of a steep slope.
  float face = clamp((steep - 0.12) / 0.8, 0.03, 0.75) *
               (0.8 + 0.4 * ledge.dice.x);
  float meters = kBed / max(steep, 0.1);
  ledge.edge = (bed - face) * meters;
  ledge.foot = (1.0 - bed) * meters;
  ledge.top = smoothstep(-pixel_size, pixel_size, ledge.edge);
  return ledge;
}

// How light a face is by the way it is turned. Lit as a shape, one away from
// the sun would be black beside its top.
float CragFace(vec3 facing, vec3 toward, vec3 dice, float steep) {
  vec3 lean = vec3(1.1, 0.0, 1.1) * (dice - 0.5);
  vec3 front = normalize(vec3(facing.x, 0.0, facing.z) +
                         steep * (lean + vec3(0.0, 0.5, 0.0)) + 1e-4);
  return (0.5 + 0.42 * smoothstep(-0.5, 0.9, dot(front, toward))) *
         (0.86 + 0.28 * dice.x);
}

// From 1 on a line to 0 past `wide` meters beside it.
float CragLine(float away, float wide, float pixel_size) {
  return 1.0 - smoothstep(wide, wide + 0.015 + pixel_size, away);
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
  if (past < -0.25) {
    return crag;
  }
  float close = 1.0 - smoothstep(0.08, 0.4, pixel_size);
  float rough = StyleNoise(at * 3.7 + 9.0) - 0.5;
  float steep = sqrt(max(1.0 - facing.y * facing.y, 0.0));
  float ledges = smoothstep(0.16, 0.36, steep);
  CragBlock block = CragBlockAt(at, rough);
  CragLedge ledge = CragLedgeAt(at, block, rough, steep, pixel_size);

  // Turf grows along the cracks of level rock and at the back of a ledge.
  float cracks = -0.72 * exp(-block.side / 0.13);
  float backs = mix(0.14, -0.1 - 0.5 * exp(-ledge.foot / 0.5), ledge.top);
  past += 0.16 * rough + mix(cracks, backs * mix(0.4, 1.0, close), ledges);
  crag.shows = smoothstep(-soft, soft, past);

  float leans = mix(0.35, 0.25 * (1.0 - ledge.top), ledges);
  crag.facing = normalize(facing + leans * (ledge.dice - 0.5));
  float face = CragFace(facing, toward, ledge.dice, steep);
  crag.tone = mix(0.86 + 0.26 * ledge.dice.x,
                  mix(face, 1.0 + 0.1 * ledge.dice.x, ledge.top), ledges);
  // Weathered patches.
  float worn = StyleNoise(at * vec3(1.1, 2.3, 1.1) + 41.0) + 0.6 * rough;
  crag.tone *= 1.0 - 0.065 * close * smoothstep(0.55, 0.565, worn);
  // An edge catches the light, and a foot is in the dark.
  crag.tone *= 1.0 + 0.16 * ledges * close *
                         CragLine(abs(ledge.edge), 0.05, pixel_size);
  crag.tone *= 1.0 - 0.45 * ledges * close *
                         CragLine(ledge.foot + 0.05 * rough, 0.05, pixel_size);
  // Between two blocks, but for the tops of ledges.
  float open = 0.012 + 0.05 * max(rough + 0.1, 0.0);
  crag.tone *= 1.0 - 0.5 * (1.0 - ledges * ledge.top) * close *
                         CragLine(block.side, open, pixel_size);
  // The shade of the turf's lip.
  crag.tone *= mix(0.74, 1.0, smoothstep(0.04, 0.04 + soft, past));
  return crag;
}

// One stone, with moss in tongues on what faces up, cracks that end, and worn
// patches. `moss` is from 0 to 1.
Crag BoulderAt(vec3 at, vec3 facing, float moss, float pixel_size) {
  Crag crag = Crag(1.0, facing, 1.0);
  float soft = clamp(0.5 * pixel_size, 0.006, 0.2);
  float close = 1.0 - smoothstep(0.03, 0.12, pixel_size);
  float rough = StyleNoise(at * 6.1 + 9.0) - 0.5;

  float past = -1.0;
  if (moss > 0.0) {
    past = 1.3 * (facing.y - 0.85) + 1.4 * (moss - 0.5) +
           1.1 * (StyleNoise(at * 1.3 + 17.0) - 0.5) + 0.22 * rough;
    crag.shows = 1.0 - smoothstep(-soft, soft, past);
  }
  // Where a noise is 0 it draws a line, and a second one ends it.
  float open = 0.04 * (StyleNoise(at * 0.9 + 87.0) - 0.45);
  if (open * close > 0.0) {
    const vec3 kSize = vec3(0.8, 0.55, 0.8);
    vec3 run = at * kSize + 61.0;
    float line = StyleNoise(run) - 0.5 + 0.07 * rough;
    // Meters to it, by how fast the noise changes.
    vec2 turns = vec2(StyleNoise(run + vec3(0.04, 0.0, 0.04)),
                      StyleNoise(run + vec3(0.0, 0.055, 0.0))) -
                 StyleNoise(run);
    float meters = abs(line) * 0.1 / max(length(turns), 0.004);
    crag.tone *= 1.0 - 0.5 * close * smoothstep(0.0, 0.004, open) *
                           CragLine(meters, open, pixel_size);
  }
  float worn = StyleNoise(at * vec3(1.3, 2.6, 1.3) + 41.0) + 0.5 * rough;
  crag.tone *= 1.0 + 0.1 * close * smoothstep(0.62, 0.635, worn) -
               0.1 * close * (1.0 - smoothstep(0.34, 0.355, worn));
  // The shade of the moss's lip.
  crag.tone *= mix(1.0, 0.76, smoothstep(-0.06 - soft, -0.05, past));
  return crag;
}
