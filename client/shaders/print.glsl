// A woodblock print's part of flat color: a few inks that the land's colors
// are pulled to, strokes cut across the edge of a shade, a sky wiped from deep
// to pale, and mist left as bare paper. Style in style.h has what goes in
// these, and the inks are the land's, by the hour.

// In the order of Ink in style.h.
const int kPaper = 0;
const int kKey = 1;
const int kGround = 2;
const int kEarth = 3;
const int kFoliage = 4;
const int kShadow = 5;
const int kAccent = 6;
const int kSky = 7;
// By day, which a color is matched to, and at this hour, which it's drawn in.
uniform vec3 styleInksByDay[8];
uniform vec3 styleInks[8];
// The shadow's ink as stone, plaster and snow take it, slate under a high sun.
uniform vec3 styleStone;
// How far the land's colors and a figure's are pulled to the inks, how long
// the strokes at a shade's edge are, and whether the moon is up.
uniform vec4 stylePrint;
// The way the camera looks, and the way up the picture with how far the
// picture's top is from the middle, as 1 over the tangent.
uniform vec3 styleAhead;
uniform vec4 styleTop;

bool Printed() {
  return stylePrint.x > 0.0;
}

float PrintDice(float n) {
  return fract(sin(n * 91.345) * 47453.5453);
}

// The dark side of an ink. A squared color keeps the hue as it darkens,
// where green mixed with the violet of the shadow's block would turn gray. The
// block prints the shade of what has little hue, such as stone and snow.
vec3 PrintShade(vec3 ink) {
  float most = max(ink.r, max(ink.g, ink.b));
  float least = min(ink.r, min(ink.g, ink.b));
  float hue = smoothstep(0.25, 0.55, (most - least) / max(most, 1e-3));
  vec3 deep = mix(0.55 * ink * ink / max(StyleLuma(ink), 1e-3),
                  styleInks[kKey], 0.25);
  vec3 block = 0.8 * mix(ink, styleStone, 0.75);
  return mix(block, deep, hue);
}

// A color in the light and in the shade, as the ink nearest to it by day is
// at this hour. `to` is from 0 to 1, how far it's pulled.
void PrintInks(vec3 own, float to, out vec3 light, out vec3 shade) {
  float value = max(StyleLuma(own), 0.03);
  vec3 hue = own / value;
  vec3 ink = vec3(0.0);
  float total = 0.0;
  for (int i = 0; i < 8; ++i) {
    vec3 by_day = styleInksByDay[i];
    float its = max(StyleLuma(by_day), 0.03);
    vec3 apart = hue - by_day / its;
    float near = exp(-14.0 * dot(apart, apart) -
                     5.0 * (value - its) * (value - its));
    // The ink keeps some of how light the color is, and what's much darker
    // than the ink has a little of the key printed over it.
    float as_light = value / its;
    vec3 printed = styleInks[i] * clamp(as_light, 0.5, 1.22);
    ink += near * mix(printed, styleInks[kKey],
                      0.3 * (1.0 - smoothstep(0.35, 0.8, as_light)));
    total += near;
  }
  ink /= max(total, 1e-5);
  // What has little color, such as stone, plaster and snow, is
  // printed from the shadow's block, thinned to bare paper for white.
  float most = max(own.r, max(own.g, own.b));
  float least = min(own.r, min(own.g, own.b));
  float plain = 1.0 - smoothstep(0.1, 0.28, (most - least) / max(most, 1e-3));
  ink = mix(ink, mix(styleStone, styleInks[kPaper],
                     smoothstep(0.22, 0.8, value)),
            plain);
  light = mix(own * styleLight, ink, to);
  shade = mix(own * styleShade, PrintShade(ink), to);
}

// The same for what's known to be one ink, such as the turf.
void PrintInk(vec3 own, int which, float to, out vec3 light, out vec3 shade) {
  float its = max(StyleLuma(styleInksByDay[which]), 0.03);
  vec3 ink = styleInks[which] * clamp(StyleLuma(own) / its, 0.8, 1.2);
  light = mix(own * styleLight, ink, to);
  shade = mix(own * styleShade, PrintShade(ink), to);
}

