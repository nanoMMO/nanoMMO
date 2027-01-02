// Bark in the coordinates of its limb, which stay on the wood as the camera
// moves. BarkGrain in bark.h packs them.
//
//   grain.x   64 * kind + grooves around the limb, 1 to 62
//   grain.y   meters along the limb from the ground
//
// Kinds:  0 none, 1 long grooves, 2 scales, 3 bands, 4 burnt scales, 5 sawn
//
// SawnGrain packs the sawn end of a log, in place of the grooves as steps of
// 2 cm to the right of the heart, from 32 on, and as meters up from it.
highp vec2 barkGrain = vec2(0.0);
// Units of barkGrain per pixel, and the size of a pixel on the surface in
// meters.
vec3 barkPixel = vec3(0.0);

// Meters from one groove to the next on a limb of a usual size.
const float kGroove = 0.16;

const float kSawnFrom = 320.0;
const float kSawnStep = 0.02;
// Meters from one ring to the next on a sawn end, on average.
const float kRing = 0.034;

// For barkPixel.z, from the units of barkGrain.x per pixel.
float BarkMeters(float across) {
  if (barkGrain.x >= kSawnFrom) {
    return across * kSawnStep;
  }
  return across * 0.6 * kGroove;
}

struct Bark {
  // Coverage by the cuts between the ridges, and by the ridges' lit edges.
  float cut;
  float edge;
  // Of the ridge or the scale, from -1 to 1.
  float tone;
};

// Of the pixel, for the styles.
Bark barkHere = Bark(0.0, 0.0, 0.0);

float BarkDice(vec2 cell) {
  vec3 p = fract(vec3(cell.xyx) * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y) * p.z);
}

// Value noise from -1 to 1.
float BarkWave(float t, float row) {
  float i = floor(t);
  float f = t - i;
  f = f * f * (3.0 - 2.0 * f);
  return 2.0 * mix(BarkDice(vec2(i, row)), BarkDice(vec2(i + 1.0, row)), f) -
         1.0;
}

// Coverage of a pixel by a line, for widths under a pixel too.
float BarkLine(float off, float half_wide, float pixel) {
  return clamp((half_wide - off) / pixel + 0.5, 0.0, 1.0) *
         min(2.0 * half_wide / pixel, 1.0);
}

// Cuts that run along the limb, break off, fork and part around knots. They're
// `wide` times as far apart as the grooves of barkGrain.
Bark Grooved(vec2 at, float wide, float deep, float bold) {
  float pixel = max(barkPixel.x / wide, 1e-3);
  vec2 place = vec2(at.x / wide, at.y / (0.5 + 0.5 * wide));
  // A knot in some squares of 5 grooves by 2.4 m, away from their edges.
  vec2 square = vec2(5.0, 2.4);
  vec2 cell = floor(place / square);
  float which = BarkDice(cell + 71.0 * wide);
  float knot = 0.0;
  float ring = 0.0;
  if (which < 0.34) {
    vec2 off = place - (cell + vec2(0.5, 0.3 + 1.1 * which)) * square;
    // In radii of the knot, 0.7 of a groove across and twice as tall.
    vec2 round = vec2(off.x / 0.7, off.y / 0.24);
    float out_of = length(round);
    knot = 1.0 - smoothstep(0.9, 1.0, out_of);
    float across = pixel / 0.7;
    ring = max(BarkLine(abs(out_of - 0.86), 0.13, across),
               BarkLine(out_of, 0.34, across));
    place.x -= sign(off.x) * 0.75 * exp(-0.55 * round.y * round.y) *
               exp(-abs(off.x) * 0.8);
  }
  float nth = floor(place.x);
  float seed = BarkDice(vec2(nth, 3.0 + 7.0 * wide));
  float along = place.y / mix(0.8, 2.0, seed) + 13.0 * seed;
  float part = floor(along);
  float t = along - part;
  float dice = BarkDice(vec2(nth + 57.0 * part, 11.0 + wide));
  float across = place.x - nth;
  float middle = 0.5 + 0.2 * BarkWave(place.y * 1.7, nth) +
                 0.07 * BarkWave(place.y * 6.1, nth + 40.0);
  float off = across - middle;
  // Deep where the knife went in, and running out to a point.
  float taper = smoothstep(0.0, 0.1, t) * (1.0 - smoothstep(0.45, 0.98, t));
  float half_wide = mix(0.075, 0.18, deep) * (0.6 + 0.8 * fract(dice * 7.0)) *
                    taper * (1.0 + 0.45 * bold) *
                    (1.0 + 0.7 * exp(-0.8 * max(at.y, 0.0))) *
                    step(fract(dice * 13.0), mix(0.72 - 0.2 * bold, 1.0, deep));
  float cut = BarkLine(abs(off), half_wide, pixel);
  if (dice < 0.4) {
    float side = dice < 0.2 ? 1.0 : -1.0;
    float apart = side * 0.36 * smoothstep(0.25, 0.75, t);
    cut = max(cut, BarkLine(abs(off - apart), 0.7 * half_wide *
                                                  smoothstep(0.25, 0.4, t),
                            pixel));
  }
  float edge = BarkLine(abs(off - half_wide - 0.07), 0.5 * half_wide, pixel);
  // A ridge lies between two cuts, and its tone changes slowly along it.
  float ridge = nth + step(0.0, off);
  return Bark(mix(cut, ring, knot), edge * (1.0 - knot),
              clamp(1.6 * BarkWave(place.y * 0.7, ridge + 80.0), -1.0, 1.0));
}

