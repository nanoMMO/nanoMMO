#version 330

in vec3 direction;
in vec3 corner;
uniform vec3 horizon;
uniform vec3 zenith;
uniform vec3 sun;
// Overhead, on the horizon, and in degrees across.
uniform vec3 disc;
uniform vec3 disc_low;
uniform float size;
uniform float swell;
// How strongly the sky round a low sun takes the color of the sun.
uniform float sky_glow;
uniform float rays;
uniform float ray_glow;
// From the sun at 0 to the moon at 1, whose phase is full at 0.5.
uniform float moon;
uniform float phase;
uniform float patches;
uniform float stars;
uniform float seconds;
// How far the ceiling of cloud has closed, in the color of the clouds.
uniform float overcast;
// How far fog hides the sky low over the horizon, from 0 to 1.
uniform float veil;
uniform vec3 clouds;
// On the clouds from below.
uniform vec3 under;
uniform vec3 auroraLow;
uniform vec3 auroraHigh;
uniform float aurora;
uniform float rainbow;
// A bolt's light, and the way to it.
uniform float flash;
uniform vec3 strike;
out vec4 pixel;

#include "wires.glsl"
#include "style.glsl"

const float kPi = 3.14159265;

float Hash(vec2 p) {
  return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Value noise, from 0 to 1.
float Noise(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = Hash(cell);
  float b = Hash(cell + vec2(1.0, 0.0));
  float c = Hash(cell + vec2(0.0, 1.0));
  float d = Hash(cell + vec2(1.0, 1.0));
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float Hash3(vec3 p) {
  return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float Noise3(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(mix(Hash3(i), Hash3(i + vec3(1, 0, 0)), f.x),
                 mix(Hash3(i + vec3(0, 1, 0)), Hash3(i + vec3(1, 1, 0)), f.x),
                 f.y),
             mix(mix(Hash3(i + vec3(0, 0, 1)), Hash3(i + vec3(1, 0, 1)), f.x),
                 mix(Hash3(i + vec3(0, 1, 1)), Hash3(i + vec3(1, 1, 1)), f.x),
                 f.y),
             f.z);
}

// The way to a place among the stars, which go round with the moon.
vec3 Turned(vec3 look, vec3 toward) {
  const vec3 kPole = vec3(0.0, 0.5, 0.8660254);
  float turn = atan(toward.y, -toward.x);
  float c = cos(turn);
  float s = sin(turn);
  return look * c + cross(kPole, look) * s +
         kPole * dot(kPole, look) * (1.0 - c);
}

// A few stars to each cell of a cube round the sky, and more of them along the
// milky way.
vec3 Stars(vec3 look, vec3 toward) {
  vec3 way = Turned(look, toward);
  float band = dot(way, normalize(vec3(0.62, 0.55, -0.56)));
  float milky = exp(-band * band * 16.0);
  vec3 sum = vec3(0.0);
  if (milky > 0.02) {
    float dust = 0.6 * Noise3(way * 5.0) + 0.4 * Noise3(way * 13.0);
    float rift = smoothstep(0.35, 0.6, Noise3(way * 4.0 + 9.0) +
                                           2.2 * abs(band + 0.03));
    float lit = milky * smoothstep(0.2, 0.85, dust) * rift;
    sum += lit * mix(vec3(0.16, 0.2, 0.42), vec3(0.42, 0.34, 0.36),
                     lit * lit);
  }
  vec3 size = abs(way);
  float most = max(size.x, max(size.y, size.z));
  vec3 side = way / most;
  vec2 face = size.x == most ? side.yz : size.y == most ? side.xz : side.xy;
  float number = size.x == most ? sign(way.x)
                 : size.y == most ? 3.0 * sign(way.y) : 5.0 * sign(way.z);
  for (int layer = 0; layer < 2; ++layer) {
    vec2 at = face * (layer == 0 ? 42.0 : 85.0) + 100.0 * number;
    vec2 cell = floor(at);
    float bar = layer == 0 ? 0.93 : mix(0.965, 0.86, milky);
    if (Hash(cell) < bar) {
      continue;
    }
    vec2 middle = cell + 0.25 + 0.5 * vec2(Hash(cell + 3.1), Hash(cell + 7.7));
    float big = Hash(cell + 5.3);
    float wide = layer == 0 ? 0.05 + 0.09 * big * big : 0.1;
    float near = 1.0 - smoothstep(0.3 * wide, wide, length(at - middle));
    float twinkle = 0.75 + 0.25 * sin(seconds * (2.0 + 3.0 * Hash(cell + 1.3))
                                      + 40.0 * Hash(cell + 9.1));
    vec3 tint = mix(vec3(1.0, 0.82, 0.66), vec3(0.72, 0.84, 1.0),
                    smoothstep(0.2, 0.6, Hash(cell + 2.9)));
    sum += tint * near * twinkle *
           (layer == 0 ? 1.0 + 2.6 * big * big : 0.45 + 0.4 * big);
  }
  return sum;
}

// Folded curtains, from their foot to their top.
vec3 Curtains(vec3 look) {
  vec3 sum = vec3(0.0);
  const int kSteps = 9;
  for (int i = 0; i < kSteps; ++i) {
    float t = (float(i) + 0.5) / float(kSteps);
    vec2 at = look.xz / (look.y + 0.12) * (1.0 + 0.55 * t) * 0.9;
    float bent = Noise(at * 0.8 + seconds * vec2(0.012, 0.007));
    float fold = Noise(at * 1.3 + 3.0 * bent + seconds * vec2(-0.02, 0.011));
    float line = 1.0 - smoothstep(0.0, 0.075, abs(fold - 0.5));
    float ray = 0.55 + 0.45 * Noise(at * 9.0 + seconds * 0.15);
    sum += mix(auroraLow, auroraHigh, t) * line * ray * (1.0 - t) *
           smoothstep(0.0, 0.15, t);
  }
  return sum * smoothstep(0.03, 0.3, look.y) * 2.4 / float(kSteps);
}

// The colors from the outside in, for a share of the bow's width.
vec3 Bow(float t) {
  vec3 color = clamp(vec3(1.5 - abs(4.0 * t - 0.6), 1.5 - abs(4.0 * t - 1.9),
                          1.4 - abs(4.0 * t - 3.1)), 0.0, 1.0);
  return color * smoothstep(0.0, 0.2, t) * (1.0 - smoothstep(0.8, 1.0, t));
}

float Billows(vec2 p) {
  return 0.52 * Noise(p) + 0.28 * Noise(p * 2.1 + 5.2)
         + 0.2 * Noise(p * 4.3 + 11.7);
}

// The ceiling in faces, as the rest of the world is low-poly. The alpha is how
// much of the sky it hides.
vec4 Ceiling(vec3 look) {
  const vec2 kDrift = vec2(0.06, 0.024);
  vec2 at = look.xz / (look.y + 0.18) * 5.5 + seconds * kDrift;
  // A grid of triangles, each lit as one face over the heights at the corners.
  vec2 skew = at + (at.x + at.y) * 0.36602540;
  vec2 cell = floor(skew);
  vec2 f = skew - cell;
  vec2 mid = f.x > f.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
  vec3 high;
  for (int i = 0; i < 3; ++i) {
    vec2 corner = cell + (i == 0 ? vec2(0.0) : i == 1 ? mid : vec2(1.0));
    corner -= (corner.x + corner.y) * 0.21132487;
    high[i] = Billows(corner * 0.24 - seconds * 0.006);
  }
  float mean = (high.x + high.y + high.z) / 3.0;
  float slope = high.z - high.x + 0.6 * (high.y - high.x);
  float soft = Billows(at * 0.24 - seconds * 0.006);
  float thick = mix(mean, soft, 0.5);
  // Dark where it hangs low, and lighter where the day comes through.
  float light = 1.0 - smoothstep(0.25, 0.75, thick);
  vec3 color = mix(clouds, zenith, 0.5) * (mix(1.0, 0.62, overcast)
               + 0.62 * light + 0.45 * slope);
  color += under * (0.35 * (1.0 - light) + 0.3 * max(-slope, 0.0));
  // From within, brightest round the bolt.
  float around = max(dot(look, strike), 0.0);
  color += vec3(0.75, 0.85, 1.1) * flash *
           (0.25 + 1.7 * pow(around, 10.0)) * (0.5 + light + slope);
  float closed = smoothstep(0.95 - overcast, 1.2 - overcast, thick + 0.2);
  return vec4(color, closed * smoothstep(0.0, 0.22, look.y));
}

void main() {
  vec3 look = normalize(direction);
  vec3 toward = normalize(sun);
  vec3 color = mix(horizon, zenith, smoothstep(0.0, 0.5, max(look.y, 0.0)));
  if (stars > 0.0 && look.y > 0.0) {
    color += Stars(look, toward) * stars * smoothstep(0.02, 0.25, look.y);
  }
  if (aurora > 0.0 && look.y > 0.03) {
    color += Curtains(look) * aurora;
  }

  // From 0, high up, to 1, on the horizon.
  float low = 1.0 - smoothstep(0.0, 0.45, toward.y);
  vec3 tint = mix(disc, disc_low, low);
  float radius = radians(size * 0.5) * mix(1.0, swell, low);
  float facing = dot(look, toward);
  // From the middle, where 1 is the disc's edge.
  float r = acos(clamp(facing, -1.0, 1.0)) / radius;
  float near = max(facing, 0.0);
  float sunny = 1.0 - moon;

  color += tint * (0.06 * pow(near, 48.0) + 0.02 * pow(near, 6.0))
           * (1.0 - 0.6 * moon);
  float along = 1.0 - smoothstep(0.0, 0.55, look.y);
  color += disc_low * 0.04 * sky_glow * sunny * low * pow(near, 3.0) * along;
  // A band of rose over the horizon, away from a low sun.
  float setting = (1.0 - smoothstep(0.05, 0.3, toward.y)) * sunny *
                  min(0.25 * disc.r, 1.0);
  float rose = exp(-pow((look.y - 0.16) / 0.1, 2.0));
  color += vec3(0.13, 0.04, 0.06) * sky_glow * setting * rose *
           (0.7 - 0.5 * facing);
  if (rainbow > 0.0 && look.y > 0.0) {
    float off = degrees(acos(clamp(-facing, -1.0, 1.0)));
    vec3 bow = Bow((42.6 - off) / 2.6) + 0.3 * Bow((off - 50.0) / 3.4);
    // The sky is a little lighter inside it.
    color += rainbow * (0.3 * bow + 0.03 * (1.0 - smoothstep(38.0, 41.0, off)));
  }

  vec3 right = normalize(cross(toward, vec3(0.0, 1.0, 0.0)));
  vec3 up = cross(right, toward);
  vec2 plane = vec2(dot(look, right), dot(look, up));

  float ring = exp(-pow((r - 1.45) / 0.3, 2.0));
  color += tint * 0.06 * ring * sunny;
  if (rays > 0.0 && r > 1.0) {
    float turn = atan(plane.y, plane.x);
    float beam = pow(0.5 + 0.5 * cos(turn * rays + seconds * 0.08), 10.0);
    float fade = exp(-(r - 1.0) * 0.45);
    color += tint * ray_glow * beam * fade * sunny * step(0.0, facing);
  }

  float inside = 1.0 - smoothstep(0.92, 1.0, r);
  vec3 face = tint * (1.0 + 0.5 * (1.0 - r * r) * sunny);
  if (moon > 0.5 && inside > 0.0) {
    // A ball, lit from the side the phase says.
    vec2 uv = plane / sin(radius);
    float z = sqrt(max(1.0 - dot(uv, uv), 0.0));
    float turn = mix(0.25 * kPi, 1.75 * kPi, phase) - kPi;
    vec3 light = vec3(sin(turn), 0.0, cos(turn));
    float lit = smoothstep(-0.06, 0.06, dot(vec3(uv, z), light));
    float spots = Noise(uv * 1.8 + 3.0) * 0.6 + Noise(uv * 4.5 + 9.0) * 0.4;
    float dark = patches * smoothstep(0.32, 0.58, spots);
    // Just past white, which keeps the patches from washing out in the bloom.
    vec3 pale = tint / max(max(tint.r, tint.g), max(tint.b, 0.001)) * 1.1;
    face = mix(color + pale * 0.04, pale * (1.0 - dark), lit);
  }
  color = mix(color, face, inside);
  if (overcast > 0.0 && look.y > 0.0) {
    vec4 ceiling = Ceiling(look);
    color = mix(color, ceiling.rgb, ceiling.a);
  }
  color = FlatSky(color, look, horizon, zenith, clouds, 1.0 - overcast);
  color = mix(color, horizon, veil * (1.0 - smoothstep(0.06, 0.6, look.y)));
  if (wires.x + wires.y > 0.0) {
    // The wave reaches the sky as it nears the end of the way.
    float turned = smoothstep(0.5 * wave.w, 0.8 * wave.w, wave.z);
    color = WiredAs(color, vec3(0.2, 0.26, 0.36), corner,
                    mix(wires.y, wires.x, turned), 0.0, 0.0);
  }
  pixel = vec4(color, 1.0);
}