// Gives an ink part of the hue of what it prints, `by` from 0 to 1 of the way
// that `own` is from that ink by day. Moonlight leaves a third of it, and a
// ceiling of cloud a bit more than half.
vec3 PrintHue(vec3 ink, vec3 own, int which, float by) {
  vec3 by_day = styleInksByDay[which];
  vec3 apart = own / max(StyleLuma(own), 1e-3) -
               by_day / max(StyleLuma(by_day), 1e-3);
  float left = by * mix(1.0, 0.33, stylePrint.w) * (1.0 - 0.45 * styleSoft);
  return max(ink + left * StyleLuma(ink) * apart, vec3(0.0));
}

// How far the edge of a shade is pushed into the light at a place, as strokes
// that taper to a point. `along` runs along the edge, in strokes, and `gone`
// is from 0 to 1 for a place too far to show them.
float PrintCut(float along, float gone) {
  float nth = floor(along);
  float across = abs(fract(along) - 0.5) * 2.0;
  // A stroke takes from a third to two thirds of the place, and some places
  // are left bare.
  float wide = mix(0.32, 0.66, PrintDice(nth));
  float reach = mix(0.45, 1.0, PrintDice(nth + 17.0)) *
                step(0.22, PrintDice(nth + 31.0));
  return stylePrint.z * reach * max(1.0 - across / wide, 0.0) * (1.0 - gone);
}

