// The windows of a castle as pieces of colored glass in lead, by meters from
// the middle of the sill. masonry.glsl draws them from both sides.

const vec3 kRuby = vec3(0.80, 0.05, 0.08);
const vec3 kCobalt = vec3(0.07, 0.17, 0.70);
const vec3 kAzure = vec3(0.26, 0.56, 0.92);
const vec3 kEmerald = vec3(0.05, 0.46, 0.22);
const vec3 kAmber = vec3(1.0, 0.56, 0.08);
const vec3 kStraw = vec3(1.0, 0.84, 0.42);
const vec3 kPearl = vec3(0.96, 0.93, 0.82);
const float kTurn = 6.2831853;

struct Pane {
  vec3 stain;
  // In meters to the nearest lead.
  float edge;
  float dice;
};

// Lays a piece over what is there. `inside` is in meters from the outline, and
// under 0 out of it.
void Cut(inout Pane pane, float inside, vec3 stain, float dice) {
  if (inside > 0.0) {
    pane = Pane(stain, inside, dice);
  } else {
    pane.edge = min(pane.edge, -inside);
  }
}

// Leads a piece in two.
void Part(inout Pane pane, float away) { pane.edge = min(pane.edge, abs(away)); }

float InBox(vec2 p, vec2 middle, vec2 size) {
  vec2 left = size - abs(p - middle);
  return min(left.x, left.y);
}

// A drop that ends in a point at the top, `wide` at the belly.
float InDrop(vec2 p, float wide, float tall) {
  float up = clamp(p.y / tall, 0.0, 1.0);
  float half_ = wide * sqrt(up) * (1.0 - up) * 2.6;
  return min(0.8 * (half_ - abs(p.x)), 0.6 * min(p.y, tall - p.y));
}

// A crescent that opens upward.
float InMoon(vec2 p, float size) {
  return min(size - length(p), length(p - vec2(0.0, 0.34 * size)) - 0.84 * size);
}

// Gold rays round the hub that turn to a blue sky further out.
Pane Sky(vec2 p, float size, bool night) {
  const float kRays = 20.0;
  float far = length(p);
  float turn = atan(p.x, p.y) / kTurn * kRays;
  float ray = floor(turn + 0.5);
  float ring = floor(log(max(far / size, 0.02)) / log(1.55));
  float low = size * pow(1.55, ring);
  float dice = Dice(vec2(ray, ring) + 31.0);
  bool odd = mod(ray + ring, 2.0) > 0.5;
  vec3 stain = ring < 0.0   ? (odd ? kStraw : kPearl)
               : ring < 1.0 ? (odd ? kAmber : kStraw)
               : ring < 2.0 ? (night ? (odd ? kCobalt : kAzure)
                                     : (odd ? kPearl : kAzure))
               : ring < 3.0 ? (odd ? kAzure : kCobalt)
                            : (odd ? kCobalt : 0.7 * kCobalt);
  Pane pane = Pane(stain, min(far - low, 0.55 * low), dice);
  Part(pane, 1.55 * low - far);
  Part(pane, (0.5 - abs(turn - ray)) * kTurn / kRays * far);
  // A star in some of the outer pieces.
  if (ring >= 2.0 && dice > 0.62) {
    float at = ray / kRays * kTurn;
    vec2 star = p - 1.27 * low * vec2(sin(at), cos(at));
    Cut(pane, 0.075 * size - 0.7 * (abs(star.x) + abs(star.y)), kStraw, 0.9);
  }
  return pane;
}

