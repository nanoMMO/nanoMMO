#version 330
// Lit flat by triangle, like the ground, and colored by the water's depth.

in vec3 world;
in float depth;
in float gap;
in float under;
flat in float crest;
in vec3 corner;
#ifdef JOINED
// Of the northern water, that of the land and the southern one, and their mix.
uniform vec4 deeps[3];
uniform vec4 shallows[3];
uniform vec4 edges[3];
vec4 deep;
vec4 shallow;
vec4 edge;
float glint;
#else
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform float glint;
#endif
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform vec3 zenith;
// From above, as glow.frag added it up.
uniform highp sampler2D glowColor;
uniform vec3 glowPlace;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
uniform vec3 eye;
uniform float reach;
// From 0 to 1, the share of the view from above.
uniform float above;
uniform vec4 crust;
uniform float plate;
uniform vec4 seam;
uniform float seamGlow;
uniform float seamWidth;
uniform float drift;
// The border with water that the crust cools down to. The z, 1 for a border to
// the north and -1 for one to the south, or 0 without one, and the land's
// western and eastern edge.
uniform vec4 cooling;
// The water's deep color and the glint.
uniform vec4 cooled;
uniform float bubbles;
uniform float bubbleSpacing;
uniform float haze;
// Where each started, when, and how strong, as Wake in wake.h keeps them, with
// twice the course of a swimmer added to the last.
uniform vec4 ripples[96];
uniform int rippleCount;
// Where falls come in, in x and z, and from there to their right-hand edges.
uniform vec4 plunges[4];
uniform int plungeCount;
// Above 0, it draws the heat's bend into the heat frame in place of the color.
uniform float heatPass;
// What the camera would see in still water, turned left to right.
uniform mediump sampler2D reflection;
// Share of it beside the sky alone, in [0, 1].
uniform float reflecting;
uniform mat4 matView;
uniform mat4 matProjection;
// 1 for a camera under water.
uniform float underwater;
// As in world.frag.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowTexel;
uniform float shadowDepth;
uniform float shadowStrength;
out vec4 pixel;

#include "waves.glsl"
#include "light_net.glsl"
#include "wires.glsl"
#include "style.glsl"

// The share of the waves' slope that bends a reflection, and in meters, how far
// off what it shows is taken to be.
const float kBend = 0.2;
const float kAway = 10.0;
// In meters of water, how far light goes before the deep color takes over.
const float kClearness = 0.7;
// In meters along the ground, the foam's average width.
const float kFoam = 0.3;
// In seconds, for a bubble to swell, and for the molten rock to show.
const float kSwelling = 2.0;
const float kBurst = 0.6;
// The most that a pixel covers of a plate, as a share of the width.
const float kFinest = 0.03;
// In seconds, as Wake::kLife, and in meters a second.
const float kRippleLife = 7.0;
const float kRippleSpeed = 0.7;
// Wake::kCourses.
const float kCourses = 64.0;
// Meters from a fall to the last of the foam, between two lines of it, and how
// many lines set out in a second.
const float kChurns = 6.0;
const float kLinesApart = 1.1;
const float kLinesOut = 0.5;

// Light left over the deep in the view from above.
const float kOverTheDeep = 0.62;

// Light left in a shadow on the water.
const float kShaded = 0.55;

// From 0 to 1, the vertex shader's waves, but smooth across each face.
float Swell(vec2 at) {
  return 0.5 + 0.5 * WaveOf(at, wavelength, pace);
}

// Of the same waves, with small ones over them that the faces are too large for.
vec2 Slope(vec2 at) {
#ifdef JOINED
  vec3 shares = SharesAt(at.y);
  vec2 slope = vec2(0.0);
  for (int i = 0; i < 3; ++i) {
    if (shares[i] > 0.0) {
      slope += shares[i] * SlopeOf(at, swells[i].x, swells[i].y, swells[i].z);
    }
  }
#else
  vec2 slope = SlopeOf(at, height, wavelength, pace);
#endif
  float t = seconds * pace;
  slope += 0.05 * vec2(sin(at.x * 2.3 + at.y * 1.1 + t * 1.9),
                       cos(at.y * 3.1 - at.x * 0.8 + t * 2.3));
  return slope;
}

