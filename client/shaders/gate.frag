#version 330
// A gate's way through: another land, as deep as it's far, inside its light.

in vec2 uv;
in vec4 color;
in vec3 world;
in float depth;
uniform float seconds;
// How far past white the light goes.
uniform float shine;
uniform vec3 eye;
// The middle of the way through, and the gate's turn about the up axis.
uniform vec3 middle;
uniform float yaw;
uniform vec3 light;
// From 0, the light alone, to 1, the land.
uniform float open;
// From 0 to 1, as far as a ring of light has gone out from the middle.
uniform float ring;
uniform vec3 low;
uniform vec3 high;
// The slopes to the sun or the moon, its size, and how it glows.
uniform vec4 sunAt;
uniform vec3 sunColor;
uniform vec3 far;
uniform vec3 near;
uniform vec3 ground;
// How high the ridges are, how sharp, and the shares with snow and with trees.
uniform vec4 ridges;
// How far the ground mirrors, the stars, the northern lights and the clouds.
uniform vec4 air;
// What's in the air: its color, and the speed it falls with, less than 0 up.
uniform vec4 flakes;
out vec4 pixel;

// In meters, where the ground is, and how far the eye is turned up.
const float kGround = 0.15;
const float kLift = 0.085;

float Hash(vec2 p) {
  p = fract(p * vec2(0.1031, 0.1030));
  p += dot(p, p.yx + 33.33);
  return fract((p.x + p.y) * p.x * 43.7);
}

float Noise(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), f.x),
             mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0, 1.0)), f.x),
             f.y);
}

#ifdef GL_ES
const int kOctaves = 2;
const int kFlakes = 2;
#else
const int kOctaves = 4;
const int kFlakes = 4;
#endif

float Clouds(vec2 p) {
  float sum = 0.0;
  float share = 0.5;
  for (int i = 0; i < kOctaves; ++i) {
    sum += share * Noise(p);
    p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.3;
    share *= 0.5;
  }
  return sum / (1.0 - share * 2.0);
}

vec3 SkyAt(vec2 way) {
  float up = max(way.y, 0.0);
  vec3 sky = mix(low, high, smoothstep(0.0, 0.34, up));
  if (air.y > 0.0) {
    vec2 at = way * 95.0;
    vec2 cell = floor(at);
    float star = step(0.93, Hash(cell + 3.0));
    vec2 to = at - cell - 0.25 - 0.5 * vec2(Hash(cell + 7.0), Hash(cell + 9.0));
    float twinkle = 0.7 + 0.3 * sin(seconds * 2.0 + 40.0 * Hash(cell));
    sky += air.y * star * twinkle * smoothstep(0.24, 0.05, length(to)) *
           smoothstep(0.03, 0.12, up);
  }
  if (air.z > 0.0) {
    float wave = 0.6 * Noise(vec2(way.x * 7.0 + 0.10 * seconds, 1.0)) +
                 0.2 * Noise(vec2(way.x * 23.0 - 0.17 * seconds, 5.0));
    float over = up - 0.085 - 0.13 * wave;
    float folds = 0.45 + 0.55 * Noise(vec2(way.x * 70.0 + 3.0 * wave, 9.0));
    float sheet = smoothstep(-0.008, 0.012, over) * exp(-max(over, 0.0) * 17.0);
    sky += air.z * mix(vec3(0.15, 0.95, 0.55), vec3(0.45, 0.35, 1.0),
                       clamp(over * 9.0, 0.0, 1.0)) * sheet * folds;
  }
  float from = length(way - sunAt.xy);
  sky += sunColor * sunAt.w * (0.35 * exp(-from * 13.0) + 0.5 * exp(-from * 38.0));
  sky = mix(sky, sunColor * 1.5, 1.0 - smoothstep(0.92, 1.0, from / sunAt.z));
  if (air.w > 0.0) {
    float bank = Clouds(vec2(way.x * 9.0 + 0.02 * seconds, way.y * 26.0));
    float puffs = smoothstep(0.48, 0.80, bank + 0.10 * air.w);
    sky = mix(sky, mix(low, sunColor, 0.35) * (0.75 + 0.5 * bank),
              0.8 * air.w * puffs * smoothstep(0.30, 0.10, up));
  }
  return sky;
}

