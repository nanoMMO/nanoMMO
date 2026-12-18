#version 330
// Facets: each triangle is lit flat, like the ground's, with the normal of its
// face. The water between them is coloured by how deep it is at each pixel,
// clear in the shallows and darker and thicker further out, with the sky
// reflected off each face, more of it the flatter we look across the water.

in vec3 world;
in float depth;
in float gap;
in float under;
flat in float crest;
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform vec3 zenith;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
uniform float glint;
uniform float pace;
uniform float seconds;
uniform vec3 eye;
uniform float reach;
uniform float wavelength;
uniform vec4 crust;
uniform float plate;
uniform vec4 seam;
uniform float seamGlow;
uniform float seamWidth;
uniform float drift;
uniform float bubbles;
uniform float bubbleSpacing;
uniform float haze;
// The rings that whoever wades leaves, each where it started, when, on the
// clock of `seconds`, and how strong, as Wake in wake.h keeps them.
uniform vec4 ripples[32];
uniform int rippleCount;
// Above 0, it draws into the heat frame which way and how much the air over it
// bends the frame behind it, in place of its colour.
uniform float heatPass;
out vec4 pixel;

// In metres of water, how far the light goes into it before the deep colour
// has most of the way taken over from the shallow one.
const float kClearness = 0.7;
// In metres along the ground from where the water meets it, how wide the foam
// is on average.
const float kFoam = 0.3;
// The vertex shader's waves.
const vec2 kWays[3] = vec2[](vec2(1.0, 0.35), vec2(-0.45, 1.0),
                             vec2(0.6, -0.8));
const float kLengths[3] = float[](1.0, 0.71, 0.53);
// In seconds, how long a bubble swells for before it bursts, and how long the
// molten rock shows where it burst.
const float kSwelling = 2.0;
const float kBurst = 0.6;
// In seconds, how long a ring spreads for, as Wake::kLife has it, and in
// metres a second, how fast.
const float kRippleLife = 2.4;
const float kRippleSpeed = 0.7;

// How high up its waves the sea is here, from 0 at the bottom to 1 at the top,
// as the vertex shader raises its corners, but smooth across each face.
float Swell(vec2 at) {
  float wave = 0.0;
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    wave += sin(dot(way, at) * k + seconds * pace * sqrt(9.8 * k)) / 3.0;
  }
  return 0.5 + 0.5 * wave;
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

// From 0 to 1.
float Unit(uint h) { return float(h >> 8u) * (1.0 / 16777216.0); }

// A hash of a square or a cell, from where it is.
uint Square(vec2 square) {
  return Hash(uint(int(square.x)) * 73856093u ^
              uint(int(square.y)) * 19349663u);
}

// The point scattered in a cell, somewhere inside it.
vec2 Point(vec2 cell) {
  uint h = Square(cell);
  return cell + 0.15 + 0.7 * vec2(Unit(Hash(h, 1u)), Unit(Hash(h, 2u)));
}