// Sunlight past the shadow map, with an edge that the waves bend.
float Sunned() {
  if (shadowStrength <= 0.0) {
    return 1.0;
  }
  vec2 bend = 0.6 * Slope(world.xz);
  vec4 seen = lightSpace * vec4(world.x + bend.x, 0.0, world.z + bend.y, 1.0);
  vec3 at = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(at.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.88, 1.0, max(edge.x, edge.y));
  if (fade <= 0.0 || at.z >= 1.0) {
    return 1.0;
  }
  float texel = 1.0 / float(textureSize(shadowMap, 0).x);
  float bias = 2.0 * shadowTexel / shadowDepth;
  float lit = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 shift = texel * (vec2(float(i & 1), float(i >> 1)) * 1.5 - 0.75);
    lit += texture(shadowMap, vec3(at.xy + shift, at.z - bias));
  }
  return mix(1.0, 0.25 * lit, shadowStrength * fade);
}

vec3 Glowing(vec2 ground) {
  if (glowPlace.z <= 0.0) {
    return vec3(0.0);
  }
  vec2 at = (ground - glowPlace.xy) * glowPlace.z + 0.5;
  vec2 edge = abs(at - 0.5);
  vec3 glow = texture(glowColor, at).rgb;
  return glow / (1.0 + 0.4 * max(glow.r, max(glow.g, glow.b))) *
         (1.0 - smoothstep(0.44, 0.5, max(edge.x, edge.y)));
}

// The foam where falls come in, from 0 to 1. The water churns white under them
// and sends broken lines out over the pool. `soft` is half the width of an edge.
float Churned(vec2 at, float soft) {
  float foam = 0.0;
  for (int i = 0; i < plungeCount; ++i) {
    vec2 wide = plunges[i].zw;
    vec2 off = at - plunges[i].xy;
    float along = clamp(dot(off, wide) / dot(wide, wide), -1.0, 1.0);
    float away = length(off - along * wide);
    if (away > kChurns) {
      continue;
    }
    float turn = atan(off.y, off.x);
    float lobes = 0.6 * sin(7.0 * turn + 1.1 * seconds) +
                  0.4 * sin(12.0 * turn - 1.9 * seconds);
    float white = 0.75 + 0.22 * lobes;
    foam = max(foam, 1.0 - smoothstep(white - soft, white + soft, away));
    // Each line keeps the number and the gaps on the way out.
    float phase = (away + 0.14 * lobes) / kLinesApart - kLinesOut * seconds;
    float number = floor(phase);
    float left = 1.0 - away / kChurns;
    float gaps = sin(3.0 * turn + 2.4 * number) +
                 0.7 * sin(5.0 * turn - 4.1 * number);
    float band = 0.075 * left * smoothstep(-0.5, 0.5, gaps + 1.2 * left - 0.4);
    float line = kLinesApart * abs(phase - number - 0.5);
    foam = max(foam, step(0.004, band) * smoothstep(0.0, 0.25, left) *
                         (1.0 - smoothstep(band - soft, band + soft, line)));
  }
  return foam;
}

// Smooth small waves that lean every way, for the light to break up on.
vec3 Rippled(vec2 at) {
  float t = seconds * pace;
  vec2 slope = vec2(0.0);
  for (int i = 0; i < 4; ++i) {
    float turn = 1.0 + 2.4 * float(i);
    float k = 1.7 + 1.35 * float(i);
    vec2 way = vec2(cos(turn), sin(turn));
    slope += way * cos(dot(way, at) * k + t * (1.1 + 0.5 * float(i)) +
                       1.7 * sin(dot(way.yx, at) * 0.6 * k - 0.4 * t));
  }
  return normalize(vec3(-0.08 * slope.x, 1.0, -0.08 * slope.y));
}

// What stands round the water, where the waves turn the way to it.
vec3 Mirrored(vec3 eyeward) {
  vec2 slope = kBend * Slope(world.xz) * (1.0 - smoothstep(30.0, 90.0, depth));
  vec3 bounced = reflect(-eyeward, normalize(vec3(-slope.x, 1.0, -slope.y)));
  // The picture has it as far under the water as it is over it.
  vec3 under = vec3(bounced.x, -max(bounced.y, 0.01), bounced.z);
  vec3 from = (matView * vec4(world, 1.0)).xyz;
  vec3 to = from + mat3(matView) * under * kAway;
  vec2 wide = 0.5 * vec2(matProjection[0][0], matProjection[1][1]);
  vec2 still = 0.5 + wide * from.xy / -from.z;
  vec2 bent = wide * to.xy / max(-to.z, 0.1) + 0.5 - still;
  // Less by the picture's edges, past which it has nothing.
  bent *= smoothstep(0.0, 0.1, min(still, 1.0 - still));
  vec2 at = still + bent;
  return texture(reflection, vec2(1.0 - at.x, at.y)).rgb;
}