// The grain of the block, from 0 to 1, which runs along `at.x`.
float PrintGrain(vec2 at) {
  vec2 p = at * vec2(1.0, 26.0);
  p.y += 2.5 * sin(p.x * 0.7 + 1.3) + 1.2 * sin(p.x * 1.9);
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  vec2 dice = vec2(12.9898, 78.233);
  float a = fract(sin(dot(i, dice)) * 43758.5453);
  float b = fract(sin(dot(i + vec2(1.0, 0.0), dice)) * 43758.5453);
  float c = fract(sin(dot(i + vec2(0.0, 1.0), dice)) * 43758.5453);
  float d = fract(sin(dot(i + vec2(1.0, 1.0), dice)) * 43758.5453);
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// The palest of the sky, along the horizon.
vec3 PrintHorizon() {
  return mix(styleInks[kPaper], styleInks[kSky], 0.2);
}

// The haze that far water goes into. The moonlit sky is printed much paler
// than `fog`, and the haze is a tone deeper than that sky, as it is by day.
vec3 PrintHaze(vec3 fog) {
  return mix(fog, 0.86 * PrintHorizon(), stylePrint.w * (1.0 - styleSoft));
}

// The sky wiped by hand from a deep ink at the top of the picture to pale at
// the horizon, with a band of the accent along it while the sun is low and a
// wide moon by night. `sky` is that of the game and `own` what it has without
// the sun, moon and stars, which are kept.
vec3 PrintSky(vec3 sky, vec3 own, vec3 look, float clear) {
  float up = max(look.y, 0.0);
  float around = atan(look.z, look.x);
  float grain = PrintGrain(vec2(around * 2.0, up)) - 0.5;
  // From the picture's middle at 0 to the top at 1.
  float rise = dot(look, styleTop.xyz) / max(dot(look, styleAhead), 0.05) *
               styleTop.w;
  // The wipe's edge is as uneven as a wet block leaves it.
  float wiped = max(smoothstep(0.1, 0.75, up + 0.035 * grain),
                    smoothstep(0.3, 1.05, rise + 0.05 * grain) *
                        smoothstep(0.0, 0.12, up));
  vec3 paper = styleInks[kPaper];
  vec3 printed = mix(PrintHorizon(), styleInks[kSky],
                     wiped * (0.7 + 0.3 * wiped));
  float low = (1.0 - smoothstep(0.05, 0.4, styleSun.y)) * (1.0 - stylePrint.w);
  printed = mix(printed, styleInks[kAccent],
                0.6 * low * (1.0 - smoothstep(0.0, 0.2, up + 0.02 * grain)));
  printed *= 1.0 + 0.06 * grain * (0.3 + 0.7 * wiped);
  vec3 color = sky + (printed - own) * clear;
  if (stylePrint.w > 0.5) {
    float to_moon = dot(look, normalize(styleSun));
    // A halo left pale round it, and the moon as bare paper.
    color = mix(color, paper, 0.3 * smoothstep(0.955, 0.9965, to_moon) * clear);
    float edge = 0.5 * fwidth(to_moon);
    color = mix(color, paper * 1.25 + 0.1,
                smoothstep(0.9972 - edge, 0.9972 + edge, to_moon) * clear);
  }
  return color;
}

// Coverage of strokes that taper at both ends, one to a cell and none in some.
// `cells` go along the strokes and across them. A stroke is up to `wide` of a
// cell to each side, and `most` pixels.
float PrintStrokes(vec2 cells, float share, float wide, float most) {
  vec2 cell = mod(floor(cells), 512.0);
  float dice = PrintDice(cell.x * 13.0 + cell.y * 57.0);
  vec2 inside = fract(cells) - 0.5;
  inside.y += 0.25 * (PrintDice(dice * 91.0) - 0.5);
  float reach = 0.2 + 0.28 * PrintDice(dice * 37.0);
  // A stroke grows out of nothing where the share does.
  float taper = max(1.0 - abs(inside.x) / reach, 0.0) *
                smoothstep(0.0, 0.12, share + dice - 1.0);
  float pixel = max(fwidth(cells.y), 1e-4);
  float half_wide = clamp(wide * taper, 0.6 * pixel, most * pixel);
  return step(0.001, taper) *
         (1.0 - smoothstep(0.6 * half_wide, half_wide, abs(inside.y)));
}

// Water in flat bands of the sky's ink, with what's bright on it broken into
// strokes.
vec3 PrintBands(vec3 water, vec3 at, float full) {
  float much = StyleLuma(water) / full;
  vec3 deep = mix(styleInks[kSky], styleInks[kShadow], 0.35);
  vec3 band = mix(deep, styleInks[kSky], smoothstep(0.3, 0.32, much));
  band = mix(band, mix(styleInks[kSky], styleInks[kPaper], 0.45),
             smoothstep(0.78, 0.84, much));
  vec3 printed = mix(band, water, 0.36);
  // What's bright, such as a window or a cloud at sunset, broken up near the
  // camera, where the strokes are wider than a pixel.
  float bright = smoothstep(0.8, 0.9, much);
  float gap = PrintStrokes(vec2(at.x * 0.2, at.z * 0.8), 0.7, 0.24, 7.0) *
              (1.0 - smoothstep(30.0, 70.0, distance(at, styleEye)));
  return mix(printed, mix(band, water, 0.92), bright * (1.0 - 0.75 * gap));
}

// The white on water, which is bare paper in the sun and turns bluer the less
// light there is. Paper that's dimmed alone would turn brown. `shade` is from 0
// in the light to 1.
vec3 PrintFoam(float full, float shade) {
  float dark = 1.0 - min(full, 1.0);
  return mix(styleInks[kPaper], styleInks[kSky],
             0.1 + 0.35 * shade + 0.35 * dark) *
         (1.0 - 0.4 * dark);
}

// The bands, with ripples cut across them as long strokes of bare paper, which
// lie still on the water.
vec3 PrintWater(vec3 water, vec3 at, float full) {
  float ripple = PrintStrokes(vec2(at.x * 0.14, at.z * 0.5), 0.4, 0.05, 2.6) *
                 (1.0 - smoothstep(45.0, 100.0, distance(at, styleEye)));
  return mix(PrintBands(water, at, full), PrintFoam(full, 0.0), 0.6 * ripple);
}