// Bands of waves, with the light of what stands over them in the middle.
void Lake(inout Pane pane, vec2 at, float level, float size) {
  float swell = 0.035 * size * sin(at.x * 5.2 / size + 0.6);
  float down = level + swell - at.y;
  if (down <= 0.0) {
    pane.edge = min(pane.edge, -down);
    return;
  }
  float tall = 0.2 * size;
  float row = floor(down / tall);
  float bend = 0.04 * size * sin(at.x * 7.0 / size + 2.1 * row) * step(0.5, row);
  row = floor(max(down + bend, 0.0) / tall);
  float f = (down + bend) - row * tall;
  float x = at.x / (0.62 * size) + 0.5 * mod(row, 2.0);
  float k = floor(x);
  float dice = Dice(vec2(k, row) + 3.0);
  vec3 stain = mod(row, 3.0) < 0.5   ? kAzure
               : mod(row, 3.0) < 1.5 ? kCobalt
                                     : mix(kCobalt, kEmerald, 0.55);
  pane = Pane(stain, min(f, tall - f), dice);
  Part(pane, min(x - k, k + 1.0 - x) * 0.62 * size);
  float path = size * (0.3 - 0.035 * row) * (0.75 + 0.5 * Dice(vec2(row, 8.0)));
  Cut(pane, min(path - abs(at.x), min(f, tall - f)),
      mod(row, 2.0) < 0.5 ? kStraw : kAmber, dice);
}

// Candlemere's crescent as a boat on the lake, with a flame for a sail.
Pane FlameOnTheLake(vec2 at, float size, float tall, bool night) {
  vec2 p = at - vec2(0.0, 0.56 * tall);
  Pane pane = Sky(p, 0.62 * size, night);
  Lake(pane, at, 0.56 * tall - 0.62 * size, size);
  float moon = InMoon(p + vec2(0.0, 0.06 * size), 0.68 * size);
  Cut(pane, moon, kStraw, 0.6);
  if (moon > 0.0) {
    Part(pane, abs(abs(p.x) - 0.36 * size));
  }
  vec2 fire = p + vec2(0.0, 0.46 * size);
  Cut(pane, InDrop(fire, 0.36 * size, 1.26 * size), kRuby, 0.7);
  Cut(pane, InDrop(fire - vec2(0.0, 0.04 * size), 0.25 * size, 0.92 * size),
      kAmber, 0.6);
  Cut(pane, InDrop(fire - vec2(0.0, 0.08 * size), 0.14 * size, 0.56 * size),
      kPearl, 0.9);
  return pane;
}

void Tower(inout Pane pane, vec2 p, float wide, float tall, float roof,
           float dice) {
  Cut(pane, InBox(p, vec2(0.0, 0.5 * tall), vec2(wide, 0.5 * tall)),
      dice > 0.5 ? kPearl : mix(kPearl, kAzure, 0.35), dice);
  if (abs(p.x) < wide && p.y > 0.0 && p.y < tall) {
    float row = p.y / (1.1 * wide);
    Part(pane, (0.5 - abs(fract(row) - 0.5)) * 1.1 * wide);
  }
  float up = p.y - tall;
  float eave = 1.35 * wide * (1.0 - up / roof);
  Cut(pane, min(up, 0.85 * (eave - abs(p.x))), kRuby, dice);
  Cut(pane, InBox(p, vec2(0.0, 0.72 * tall), vec2(0.3 * wide, 0.42 * wide)),
      kAmber, 0.9);
}

// The castle over the lake, before a low moon.
Pane CastleOnTheLake(vec2 at, float size, float tall, bool night) {
  float level = 0.3 * tall;
  Pane pane = Sky(at - vec2(0.0, 0.66 * tall), 0.62 * size, night);
  float hill = level + size * (0.34 - 0.2 * abs(at.x) / size +
                               0.05 * sin(at.x * 6.0 / size));
  Cut(pane, 0.9 * (hill - at.y), kEmerald, Dice(vec2(floor(at.x / size * 3.0), 1.0)));
  if (at.y < hill) {
    Part(pane, (0.5 - abs(fract(at.x / size * 3.0) - 0.5)) * size / 3.0);
  }
  vec2 p = at - vec2(0.0, level + 0.2 * size);
  vec2 side = vec2(abs(p.x), p.y);
  Tower(pane, side - vec2(0.74 * size, -0.05 * size), 0.11 * size, 0.62 * size,
        0.42 * size, 0.4);
  Cut(pane, InBox(side, vec2(0.42 * size, 0.2 * size),
                  vec2(0.24 * size, 0.24 * size)),
      kPearl, 0.3);
  Tower(pane, side - vec2(0.42 * size, 0.0), 0.13 * size, 0.92 * size,
        0.5 * size, 0.6);
  Tower(pane, p, 0.2 * size, 1.3 * size, 0.72 * size, 0.8);
  Lake(pane, at, level, size);
  return pane;
}