// From 0 to 1, how wide the line of a swimmer's ring is, which thins out to the
// ends of the two arcs. `off` goes from the ring's middle to here.
float ArcOf(float course, vec2 off) {
  float turn = 6.2831853 * (course - 1.0) / kCourses;
  float ahead = dot(normalize(off + 1e-5), vec2(sin(turn), cos(turn)));
  return 1.0 - smoothstep(0.08, 0.42, abs(ahead - 0.36));
}

// The weather's hash, as BubbleIn in sea.cc has it.
uint Hash(uint x) {
  x ^= x >> 16u;
  x *= 0x7FEB352Du;
  x ^= x >> 15u;
  x *= 0x846CA68Bu;
  x ^= x >> 16u;
  return x;
}

uint Hash(uint a, uint b) { return Hash(a ^ Hash(b + 0x9E3779B9u)); }

float Unit(uint h) { return float(h >> 8u) * (1.0 / 16777216.0); }

uint Square(vec2 square) {
  return Hash(uint(int(square.x)) * 73856093u ^
              uint(int(square.y)) * 19349663u);
}

// From 0 to 1, long strokes of light along the waves, for the view from above.
// More of them on the way to the sun, `path` of 1.
float Strokes(vec2 at, float path) {
  vec2 cells = at * vec2(0.055, 0.2);
  cells.y += 0.35 * sin(cells.x * 1.7);
  float glows = 0.5 + 0.5 * sin(0.45 * seconds +
                                40.0 * Unit(Square(floor(cells) + 512.0)));
  // They gather in patches of about 60 m.
  float patches = sin(at.x * 0.052 + 1.7 * sin(at.y * 0.031)) *
                  sin(at.y * 0.047 + 1.3 * sin(at.x * 0.023));
  float share = 0.1 + 0.25 * max(patches, 0.0) + 0.3 * path;
  return glows * PrintStrokes(cells, share, 0.055, 1.8);
}

vec2 Point(vec2 cell) {
  uint h = Square(cell);
  return cell + 0.15 + 0.7 * vec2(Unit(Hash(h, 1u)), Unit(Hash(h, 2u)));
}

// How far the two nearest scattered points are, and the nearest one's cell.
vec2 Plates(vec2 at, out vec2 nearest) {
  vec2 base = floor(at);
  float first = 8.0;
  float second = 8.0;
  nearest = base;
  for (int j = -1; j <= 1; ++j) {
    for (int i = -1; i <= 1; ++i) {
      vec2 cell = base + vec2(float(i), float(j));
      float d = distance(at, Point(cell));
      if (d < first) {
        second = first;
        first = d;
        nearest = cell;
      } else if (d < second) {
        second = d;
      }
    }
  }
  return vec2(first, second);
}

// The share of the sky in the water, by how straight down we look.
float Sheen(float facing) {
  return mix(0.06, 0.6, pow(1.0 - facing, 4.0));
}

// Slabs of crust `across` meters wide, whose cuts are bent and lean together as
// flowing rock leaves them. `open` is from 0, where they touch, to 1, where they
// are islands, and `pixels` is a pixel in meters. Gives how far inside a slab
// the place is in meters, under 0 in the melt, how hot the melt is there, and
// the share of a pixel that a cut thinner than it covers. `cell` is the slab's.
vec3 Slabs(vec2 at, float across, float open, float pixels, out vec2 cell) {
  vec2 broad = at / (0.8 * across);
  vec2 fine = at / (0.17 * across);
  vec2 bend = 0.75 * vec2(FlatNoise(broad + 3.0), FlatNoise(broad + 47.0)) +
              0.11 * vec2(FlatNoise(fine + 11.0), FlatNoise(fine + 71.0));
  vec2 near = Plates(at / across + bend, cell);
  float apart = 0.5 * (near.y - near.x) * across;
  float wide = seamWidth * mix(0.33, 8.0, open * open);
  float drawn = max(wide, 0.6 * pixels);
  // A narrow cut is no hotter than the rims let it be.
  float hottest = mix(0.45, 1.0, smoothstep(0.02, 0.12, wide / across));
  float out_there = min(apart / drawn, 1.0);
  return vec3(apart - drawn, hottest * (1.0 - out_there * out_there),
              wide / drawn);
}