// Plates in columns of uneven rows, as on an old fir or a pine.
Bark Scaled(vec2 at, float wide, float deep, float bold) {
  vec2 size = vec2(2.0, 0.3) * wide;
  vec2 pixel = max(barkPixel.xy / size, 1e-3);
  float x = at.x / size.x + 0.17 * BarkWave(at.y / size.y * 0.55, 5.0) +
            0.05 * BarkWave(at.y / size.y * 2.3, 6.0);
  float nth = floor(x);
  float across = x - nth;
  float first = BarkDice(vec2(nth, 21.0 + wide));
  float up = at.y / size.y;
  // Its lower end is ragged, slants one way or the other and hangs a little.
  float y = up * mix(0.6, 1.35, first) + 7.0 * first +
            0.45 * BarkWave(up * 0.45, nth + 50.0) +
            0.7 * (across - 0.5) * BarkWave(up * 0.6, nth + 60.0) +
            0.12 * BarkWave(at.x * 2.6 + 1.7 * up, nth + 65.0) +
            0.4 * across * (1.0 - across);
  float row = floor(y);
  float t = y - row;
  float dice = BarkDice(vec2(nth + 31.0 * row, 23.0 + wide));
  float strong = (0.5 + 1.0 * dice) *
                 step(fract(dice * 11.0), mix(0.75, 1.0, deep));
  // Thick at one end and thin at the other.
  float lean = dice > 0.5 ? across : 1.0 - across;
  float under = mix(0.05, 0.11, deep) * (1.0 + 0.6 * bold) * strong *
                smoothstep(0.0, 0.12, across) *
                (1.0 - smoothstep(0.88, 1.0, across)) * mix(0.35, 1.3, lean);
  float cut = BarkLine(t, under, pixel.y);
  float beside = mix(0.045, 0.075, deep) * (1.0 + 0.8 * bold) *
                 (0.5 + fract(dice * 23.0)) *
                 step(fract(dice * 37.0), mix(0.7, 1.0, deep)) *
                 (1.0 - smoothstep(0.75, 1.0, t));
  cut = max(cut, BarkLine(across, beside, pixel.x));
  float edge = BarkLine(abs(t - under - 0.1), 0.4 * under, pixel.y);
  return Bark(cut, edge, 2.0 * fract(dice * 5.0) - 1.0);
}

// Dashes across the limb and a few dark scars, as on a birch.
Bark Banded(vec2 at, float wide, float deep) {
  vec2 size = vec2(3.0, 0.13) * wide;
  vec2 pixel = max(barkPixel.xy / size, 1e-3);
  float y = at.y / size.y + 0.25 * BarkWave(at.x * 0.5, 9.0);
  float row = floor(y);
  float x = at.x / size.x + 5.0 * BarkDice(vec2(row, 33.0));
  float nth = floor(x);
  float dice = BarkDice(vec2(nth, row + 35.0));
  float t = abs(x - nth - 0.5) * 2.0;
  float long_way = mix(0.35, 0.95, fract(dice * 7.0));
  float half_wide = mix(0.06, 0.2, fract(dice * 17.0)) *
                    sqrt(max(1.0 - t * t / (long_way * long_way), 0.0)) *
                    step(dice, mix(0.34, 0.5, deep));
  half_wide *= dice < 0.05 ? 2.6 : 1.0;
  float cut = BarkLine(abs(y - row - 0.5), half_wide, pixel.y);
  return Bark(cut, 0.0, BarkWave(at.y * 1.3, 37.0));
}

Bark BarkOf(float kind, vec2 at, float wide, float deep, float bold) {
  if (kind > 2.5 && kind < 3.5) {
    return Banded(at, wide, deep);
  }
  if (kind > 1.5) {
    return Scaled(at, wide, deep, bold);
  }
  return Grooved(at, wide, deep, bold);
}