// Straight from one height to the next, as the rest of the world's faces are.
float Ridge(float x, float seed, out float falls) {
  float cell = floor(x);
  float a = Hash(vec2(cell, seed));
  float b = Hash(vec2(cell + 1.0, seed));
  falls = b - a;
  return mix(a, b, x - cell);
}

// A ridge that far in, over the color of what's behind it.
vec3 Over(vec3 behind, vec2 at, vec2 way, float in_to, float seed, float tall,
          vec3 rock, float mist, float trees) {
  vec2 q = at + way * in_to;
  float large;
  float small;
  float wide = in_to * 0.046;
  float h = Ridge(q.x / wide + seed * 3.7, seed, large);
  h = pow(h, ridges.y);
  h = 0.82 * h + 0.18 * Ridge(q.x / wide * 3.3 + seed, seed + 5.0, small);
  float top = tall * in_to * h;
  if (trees > 0.0) {
    float apart = in_to * 0.016;
    float cell = floor(q.x / apart);
    float from = abs(fract(q.x / apart) - 0.5) * 2.0;
    float grown = (0.55 + 0.75 * Hash(vec2(cell, seed + 8.0))) * apart * 3.4;
    float tier = 1.0 - from;
    tier = floor(tier * 4.0) / 4.0 + 0.45 * fract(tier * 4.0) / 4.0 +
           0.12 * tier;
    top += trees * grown * tier;
  }
  float over = q.y - kGround - top;
  float edge = max(length(way) * 0.02, 0.0015 * in_to);
  float covers = 1.0 - smoothstep(-edge, edge, over);
  if (covers <= 0.0) {
    return behind;
  }
  // Faces turned to and from the light, with smaller ones across them.
  float lit = 0.5 + 0.5 * sign(-large * (sunAt.x < 0.0 ? 1.0 : -1.0));
  vec2 facet = vec2(q.x / wide * 3.3, q.y / wide * 2.2);
  facet.x += facet.y * (large > 0.0 ? 0.6 : -0.6);
  float shade = 0.72 + 0.4 * lit + 0.22 * (Hash(floor(facet) + seed) - 0.5);
  vec3 face = rock * shade;
  if (ridges.z > 0.0) {
    float line = -over / (tall * in_to);
    float snow = 1.0 - smoothstep(-0.02, 0.02, line - ridges.z *
                                  (0.35 + 0.35 * Hash(floor(facet * 0.7))));
    face = mix(face, mix(low, vec3(1.0), 0.6) * (0.55 + 0.45 * lit), snow);
  }
  float foot = exp(-max(q.y - kGround, 0.0) / (0.045 * in_to));
  face = mix(face, low, clamp(mist + 0.55 * foot * mist + 0.2 * foot, 0.0, 1.0));
  return mix(behind, face, covers);
}

vec3 Far(vec2 at, vec2 way) {
  vec3 land = SkyAt(way);
  land = Over(land, at, way, 230.0, 2.0, ridges.x, far, 0.55, 0.0);
  land = Over(land, at, way, 105.0, 7.0, 0.62 * ridges.x, mix(far, near, 0.5),
              0.32, 0.6 * ridges.w);
  return Over(land, at, way, 44.0, 4.0, 0.34 * ridges.x, near, 0.12, ridges.w);
}

vec3 Land(vec2 at, vec2 way) {
  if (way.y >= 0.0 || at.y <= kGround) {
    return Far(at, way);
  }
  float in_to = (at.y - kGround) / -way.y;
  if (in_to > 44.0) {
    return Far(at, way);
  }
  vec2 spot = vec2(at.x + way.x * in_to, in_to);
  float grain = Hash(floor(vec2(spot.x + 0.5 * spot.y, spot.y) * 0.8));
  float bright = 1.0 - 0.5 * smoothstep(8.0, 44.0, in_to);
  vec3 floor_color = mix(ground * (0.8 + 0.35 * grain), low,
                         0.6 * smoothstep(6.0, 44.0, in_to));
  if (air.x > 0.0) {
    float t = seconds;
    vec2 wave = vec2(sin(spot.y * 2.1 + t * 1.1 + 2.0 * sin(spot.x * 0.7)),
                     sin(spot.y * 3.3 - t * 1.4 + spot.x));
    vec2 from = way + vec2(0.012, 0.010) * wave * bright;
    vec3 mirrored = Far(vec2(at.x, 2.0 * kGround - at.y),
                        vec2(from.x, -min(from.y, -0.001)));
    float glint = pow(max(1.0 - 9.0 * abs(way.x - sunAt.x + 0.02 * wave.x), 0.0),
                      3.0) * (0.5 + 0.5 * wave.y);
    floor_color = mix(floor_color, mirrored * 0.85, air.x) +
                  air.x * sunColor * sunAt.w * 0.5 * glint;
  }
  return floor_color;
}