// A rose tree, whose roots go down to the water.
Pane RoseTree(vec2 at, float size, float tall, bool night) {
  float level = 0.2 * tall;
  vec2 p = at - vec2(0.0, 0.58 * tall);
  Pane pane = Sky(p, 0.98 * size / 1.55, night);
  Lake(pane, at, level, size);
  float up = at.y - level + 0.16 * size;
  float trunk = size * (0.09 + 0.5 * exp(-up / (0.2 * size)));
  Cut(pane, min(0.8 * (trunk - abs(at.x)), min(up, 0.58 * tall - at.y)),
      vec3(0.52, 0.24, 0.1), 0.5);
  // The crown in rings of leaves, with a rose on each second one.
  float far = length(p) / size;
  if (far < 0.88) {
    float ring = far < 0.3 ? 0.0 : far < 0.6 ? 1.0 : 2.0;
    float from = ring * 0.3;
    float to = ring < 1.5 ? from + 0.3 : 0.88;
    float leaves = ring < 0.5 ? 6.0 : ring < 1.5 ? 12.0 : 18.0;
    float turn = atan(p.x, p.y) / kTurn * leaves + 0.5 * mod(ring, 2.0);
    float leaf = floor(turn + 0.5);
    float dice = Dice(vec2(leaf, ring) + 13.0);
    pane = Pane(dice < 0.5 ? kEmerald : mix(kEmerald, kStraw, 0.28),
                min(far - from + step(ring, 0.5), to - far) * size, dice);
    Part(pane, (0.5 - abs(turn - leaf)) * kTurn / leaves * far * size);
    if (ring > 0.5 && mod(leaf, 2.0) < 0.5) {
      float at_ = (leaf - 0.5 * mod(ring, 2.0)) / leaves * kTurn;
      vec2 rose = p / size - 0.5 * (from + to) * vec2(sin(at_), cos(at_));
      float wide = ring < 1.5 ? 0.1 : 0.095;
      Cut(pane, (wide - length(rose)) * size, kRuby, dice);
      Cut(pane, (0.4 * wide - length(rose)) * size, kStraw, 0.8);
    }
  } else {
    Part(pane, (far - 0.88) * size);
  }
  return pane;
}

// Colored pieces along the edge of a light, `in_` meters from it.
void Border(inout Pane pane, float in_, float along, float wide, vec3 one,
            vec3 other) {
  const float kLine = 0.034;
  if (in_ < wide) {
    float k = floor(along / 0.24);
    float f = along / 0.24 - k;
    pane = Pane(mod(k, 2.0) < 0.5 ? one : other, min(in_ + 0.02, wide - in_),
                Dice(vec2(k, 47.0)));
    Part(pane, min(f, 1.0 - f) * 0.24);
  } else {
    Cut(pane, min(in_ - wide, wide + kLine - in_) + 0.004, kPearl, 0.7);
  }
}

// What goes in a round, in shares of the radius.
void Motif(inout Pane pane, vec2 p, float size, float which, vec3 one) {
  float far = length(p);
  float angle = atan(p.x, p.y);
  if (which < 1.0) {
    float turn = angle / kTurn * 6.0;
    float at = floor(turn + 0.5) / 6.0 * kTurn;
    vec2 petal = p - 0.46 * vec2(sin(at), cos(at));
    Cut(pane, (0.25 - length(petal)) * size, one, 0.6);
    Cut(pane, (0.24 - far) * size, kStraw, 0.8);
  } else if (which < 2.0) {
    Cut(pane, InMoon(p + vec2(0.0, 0.08), 0.68) * size, kStraw, 0.7);
    Cut(pane, InDrop(p + vec2(0.0, 0.34), 0.2, 1.0) * size, one, 0.6);
  } else {
    float fold = abs(fract(angle / kTurn * 8.0 + 0.5) - 0.5) * 2.0;
    float reach = mix(0.78, 0.34, fold);
    Cut(pane, 0.6 * (reach - far) * size,
        fract(angle / kTurn * 8.0) < 0.5 ? kStraw : kAmber, 0.8);
    Cut(pane, (0.16 - far) * size, one, 0.6);
  }
}