// How far it is from here to the nearest of the points scattered one to a
// cell, and to the next nearest, and the cell of the nearest, which is the
// plate here.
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

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // Into the sky towards the edge of the sea, wherever the fog ends.
  fog = max(fog, smoothstep(reach - 30.0, reach, distance(world.xz, eye.xz)));
  if (heatPass > 0.0) {
    // The air bends this way and that as the heat rises off it, less of it
    // far away, where a wobble of a pixel or two flickers.
    float t = seconds;
    vec2 bend =
        vec2(sin(world.x * 1.7 + t * 6.0 + sin(world.z * 2.3 - t * 4.5)),
             sin(world.z * 1.9 - t * 5.5 + sin(world.x * 2.1 + t * 4.0)));
    float strength = haze * (1.0 - fog) * (1.0 - smoothstep(25.0, 60.0, depth));
    pixel = vec4(0.5 + 0.5 * bend, clamp(strength, 0.0, 1.0), 1.0);
    return;
  }
  // How far the world moves from this pixel to the next one across and the
  // next one up. Both lie in the triangle's face, so across them is its
  // normal, the same for each of its pixels.
  vec3 surface = normalize(cross(dFdx(world), dFdy(world)));
  // Turned up, whichever way round the two were.
  if (surface.y < 0.0) {
    surface = -surface;
  }
  float sunlit = max(dot(surface, normalize(sun)), 0.0);
  float moment = seconds * pace;

  // From the shallow colour at the shore to the deep one, as the light that
  // comes back up from the ground fades in more and more water. Its alpha
  // goes the same way, from the ground showing through to hidden.
  float thick = 1.0 - exp(-max(under, 0.0) / kClearness);
  vec4 color = mix(shallow, deep, thick);
  // The tops of the waves give off the most light, and the bottoms none.
  vec3 light = ambient + sunlight * sunlit + emission * 4.0 * crest * crest;
  // What it adds to the ground behind, which shows through the rest.
  vec3 added = color.rgb * light * color.a;
  float hidden = color.a;

  // In the shallows, the waves gather the sun into wandering lines on the
  // ground, which the water still lets through.
  vec2 spot = world.xz * 0.8;
  float one = sin(spot.x + 1.3 * sin(spot.y * 0.7 + moment * 0.9) +
                  moment * 0.6);
  float two = sin(spot.y * 1.1 + 1.2 * sin(spot.x * 0.8 - moment * 0.7) -
                  moment * 0.5);
  float gathered = 1.0 - smoothstep(0.0, 0.35, abs(one + two));
  added += sunlight * sunlit * gathered * 0.35 * glint * (1.0 - thick) *
           (1.0 - hidden);

  // The sky, reflected off the face, from its colour at the horizon to the
  // one overhead the way the sky's own dome goes. Little of it comes back when
  // we look down into the water, and most when we look along it.
  vec3 eyeward = normalize(eye - world);
  vec3 bounced = reflect(-eyeward, surface);
  vec3 reflected =
      mix(fogColor, zenith, smoothstep(0.0, 0.6, max(bounced.y, 0.0)));
  float facing = clamp(dot(eyeward, surface), 0.0, 1.0);
  float mirror = glint * mix(0.06, 0.6, pow(1.0 - facing, 4.0));
  added = added * (1.0 - mirror) + reflected * mirror;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - mirror);

  // The sun, reflected off the face where it comes back to the eye, as a
  // small bright spark with a soft sheen around it.
  float toward = max(dot(reflect(-normalize(sun), surface), eyeward), 0.0);
  vec3 spark =
      sunlight * glint * (3.0 * pow(toward, 160.0) + 0.15 * pow(toward, 12.0));
  added += spark;
  hidden = max(hidden, min(max(spark.r, max(spark.g, spark.b)), 1.0));

  // Plates of crust float on lava and ooze, drifting with the flow, each the
  // cell of a point scattered over it, with molten seams between them that
  // open wider where the waves crest and break the plates apart.
  if (plate > 0.0) {
    vec2 at = world.xz - normalize(kWays[0]) * drift * seconds;
    // Bent a little as it flows, so that the plates don't move as one.
    at += 0.25 * plate *
          vec2(sin(at.y / plate * 0.9 + moment * 0.4),
               sin(at.x / plate * 0.8 - moment * 0.3));
    vec2 cell;
    vec2 near = Plates(at / plate, cell);
    // In metres from the line halfway between the two nearest points, which
    // is the middle of the seam.
    float apart = 0.5 * (near.y - near.x) * plate;
    float lift = smoothstep(0.65, 1.0, Swell(world.xz));
    float wide = 0.5 * seamWidth * (1.0 + 3.0 * lift);
    float soft = max(fwidth(apart), 0.01);
    float onPlate = smoothstep(wide - soft, wide + soft, apart);
    // Finer cracks across the plates, which glow fainter.
    vec2 crackCell;
    vec2 cracks = Plates(at / plate * 2.7 + 17.0, crackCell);
    float crackApart = 0.5 * (cracks.y - cracks.x) * plate / 2.7;
    float crackWide = 0.2 * seamWidth * (1.0 + 2.0 * lift);
    float crackSoft = max(fwidth(crackApart), 0.01);
    float crack = 1.0 - smoothstep(crackWide - crackSoft,
                                   crackWide + crackSoft, crackApart);
    // Each plate a little lighter or darker than the next, lit by the sun
    // and warmed near its edges by the molten rock.
    float shade = 0.8 + 0.4 * Unit(Hash(Square(cell), 3u));
    float warm = exp(-max(apart - wide, 0.0) / 0.3);
    vec3 crusted = crust.rgb * shade * (ambient + sunlight * sunlit) +
                   seam.rgb * seamGlow * 0.08 * warm;
    float covered = onPlate * (1.0 - crack) * crust.a;
    added = added * (1.0 - covered) + crusted * covered;
    hidden = 1.0 - (1.0 - hidden) * (1.0 - covered);
    // The seams glow past white down their middles, into the bloom, and
    // throb slowly, one plate's edge out of step with the next.
    float middle = 1.0 - clamp(apart / max(wide, 0.001), 0.0, 1.0);
    float throb = 0.85 + 0.15 * sin(moment * 2.5 + 6.2831853 * shade);
    vec3 molten = seam.rgb * seamGlow * throb *
                  ((1.0 - onPlate) * mix(0.5, 1.0, middle) +
                   0.45 * crack * onPlate);
    added += molten;
    hidden = max(hidden, min(max(molten.r, max(molten.g, molten.b)), 1.0));
  }

  // Bubbles swell up out of it, a skin that thins as it grows and lets more of
  // the molten light through, and burst, showing the molten rock for a moment
  // in a ring that spreads. BubbleIn in sea.cc puts them in the same places
  // at the same times, for the sparks.
  float footprint = length(fwidth(world.xz));
  if (bubbles > 0.0) {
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
      // Its edge as soft as a pixel is wide, worked out before the squares
      // part ways, as each takes its own branch.
      float soft = max(footprint, 0.01);
      // Not in the shallows by the shore, where it's too thin to bubble.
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

  // The ground's face under the water, from how the depth changes across the
  // pixels, which with the gap up to the water gives how far this pixel is
  // from the shore along the ground, however steep or gentle it is.
  vec3 bed = vec3(world.x, -under, world.z);
  vec3 slope = normalize(cross(dFdx(bed), dFdy(bed)));
  float shore = max(gap, 0.0) * abs(slope.y) / max(length(slope.xz), 0.01);
  float blur = max(fwidth(shore), 0.02);
  // Foam along the line where it meets the ground, a crust on lava, which
  // swells and thins along the shore as the waves come in.
  float swell = sin(world.x * 1.9 + moment * 1.1) *
                    sin(world.z * 1.6 - moment * 0.8) +
                0.5 * sin((world.x + world.z) * 3.1 - moment * 1.7);
  float width = kFoam * (1.0 + 0.4 * swell);
  float foam = 1.0 - smoothstep(width - blur, width + blur, shore);
  // Water washes a second, fainter line up the shore and draws it back, in
  // broken pieces, which lava is too thick to do.
  float tide =
      width + 0.45 + 0.3 * sin(moment * 1.2 + 0.4 * (world.x - world.z));
  float scatter = sin(world.x * 2.3 + world.z * 1.1 + moment * 0.5) +
                  sin(world.z * 2.9 - world.x * 0.7 - moment * 0.4);
  float pieces = smoothstep(-0.2, 0.5, scatter);
  float wash = 1.0 - smoothstep(0.04, 0.04 + 2.0 * blur, abs(shore - tide));
  foam = max(foam, 0.5 * wash * pieces * min(2.0 * glint, 1.0));
  float covered = foam * edge.a;
  added = added * (1.0 - covered) + edge.rgb * light * covered;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - covered);

  // Rings spread from where something wades, a second one inside the first,
  // which widen and fade as they go, as lines of foam on water and as molten
  // cracks through the crust of lava and ooze.
  float stirred = 0.0;
  float ringSoft = max(footprint, 0.01);
  for (int i = 0; i < rippleCount; ++i) {
    vec4 ripple = ripples[i];
    float age = seconds - ripple.z;
    if (age < 0.0 || age > kRippleLife) {
      continue;
    }
    float t = age / kRippleLife;
    float away = distance(world.xz, ripple.xy);
    float radius = 0.15 + kRippleSpeed * age;
    float band = 0.03 + 0.05 * t;
    float outer =
        1.0 - smoothstep(band - ringSoft, band + ringSoft, abs(away - radius));
    float inner = 1.0 - smoothstep(0.7 * band - ringSoft, 0.7 * band + ringSoft,
                                   abs(away - 0.6 * radius));
    float fade = ripple.w * (1.0 - t) * (1.0 - t);
    stirred = max(stirred, fade * max(outer, 0.6 * inner));
  }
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
  pixel = vec4(mix(added / hidden, fogColor, fog), hidden);
}