// Flakes, embers, petals or fireflies, nearer ones larger.
vec3 Falling(vec2 at, vec2 way) {
  vec3 sum = vec3(0.0);
  for (int i = 0; i < kFlakes; ++i) {
    float n = float(i);
    float in_to = 0.8 + 2.6 * n;
    vec2 q = at + way * in_to;
    q.y += flakes.w * seconds * (0.8 + 0.15 * n);
    q.x += 0.25 * sin(seconds * 0.6 + q.y * 0.8 + n * 2.0);
    float cell_size = 0.62 + 0.10 * n;
    vec2 cell = floor(q / cell_size);
    vec2 f = q / cell_size - cell;
    vec2 to = 0.2 + 0.6 * vec2(Hash(cell + n * 7.0), Hash(cell + n * 13.0 + 4.0));
    float size = 0.040 + 0.055 * Hash(cell + n + 21.0);
    float blink = 0.6 + 0.4 * sin(seconds * 2.4 + 30.0 * Hash(cell + 2.0));
    sum += flakes.rgb * blink * (1.0 - smoothstep(0.0, size, length(f - to)));
  }
  return sum;
}

void main() {
  // From 0 on the rim to 1 in the middle.
  float in_from = uv.x;
  float c = cos(yaw);
  float s = sin(yaw);
  vec3 out_of = world - middle;
  vec3 back = eye - middle;
  vec2 at = vec2(c * out_of.x - s * out_of.z, out_of.y);
  vec3 from = vec3(c * back.x - s * back.z, back.y, s * back.x + c * back.z);
  float side = from.z < 0.0 ? -1.0 : 1.0;
  vec2 way = (at - from.xy) / max(abs(from.z), 0.8);
  way.y += kLift;
  vec2 oval = vec2(at.x, at.y * 0.62);
  float away = length(oval);
  float turn = atan(oval.y, oval.x);
  // Turns faster near the middle, which winds the noise into arms.
  float wound = turn + 1.9 / (away + 0.55) - seconds * 0.16;
  vec2 arms = vec2(cos(wound), sin(wound));
  float cloud = Clouds(arms * (0.7 + away * 1.25) + vec2(0.0, seconds * 0.05));
  float fine = Clouds(arms * (1.4 + away * 3.2) - seconds * 0.07 + 11.0);
  float swirl = smoothstep(0.36, 0.92, cloud * 0.75 + fine * 0.4);

  float wave = ring > 0.0 ? 2.6 * ring - away : -10.0;
  float crest = exp(-wave * wave * 14.0) * (1.0 - ring);
  vec2 bent = way + normalize(oval + 0.001) * 0.05 * crest;
  vec3 place = vec3(at, 0.0) + vec3(0.0, middle.y, 0.0);
  vec3 land = Land(place.xy, bent) + Falling(place.xy, bent);

  // The light lies round the rim, and drifts in from it in arms.
  float edge = 1.0 - in_from;
  float veil = smoothstep(mix(-0.35, 0.72, open), mix(0.55, 1.05, open),
                          edge + 0.42 * (swirl - 0.45));
  vec3 lit = mix(color.rgb * 0.07, color.rgb, swirl);
  lit = mix(lit, light, clamp(swirl * swirl * 0.5, 0.0, 1.0));
  vec3 seen = mix(land * mix(0.55, 1.0, open), lit * shine, veil * 0.94);
  seen += light * shine * exp(-in_from * 11.0) * 1.15;
  seen += light * shine * crest * 1.3;
  // It parts for the camera on its way through.
  float clear = side > 0.0 ? smoothstep(0.35, 2.2, depth) : 0.0;
  pixel = vec4(seen, color.a * clear * smoothstep(0.0, 0.025, in_from));
}