// Rounds one over the other in a trellis, for windows of one light or two.
Pane Rounds(vec2 at, float size, float tall, float lights, vec3 one, vec3 other,
            float dice) {
  float wide = 2.0 * size / lights;
  float light = floor((at.x + size) / wide);
  float x = at.x + size - (light + 0.5) * wide;
  float border = clamp(0.13 * wide, 0.045, 0.1);
  float field = 0.5 * wide - border - 0.034;
  float count = max(1.0, floor(tall / (1.75 * wide) + 0.5));
  float part = tall / count;
  float row = clamp(floor(at.y / part), 0.0, count - 1.0);
  float y = at.y - (row + 0.5) * part;
  vec2 grid = vec2(x + y, x - y) / (0.72 * field);
  vec2 cell = floor(grid);
  vec2 from = min(grid - cell, cell + 1.0 - grid);
  float cell_dice = Dice(cell + vec2(row * 7.0, light) + 2.0);
  Pane pane = Pane(mod(cell.x + cell.y, 2.0) < 0.5 ? kPearl
                                                   : mix(kPearl, other, 0.42),
                   min(from.x, from.y) * 0.51 * field, cell_dice);
  vec2 p = vec2(x, y) / field;
  float far = length(p);
  float inside = (0.98 - far) * field;
  Cut(pane, inside, kStraw, 0.5 + 0.5 * step(0.0, p.x));
  if (inside > 0.0) {
    float turn = atan(p.x, p.y) / kTurn * 8.0;
    Part(pane, (0.5 - abs(fract(turn) - 0.5)) * kTurn / 8.0 * far * field);
  }
  Cut(pane, (0.8 - far) * field, other, 0.4);
  Motif(pane, p / 0.8, 0.8 * field, mod(row + light + floor(dice * 3.0), 3.0), one);
  Border(pane, 0.5 * wide - abs(x), at.y, border, one, other);
  return pane;
}

// Clear for the most part, for the rooms that people live and work in.
Pane Clear(vec2 at, float size, float tall, vec3 one, vec3 other) {
  float across = 0.62 * tall;
  bool head = at.y > across;
  float low = head ? across : 0.0;
  float high = head ? tall : across;
  float x = abs(at.x) - 0.5 * size;
  float y = at.y - 0.5 * (low + high);
  vec2 grid = vec2(x + 0.62 * y, x - 0.62 * y) / 0.2;
  vec2 cell = floor(grid);
  vec2 from = min(grid - cell, cell + 1.0 - grid);
  float dice = Dice(cell + step(0.0, at.x) * 5.0 + 4.0);
  Pane pane = Pane(dice < 0.3 ? mix(kPearl, kStraw, 0.5) : kPearl,
                   min(from.x, from.y) * 0.17, dice);
  if (head) {
    vec2 p = vec2(x, y) / (0.34 * size);
    Cut(pane, (1.0 - length(p)) * 0.34 * size, other, 0.5);
    Motif(pane, p, 0.34 * size, at.x < 0.0 ? 1.0 : 0.0, one);
  }
  float in_ = min(0.5 * size - abs(x), 0.5 * (high - low) - abs(y));
  Border(pane, in_, at.y + at.x, 0.05, one, other);
  return pane;
}