// A step that's a pixel wide.
float Cut(float edge, float value) {
  float soft = clamp(fwidth(value), 0.004, 0.25);
  return smoothstep(edge - soft, edge + soft, value);
}

// The melt and the crust on it, in flat tones. `pixels` is a pixel in meters,
// `lift` how high the wave is, from 0 to 1, and `cools` from 0 to 1 what the
// melt keeps of the heat.
//
//   slab      | rim  | red | orange | core | orange | red | rim  | slab
//   closed       ..... a thin red cut .....
vec3 Lava(vec2 ground, float pixels, float lift, float cools, vec3 lit,
          out float molten) {
  vec2 way = normalize(kWays[0]);
  vec2 at = ground - way * drift * seconds;
  float across = 2.3 * plate;
  // Closed over whole stretches, with rivers and pools of melt between them.
  float open = 0.66 * FlatNoise(at / (4.6 * across) + 0.011 * seconds) +
               0.34 * FlatNoise(at / (1.5 * across) + 29.0);
  open = clamp(smoothstep(0.4, 0.78, open) + 0.12 * lift, 0.0, 1.0) *
         smoothstep(0.0, 0.6, cools);
  // Slabs too small for the pixels give way to ones twice as large.
  float level = max(log2(pixels / (kFinest * across)), 0.0);
  float size = exp2(floor(level));
  float larger = smoothstep(0.3, 1.0, fract(level));
  vec2 cell;
  vec3 slabs = Slabs(at, across * size, open, pixels, cell);
  float dice = Unit(Hash(Square(cell), 3u));
  if (larger > 0.0) {
    vec2 next;
    slabs = mix(slabs, Slabs(at, across * size * 2.0, open, pixels, next),
                larger);
    dice = mix(dice, Unit(Hash(Square(next), 3u)), larger);
  }
  float heat = slabs.y;
  molten = (1.0 - smoothstep(-0.6 * pixels, 0.6 * pixels, slabs.x)) * slabs.z;
  // Streaks that run along the flow, faster than the slabs.
  vec2 along = vec2(dot(ground, way), dot(ground, vec2(-way.y, way.x)));
  along.y += 1.4 * FlatNoise(ground / 5.3 + 7.0);
  float streak = FlatNoise(vec2(0.2 * along.x - 0.22 * seconds, 1.5 * along.y));
  float warmth = heat + 0.5 * (streak - 0.5) * smoothstep(0.1, 0.5, heat);
  // Thin skins of darker melt drawn out over the hottest of it.
  float skin = FlatNoise(vec2(0.32 * along.x - 0.3 * seconds, 2.1 * along.y));
  warmth -= 0.3 * Cut(0.68, skin) * smoothstep(0.7, 0.92, warmth);
  vec3 melt = mix(shallow.rgb, deep.rgb, Cut(0.4, warmth));
  melt = mix(melt, seam.rgb * 1.15, Cut(0.72, warmth));
  melt = mix(melt, seam.rgb * seamGlow, Cut(0.93, warmth));

  // Folds in the skin of a slab, and what has cooled longest dusted with ash.
  float fades = 1.0 - smoothstep(0.02, 0.09, pixels);
  float fold = FlatNoise(at * vec2(0.9, 2.3) + 5.0 * dice +
                         1.8 * FlatNoise(at / 2.1 + 13.0));
  float tone = mix(0.8, 1.25, dice);
  tone *= 1.0 - 0.3 * fades * (1.0 - smoothstep(0.36, 0.39, fold));
  tone *= 1.0 + 0.45 * fades * smoothstep(0.66, 0.69, fold);
  vec3 slab = mix(shallow.rgb, crust.rgb * tone, crust.a) * lit;
  float inside = max(slabs.x, 0.0);
  if (fades > 0.0) {
    // Finer cuts, which glow near the melt and are dark further in.
    vec2 piece;
    vec2 cuts = Plates(at / (0.36 * across) +
                       0.5 * vec2(FlatNoise(at / 1.3), FlatNoise(at / 1.3 + 37.0)),
                       piece);
    // Without fwidth(), whose neighbors may take the other branch.
    float soft = pixels / (0.36 * across);
    float cut = 1.0 - smoothstep(0.035 - soft, 0.035 + soft,
                                 0.5 * (cuts.y - cuts.x));
    vec3 glows = mix(0.45 * slab, shallow.rgb,
                     1.0 - smoothstep(0.25, 1.1, inside));
    slab = mix(slab, glows, fades * cut);
  }
  // The rim still glows.
  slab += shallow.rgb * 0.55 * cools *
          (1.0 - smoothstep(0.0, 0.12 * size + 0.3 * open, inside));
  return mix(slab, melt * cools, molten);
}