// The end of a log, in meters from its heart. Its rings are uneven and run out
// in places, and the cracks of dry wood open toward the bark.
Bark Sawn(vec2 at) {
  float pixel = max(barkPixel.z, 1e-4);
  float turn = atan(at.y, at.x + 1e-5);
  float out_of = length(at);
  float round = out_of * (1.0 + 0.06 * sin(2.0 * turn + 0.7) +
                          0.035 * sin(3.0 * turn + 2.1));
  float place = round / kRing + 0.4 * BarkWave(11.0 * round, 91.0);
  float nth = floor(place);
  float dice = BarkDice(vec2(nth, 93.0));
  float strong = clamp(0.7 + 0.6 * sin(turn + 40.0 * dice) +
                           0.3 * sin(2.0 * turn + 90.0 * dice), 0.0, 1.0);
  float half_wide = kRing * mix(0.07, 0.17, fract(dice * 7.0)) * strong;
  float cut = BarkLine(abs(place - nth - 0.5) * kRing, half_wide, pixel) *
              (1.0 - smoothstep(0.3, 0.7, pixel / kRing));
  for (int k = 0; k < 3; ++k) {
    float ray = 2.2 * float(k) + 0.6 + 0.12 * BarkWave(14.0 * out_of, float(k));
    vec2 way = vec2(cos(ray), sin(ray));
    float open = dot(at, way) - 0.03 - 0.035 * float(k);
    cut = max(cut, BarkLine(abs(at.x * way.y - at.y * way.x),
                            0.04 * max(open, 0.0), pixel));
  }
  cut = max(cut, BarkLine(out_of, 0.011, pixel));
  return Bark(cut, 0.0, BarkWave(16.0 * round, 95.0));
}

// `deep` is from 0 on the lit side to 1 in the shade, which has more cuts, and
// `bold` is 1 for fewer and wider ones. From afar the cuts merge into wider
// ones, twice as far apart each time, before they'd be narrower than about two
// pixels.
Bark BarkAt(float deep, float bold) {
  Bark bark = Bark(0.0, 0.0, 0.0);
  float left = 1.0 - smoothstep(0.1, 0.25, barkPixel.z);
  if (left <= 0.0) {
    return bark;
  }
  if (barkGrain.x >= kSawnFrom) {
    bark = Sawn(vec2((barkGrain.x - kSawnFrom - 32.0) * kSawnStep, barkGrain.y));
    bark.cut *= left;
    return bark;
  }
  float kind = floor(barkGrain.x / 64.0);
  vec2 at = vec2(barkGrain.x - 64.0 * kind, barkGrain.y);
  float level =
      clamp(log2(max(barkPixel.z / (0.13 * kGroove), 1e-3)), 0.0, 3.0);
  float next = smoothstep(0.35, 0.65, fract(level));
  for (int k = 0; k < 2; ++k) {
    float share = left * (k == 0 ? 1.0 - next : next);
    if (share > 0.0) {
      Bark one =
          BarkOf(kind, at, exp2(floor(level) + float(k)), deep, bold);
      bark.cut += share * one.cut;
      bark.edge += share * one.edge;
      bark.tone += share * one.tone;
    }
  }
  return bark;
}

const vec3 kBarkMoss = vec3(0.36, 0.46, 0.2);
const vec3 kLichen = vec3(0.62, 0.66, 0.54);

// Coverage by moss, on the side away from the midday sun near the ground, and
// by round spots of lichen higher up.
vec2 BarkGrowth(vec3 at, vec3 facing) {
  if (barkGrain.x > 256.0) {
    return vec2(0.0);
  }
  float up = barkGrain.y;
  float moss = 0.0;
  if (up < 5.0) {
    float north = dot(facing, vec3(0.0, 0.25, -1.0));
    float patchy = 0.5 + 0.35 * BarkWave(at.y * 1.6 + at.x * 2.3, 71.0) +
                   0.25 * BarkWave(at.z * 3.1 - at.y * 0.9 + at.x * 1.1, 72.0);
    moss = smoothstep(0.62, 0.72, patchy + 0.42 * north - 0.16 * up + 0.12) *
           (1.0 - smoothstep(3.0, 5.0, up));
  }
  float lichen = 0.0;
  float pixel = max(barkPixel.z, 1e-4);
  if (up > 0.8 && pixel < 0.03) {
    vec2 spots = vec2(barkGrain.x / 2.5, up / 0.5);
    vec2 cell = floor(spots);
    float dice = BarkDice(cell + 81.0);
    if (dice < 0.12) {
      vec2 off = (spots - cell - 0.5) * vec2(2.5 * kGroove, 0.5);
      float turn = atan(off.y, off.x + 1e-4);
      // Ragged, and even where the turn starts over.
      float wide = (0.05 + 0.1 * fract(dice * 9.0)) *
                   (1.0 + 0.3 * BarkWave(1.6 * turn, dice * 90.0) *
                              smoothstep(-3.1, -2.2, turn) *
                              (1.0 - smoothstep(2.2, 3.1, turn)));
      lichen = 0.3 * clamp((wide - length(off)) / pixel + 0.5, 0.0, 1.0) *
               (1.0 - smoothstep(0.012, 0.03, pixel));
    }
  }
  return vec2(moss, lichen);
}