// By the rings and the spokes of the tracery.
Pane Rose(vec2 p, float size) {
  float spokes = size > 2.2 ? 12.0 : 8.0;
  float far = length(p) / size;
  float turn = atan(p.y, p.x) / kTurn * spokes;
  float spoke = floor(turn + 0.5);
  float gap = floor(turn);
  bool odd = mod(gap, 2.0) > 0.5;
  float dice = Dice(vec2(mod(gap + spokes, spokes), 61.0));
  Pane pane;
  if (far < 0.24) {
    pane = Pane(kCobalt, (0.24 - far) * size, 0.5);
    Motif(pane, p / (0.25 * size), 0.25 * size, 0.0, kRuby);
    return pane;
  }
  float to_spoke = (0.5 - abs(fract(turn) - 0.5)) * kTurn / spokes * far * size;
  if (far < 0.66) {
    bool inner = far < 0.45;
    pane = Pane(inner ? (odd ? kAmber : kStraw) : (odd ? kCobalt : kAzure),
                min(min(far - 0.24, 0.66 - far) * size, to_spoke), dice);
    Part(pane, (far - 0.45) * size);
    float at = (gap + 0.5) / spokes * kTurn;
    float away = length(p / size - 0.45 * vec2(cos(at), sin(at)));
    Cut(pane, (0.1 - away) * size, kRuby, dice);
    Cut(pane, (0.045 - away) * size, kStraw, 0.8);
    return pane;
  }
  // The arches at the ends of the spokes, and what is left between them.
  float along = clamp((far - 0.66) / 0.27, 0.0, 1.0);
  float arch = 0.5 * (1.0 - along * along);
  float off = abs(turn - spoke);
  bool petal = mod(spoke, 2.0) < 0.5;
  pane = Pane(petal ? kEmerald : mix(kEmerald, kAzure, 0.5),
              min(far - 0.66, 1.0 - far) * size, dice);
  Part(pane, to_spoke + 1.0 - step(0.93, far));
  float inside = min((arch - off) * 0.8 * kTurn / spokes * far, far - 0.66) * size;
  Cut(pane, inside, petal ? kRuby : kCobalt, dice);
  float at = spoke / spokes * kTurn;
  vec2 heart = p / size - 0.765 * vec2(cos(at), sin(at));
  Cut(pane, (0.062 - length(heart)) * size, petal ? kStraw : kPearl, 0.7);
  if (far > 0.94) {
    float k = floor(turn * 3.0);
    pane = Pane(mod(k, 2.0) < 0.5 ? kRuby : kStraw,
                min(far - 0.94, 1.02 - far) * size, 0.6);
    Part(pane, (0.5 - abs(fract(turn * 3.0) - 0.5)) * kTurn / spokes / 3.0 * size);
  }
  return pane;
}

// `coded` has a quarter of half the width and a sixteenth of the height, in
// meters, and the kind with a dice. `Glazed` in openings.cc writes it.
Pane Glazing(vec2 at, vec3 coded, out vec3 far_off) {
  float size = 4.0 * coded.r;
  float tall = 16.0 * coded.g;
  float code = floor(coded.b * 255.0 + 0.5);
  float kind = floor(code / 80.0);
  float dice = (code - 80.0 * kind) / 80.0;
  bool night = fract(dice * 7.0) < 0.5;
  vec3 one = night ? kRuby : kCobalt;
  vec3 other = night ? kCobalt : dice < 0.5 ? kRuby : kEmerald;
  if (kind > 1.5) {
    far_off = vec3(0.5, 0.3, 0.36);
    return Rose(at - vec2(0.0, 0.5 * tall), size);
  }
  if (kind > 0.5) {
    far_off = vec3(0.86, 0.78, 0.62);
    return Clear(at, size, tall, one, other);
  }
  if (size < 1.1) {
    far_off = mix(kPearl, 0.5 * (one + other), 0.55);
    return Rounds(at, size, tall, size > 0.5 ? 2.0 : 1.0, one, other, dice);
  }
  far_off = vec3(0.42, 0.44, 0.6);
  // Without ?:, which WebGL doesn't take for structs.
  Pane pane;
  if (dice < 0.34) {
    pane = FlameOnTheLake(at, size, tall, night);
  } else if (dice < 0.67) {
    pane = CastleOnTheLake(at, size, tall, night);
  } else {
    pane = RoseTree(at, size, tall, night);
  }
  if (at.y < tall - 1.8 * size) {
    Border(pane, min(size - abs(at.x), at.y), at.y + abs(at.x), 0.09, kRuby,
           kCobalt);
  }
  return pane;
}