// From 0 at a border with water to 1 where the lava is as hot as ever, along a
// ragged line that's wider out at sea.
float Molten() {
  if (cooling.y == 0.0) {
    return 1.0;
  }
  float out_there = max(cooling.z - world.x, world.x - cooling.w);
  float band = 24.0 + 0.35 * max(out_there, 0.0);
  float ragged = 0.5 * sin(world.x * 2.1 / band + 1.3) +
                 0.3 * sin(world.x * 5.3 / band) +
                 0.2 * sin(world.x * 11.9 / band + 0.7);
  return smoothstep(0.1, 1.0, (world.z - cooling.x) * cooling.y / band +
                                  0.3 * ragged);
}

// The surface from under it, in two tones. The sky shows through a round window
// over the eye, by Snell's law, and past it the waves' edges are pale.
vec3 FromBelow() {
  vec3 way = normalize(world - eye);
  vec2 slope = Slope(world.xz);
  float up = way.y - 0.6 * dot(slope, way.xz);
  float soft = max(fwidth(up), 0.01);
  float window = smoothstep(0.66 - soft, 0.66 + soft, up);
  float line = LightNet(world.xz, seconds * pace);
  float net = 1.0 - smoothstep(0.17, 0.17 + max(2.0 * fwidth(line), 0.04), line);
  return mix(1.12 * fogColor, zenith, max(window, 0.6 * net));
}

void main() {
#ifdef JOINED
  vec3 shares = SharesAt(world.z);
  deep = mat3x4(deeps[0], deeps[1], deeps[2]) * shares;
  shallow = mat3x4(shallows[0], shallows[1], shallows[2]) * shares;
  edge = mat3x4(edges[0], edges[1], edges[2]) * shares;
  glint = dot(vec3(swells[0].w, swells[1].w, swells[2].w), shares);
#endif
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // From high up the sea goes on to the horizon, where haze takes it.
  float off = distance(world.xz, eye.xz);
  fog = mix(fog, 1.0 - exp(-pow(off / 2600.0, 1.4)), above);
  // Into the sky at the edge of the sea, wherever the fog ends.
  fog = max(fog, smoothstep(reach - max(30.0, 0.4 * reach * above), reach, off));
  if (heatPass > 0.0) {
    // Less of it far away, where a wobble of a pixel or two flickers.
    float t = seconds;
    vec2 bend =
        vec2(sin(world.x * 1.7 + t * 6.0 + sin(world.z * 2.3 - t * 4.5)),
             sin(world.z * 1.9 - t * 5.5 + sin(world.x * 2.1 + t * 4.0)));
    float strength = haze * Molten() * (1.0 - fog) *
                     (1.0 - smoothstep(25.0, 60.0, depth));
    pixel = vec4(0.5 + 0.5 * bend, clamp(strength, 0.0, 1.0), 1.0);
    return;
  }
  if (underwater > 0.0) {
    pixel = vec4(mix(FromBelow(), fogColor, fog), kGrassMark);
    return;
  }
  // Both ways lie in the triangle's face, which makes this the normal.
  vec3 crossed = cross(dFdx(world), dFdy(world));
  vec3 surface =
      dot(crossed, crossed) > 1e-20 ? normalize(crossed) : vec3(0.0, 1.0, 0.0);
  if (surface.y < 0.0) {
    surface = -surface;
  }
  float sunned = Sunned();
  float sunlit = max(dot(surface, normalize(sun)), 0.0) * sunned;
  float moment = seconds * pace;

  float thick = 1.0 - exp(-max(under, 0.0) / kClearness);
  vec4 color = mix(shallow, deep, thick);
  // At flat angles the way through the water is long, and hides the bed.
  vec3 eyeward = normalize(eye - world);
  color.a = mix(1.0, color.a, max(smoothstep(0.12, 0.3, eyeward.y),
                                  1.0 - smoothstep(0.0, 0.2, under)));
  vec3 light = ambient + sunlight * sunlit + emission * 4.0 * crest * crest +
               0.6 * Glowing(world.xz);
  vec3 added = color.rgb * light * color.a;
  float hidden = color.a;
  if (above > 0.0) {
    // Pale over the shoals and darker over the deep, in uneven bands.
    float level = under + 0.6 * sin(world.x * 0.11 + 1.3 * sin(world.z * 0.07)) +
                  0.4 * sin(world.z * 0.23 - world.x * 0.05);
    float band = mix(mix(2.0, 1.0, smoothstep(2.2, 3.0, level)), kOverTheDeep,
                     smoothstep(7.5, 9.5, level));
    added *= mix(1.0, band, above * step(plate, 0.0));
  }

  // In the shallows, waves gather the sun into wandering lines on the ground.
  vec2 spot = world.xz * 0.8;
  float one = sin(spot.x + 1.3 * sin(spot.y * 0.7 + moment * 0.9) +
                  moment * 0.6);
  float two = sin(spot.y * 1.1 + 1.2 * sin(spot.x * 0.8 - moment * 0.7) -
                  moment * 0.5);
  float gathered = 1.0 - smoothstep(0.0, 0.35, abs(one + two));
  added += sunlight * sunlit * gathered * 0.35 * glint * (1.0 - thick) *
           (1.0 - hidden);

  // More of the sky comes back the flatter we look across the water.
  vec3 bounced = reflect(-eyeward, surface);
  vec3 reflected =
      mix(fogColor, zenith, smoothstep(0.0, 0.6, max(bounced.y, 0.0)));
  float facing = clamp(dot(eyeward, surface), 0.0, 1.0);
  float mirror = glint * Sheen(facing);
  if (reflecting > 0.0) {
    reflected = mix(reflected, Mirrored(eyeward), reflecting);
    // Stronger than the sky alone, for shapes to show from above too.
    mirror = mix(mirror, glint * mix(0.12, 0.8, pow(1.0 - facing, 3.0)),
                 reflecting);
  }
  added = added * (1.0 - mirror) + reflected * mirror;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - mirror);

  // Whole triangles flash in the distance. Up close they'd fill the picture,
  // where the ripples below glitter alone.
  float toward = max(dot(reflect(-normalize(sun), surface), eyeward), 0.0);
  float distant = smoothstep(18.0, 50.0, depth);
  vec3 spark = sunlight * sunned * glint * distant *
               (3.0 * pow(toward, 160.0) + 0.15 * pow(toward, 12.0));
  if (glint > 0.0) {
    // A path of glitter to the sun or the moon, and to the fires by the shore.
    vec3 rippled = Rippled(world.xz);
    vec3 way = reflect(-eyeward, rippled);
    float path = max(dot(way, normalize(sun)), 0.0);
    float fine = 1.0 - smoothstep(20.0, 80.0, depth);
    spark += sunlight * glint * sunned *
             (0.16 * pow(path, 40.0) + 1.8 * fine * pow(path, 500.0));
    vec2 out_there = normalize(way.xz + vec2(1e-4));
    vec3 lamps = Glowing(world.xz + 2.5 * out_there) +
                 Glowing(world.xz + 6.0 * out_there);
    spark += lamps * glint * (0.25 + 1.6 * smoothstep(0.97, 1.0, rippled.y) *
                                         pow(1.0 - facing, 2.0));
  }
  added += spark;
  hidden = max(hidden, min(max(spark.r, max(spark.g, spark.b)), 1.0));

  float footprint = length(fwidth(world.xz));
  float hot = 1.0;
  float melted = 1.0;

  if (plate > 0.0) {
    hot = Molten();
    vec3 lit = ambient + sunlight * sunlit;
    float pixels = sqrt(length(dFdx(world.xz)) * length(dFdy(world.xz)));
    float lift = smoothstep(0.65, 1.0, Swell(world.xz));
    vec3 rock = Lava(world.xz, pixels, lift, hot, lit, melted);
    if (hot < 1.0) {
      // As the deep water on the other side of the border.
      vec3 water = mix(cooled.rgb * lit * mix(1.0, kOverTheDeep, above),
                       reflected, cooled.a * Sheen(facing));
      rock = mix(water, rock, hot);
    }
    added = rock;
    hidden = 1.0;
  }

  // BubbleIn in sea.cc has the same bubbles at the same times, for the sparks.
  if (bubbles > 0.0 && melted * hot > 0.5) {
    vec2 square = floor(world.xz / bubbleSpacing);
    uint h = Hash(Square(square), 67u);
    if (Unit(h) < bubbles) {
      vec2 middle =
          (square + 0.3 + 0.4 * vec2(Unit(Hash(h, 1u)), Unit(Hash(h, 2u)))) *
          bubbleSpacing;
      float size = 0.3 + 0.4 * Unit(Hash(h, 3u));
      float turn = 3.0 + 5.0 * Unit(Hash(h, 4u));
      float since = fract(seconds / turn + Unit(Hash(h, 5u))) * turn;
      float away = distance(world.xz, middle);
      // Worked out before the squares part ways, as each takes a different branch.
      float soft = max(footprint, 0.01);
      // Too thin to bubble by the shore.
      float deepEnough = smoothstep(0.3, 0.8, under);
      float grown = clamp((since - (turn - kSwelling)) / kSwelling, 0.0, 1.0);
      float radius = size * sqrt(grown);
      if (grown > 0.0 && away < radius + soft) {
        float across = away / max(radius, 0.001);
        float dome = sqrt(max(1.0 - across * across, 0.0));
        vec3 skin = mix(crust.rgb * (ambient + sunlight * sunlit),
                        seam.rgb * seamGlow, 0.25 + 0.6 * grown * grown) *
                    (0.55 + 0.45 * dome);
        float inside = (1.0 - smoothstep(radius - soft, radius + soft, away)) *
                       deepEnough;
        added = added * (1.0 - inside) + skin * inside;
        hidden = 1.0 - (1.0 - hidden) * (1.0 - inside);
      }
      if (since < kBurst) {
        float t = since / kBurst;
        float ring = size * (1.0 + 0.5 * t);
        float open =
            (1.0 - smoothstep(ring - soft, ring + soft, away)) * deepEnough;
        vec3 burst = seam.rgb * seamGlow * 1.5 * (1.0 - t) * open;
        added += burst;
        hidden = max(hidden, min(max(burst.r, max(burst.g, burst.b)), 1.0));
      }
    }
  }

  // How far the shore is along the ground, by the slope.
  vec3 bed = vec3(world.x, -under, world.z);
  vec3 across_bed = cross(dFdx(bed), dFdy(bed));
  vec3 slope = dot(across_bed, across_bed) > 1e-20 ? normalize(across_bed)
                                                   : vec3(0.0, 1.0, 0.0);
  float shore = max(gap, 0.0) * abs(slope.y) / max(length(slope.xz), 0.01);
  float blur = max(fwidth(shore), 0.02);
  float swell = sin(world.x * 1.9 + moment * 1.1) *
                    sin(world.z * 1.6 - moment * 0.8) +
                0.5 * sin((world.x + world.z) * 3.1 - moment * 1.7);
  float width = kFoam * (1.0 + 0.4 * swell);
  float foam = 1.0 - smoothstep(width - blur, width + blur, shore);
  float tide =
      width + 0.45 + 0.3 * sin(moment * 1.2 + 0.4 * (world.x - world.z));
  float scatter = sin(world.x * 2.3 + world.z * 1.1 + moment * 0.5) +
                  sin(world.z * 2.9 - world.x * 0.7 - moment * 0.4);
  float pieces = smoothstep(-0.2, 0.5, scatter);
  float wash = 1.0 - smoothstep(0.04, 0.04 + 2.0 * blur, abs(shore - tide));
  foam = max(foam, 0.5 * wash * pieces * min(2.0 * glint, 1.0));
  // Laced with holes, more of them where it thins out.
  float holes = sin(world.x * 7.3 + 2.0 * sin(world.z * 4.1 + moment * 0.7)) *
                sin(world.z * 6.7 + 2.0 * sin(world.x * 3.7 - moment * 0.6));
  float lace = smoothstep(-0.5, 0.25, holes + 0.9 - 1.1 * shore / width);
  float covered = foam * edge.a * mix(1.0, lace, min(2.0 * glint, 1.0));
  added = added * (1.0 - covered) + edge.rgb * min(light, 0.95) * covered;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - covered);

  // The rings of one who walks lie close, and show as a wake by the line round
  // them all, with each of them faint inside it.
  float stirred = 0.0;
  float ringSoft = max(footprint, 0.01);
  vec3 outer = vec3(1000.0, 0.0, 0.0);
  vec3 inner = outer;
  for (int i = 0; i < rippleCount; ++i) {
    vec4 ripple = ripples[i];
    float course = floor(0.5 * ripple.w);
    ripple.w -= 2.0 * course;
    float age = seconds - ripple.z;
    float t = age / (kRippleLife * ripple.w);
    float away = distance(world.xz, ripple.xy);
    float radius = 0.15 + kRippleSpeed * age;
    if (t < 0.0 || t > 1.0 || away > radius + 0.3) {
      continue;
    }
    float band = 0.03 + 0.07 * t;
    if (course > 0.0) {
      if (abs(away - radius) > 0.06 + ringSoft) {
        continue;
      }
      band = 0.055 * ArcOf(course, world.xz - ripple.xy) * (1.0 - t * t);
      float arc = 1.0 - smoothstep(band - ringSoft, band + ringSoft,
                                   abs(away - radius));
      stirred = max(stirred, 0.85 * arc * step(0.004, band));
      continue;
    }
    float fade = ripple.w * pow(1.0 - t, 1.5);
    if (away - radius < outer.x) {
      outer = vec3(away - radius, band, fade);
    }
    if (away - 0.55 * radius < inner.x) {
      inner = vec3(away - 0.55 * radius, 0.7 * band, 0.5 * fade);
    }
    float ring = 1.0 - smoothstep(band - ringSoft, band + ringSoft,
                                  abs(away - radius));
    stirred = max(stirred, 0.16 * fade * ring);
  }
  for (int i = 0; i < 2; ++i) {
    vec3 line = i == 0 ? outer : inner;
    stirred = max(stirred, line.z * (1.0 - smoothstep(line.y - ringSoft,
                                                      line.y + ringSoft,
                                                      abs(line.x))));
  }
  stirred = max(stirred, Churned(world.xz, ringSoft));
  stirred *= smoothstep(0.0, 0.06, under);
  if (plate > 0.0) {
    vec3 cracked = seam.rgb * seamGlow * 0.9 * stirred;
    added += cracked;
    hidden = max(hidden, min(max(cracked.r, max(cracked.g, cracked.b)), 1.0));
  } else {
    float ringed = stirred * edge.a;
    added = added * (1.0 - ringed) + edge.rgb * light * ringed;
    hidden = 1.0 - (1.0 - hidden) * (1.0 - ringed);
  }

  hidden = max(hidden, 0.001);
  vec3 shown = added * mix(kShaded, 1.0, sunned);
  shown = FlatWater(shown / hidden, world) * hidden;
  // The inks would give dark rock the color of the melt.
  added = plate > 0.0 ? mix(shown, added, hot) : shown;
  if (above > 0.0 && glint > 0.0) {
    float path = max(dot(reflect(-eyeward, vec3(0.0, 1.0, 0.0)),
                         normalize(sun)), 0.0);
    float strokes = Strokes(world.xz, path * path * path * path) *
                    smoothstep(1.0, 3.0, under) *
                    (1.0 - smoothstep(300.0, 700.0, depth));
    added = mix(added, edge.rgb * min(light, 1.0) * hidden,
                0.55 * above * strokes);
  }
  vec3 hazy = Printed() ? PrintHaze(fogColor) : fogColor;
  vec3 water = Wired(mix(added / hidden, hazy, fog), shallow.rgb, corner,
                     Behind(world.xz), fog);
  // Alone, the wires of the bed show through the water's.
  pixel = vec4(water,
               max(mix(StyledWaterMark(hidden), 0.12, wired.y), wired.x));
}
