#version 330
// Brush strokes, flames, sparks and tears in the air, for the skills.

in vec2 along;
in vec4 color;
flat in int style;
// How bright, how much of what's behind it hides, and the seed.
flat in vec3 how;
in float depth;
in vec3 lamped;
// The land's light, for what gives off none.
uniform vec3 light;
uniform float fogNear;
uniform float fogFar;
uniform float tall;
// Premultiplied, which draws light and ink in one go.
out vec4 pixel;

// In the order of Strokes::Style.
const int kSoft = 1;
const int kBrush = 2;
const int kFlame = 3;
const int kSpark = 4;
const int kRift = 5;
const int kFrost = 6;
const int kWind = 7;
const int kVoid = 8;
const int kDust = 9;
const int kBend = 10;
const int kSoot = 11;
const int kInk = 12;

#include "style.glsl"

// On what gives off no light.
vec3 Lit() {
  return light + FlatGlow(lamped);
}

float Hash(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

float Noise(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(Hash(i), Hash(i + vec2(1, 0)), f.x),
             mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), f.x), f.y);
}

// Three flat tones with a thin blend between them, as if laid on by hand.
vec3 Tones(float heat, vec3 deep, vec3 middle, vec3 hot, float low,
           float high) {
  float soft = max(fwidth(heat), 0.02);
  vec3 tone = mix(deep, middle, smoothstep(low - soft, low + soft, heat));
  return mix(tone, hot, smoothstep(high - soft, high + soft, heat));
}

vec4 Brush(float left) {
  float seed = how.z * 57.0;
  float bristle = 0.6 * Noise(vec2(along.x * 0.8, along.y * 7.0 + seed)) +
                  0.4 * Noise(vec2(along.x * 2.6, along.y * 19.0 + seed));
  float inside = 1.0 - abs(along.y);
  inside += (Noise(vec2(along.x * 6.0 + seed, along.y * 2.0)) - 0.5) * 0.22;
  float soft = max(fwidth(inside), 0.03);
  float there = smoothstep(0.02, 0.02 + soft, inside);
  // As it dries, the bristles part.
  there *= smoothstep(bristle - 0.06, bristle + 0.06, left * 1.12);
  float heat = inside + (bristle - 0.5) * 0.35;
  vec3 ink = color.rgb * color.rgb * 0.22;
  vec3 lit = Tones(heat, ink, color.rgb * how.x,
                   mix(color.rgb, vec3(1.0), 0.82) * how.x, 0.2, 0.62);
  float hides = mix(how.y, 1.0, 1.0 - smoothstep(0.15, 0.3, heat));
  return vec4(lit * there, there * hides);
}

vec4 Flame(float left) {
  float seed = how.z * 91.0;
  float curl = Noise(vec2(along.x * 1.3 + seed, along.y * 1.1)) - 0.5;
  vec2 at = vec2(along.x, along.y + 0.7 * curl);
  float n = 0.62 * Noise(vec2(at.x * 2.4 + seed, at.y * 2.3 + seed)) +
            0.38 * Noise(vec2(at.x * 5.6, at.y * 5.2 + seed));
  float body = 1.0 - along.y * along.y;
  float heat = left * (0.3 + 1.05 * body) - 0.72 * n * (1.35 - 0.5 * left);
  float soft = max(fwidth(heat), 0.015);
  float there = smoothstep(0.0, soft, heat);
  vec3 deep = color.rgb * vec3(0.62, 0.3, 0.3);
  vec3 hot = mix(color.rgb, vec3(1.0, 0.93, 0.74), 0.8);
  vec3 lit = Tones(heat, deep * how.x * 0.8, color.rgb * how.x, hot * how.x,
                   0.2, 0.78);
  return vec4(lit * there, there * how.y);
}

vec4 Spark(float left) {
  float v = abs(along.y);
  float core = 1.0 - smoothstep(0.1, 0.2, v);
  float halo = exp(-v * v * 9.0) * (1.0 - smoothstep(0.7, 1.0, v));
  vec3 lit = mix(color.rgb * how.x * 0.7 * halo,
                 mix(color.rgb, vec3(1.0), 0.8) * how.x, core);
  return vec4(lit, max(core, halo * how.y)) * left;
}

// Points of a few sizes, one in some of the cells.
vec3 Stars(vec2 at, float few) {
  vec2 cell = floor(at);
  float dice = Hash(cell + 7.0);
  vec2 middle = cell + 0.2 + 0.6 * vec2(Hash(cell), Hash(cell + 19.0));
  float size = 0.06 + 0.2 * pow(Hash(cell + 31.0), 4.0);
  float far = length(at - middle);
  float star = (1.0 - smoothstep(0.4 * size, size, far)) * step(few, dice);
  return mix(vec3(0.7, 0.82, 1.0), vec3(1.0, 0.88, 0.66), Hash(cell + 3.0)) *
         star * 2.2;
}

vec4 Rift(float left) {
  float seed = how.z * 31.0;
  float torn = 1.0 - abs(along.y);
  torn += (Noise(vec2(along.x * 7.0 + seed, along.y * 1.5)) - 0.5) * 0.3 *
          smoothstep(1.0, 0.4, torn);
  float soft = max(fwidth(torn), 0.02);
  float there = smoothstep(0.04, 0.04 + soft, torn);
  vec2 sky = gl_FragCoord.xy / tall;
  float cloud = 0.6 * Noise(sky * 9.0 + seed) + 0.4 * Noise(sky * 23.0);
  vec3 night = mix(vec3(0.015, 0.01, 0.06), vec3(0.2, 0.05, 0.34),
                   smoothstep(0.35, 0.85, cloud));
  night = mix(night, vec3(0.05, 0.25, 0.45), smoothstep(0.55, 0.95, 1.0 - cloud));
  night += Stars(sky * 58.0, 0.72) + 0.6 * Stars(sky * 130.0 + 7.0, 0.6);
  // The hem glows.
  float hem = 1.0 - smoothstep(0.1, 0.42, torn);
  float lip = 1.0 - smoothstep(0.06, 0.2, torn);
  vec3 lit = night + color.rgb * how.x * hem * hem * 0.7 +
             mix(color.rgb, vec3(1.0), 0.6) * how.x * lip;
  return vec4(lit * there, there) * left;
}

vec4 Frost(float left) {
  float seed = how.z * 43.0;
  vec2 at = along * 2.3 + seed;
  float a = 1.0 - abs(2.0 * Noise(at + 0.6 * Noise(at * 2.0)) - 1.0);
  float b = 1.0 - abs(2.0 * Noise(at * 2.7 + 9.0) - 1.0);
  float vein = max(smoothstep(0.86, 0.98, a), 0.6 * smoothstep(0.86, 0.98, b));
  float grain = Noise(at * 5.0);
  float there = smoothstep(grain - 0.1, grain + 0.1, left * 1.2 - 0.1);
  vec3 rime = color.rgb * vec3(0.44, 0.6, 0.98) * (0.6 + 0.3 * grain) * light;
  vec3 lit = mix(rime, color.rgb * how.x * 0.85, 0.75 * vein);
  float hides = (0.8 + 0.2 * vein) * how.y;
  return vec4(lit * hides, hides) * there;
}

vec4 Wind(float left) {
  float seed = how.z * 71.0;
  float thread = 0.55 * Noise(vec2(along.x * 0.55 + seed, along.y * 4.5)) +
                 0.45 * Noise(vec2(along.x * 1.5, along.y * 13.0 + seed));
  float body = 1.0 - along.y * along.y;
  float heat = thread * body * (0.4 + 0.8 * left);
  float there = smoothstep(0.17, 0.3, heat) * left;
  float bright = smoothstep(0.42, 0.56, heat);
  vec3 lit = mix(color.rgb * mix(light, vec3(1.0), 0.35),
                 mix(color.rgb, vec3(1.0), 0.35) * how.x, bright);
  float hides = there * mix(0.6, 0.95, bright);
  return vec4(lit * hides, hides * how.y);
}

// A black hole in a disk of light, seen from a little above the edge. The pull
// bends the light of the far side over the top of it and under it.
vec4 Void(float left) {
  const float kHole = 0.3;
  const float kSlant = 0.24;
  float spin = how.z * 6.2831853;
  vec2 at = vec2(along.x * cos(kSlant) + along.y * sin(kSlant),
                 along.y * cos(kSlant) - along.x * sin(kSlant));
  float far = max(length(at), 0.001);
  float soft = max(fwidth(far), 0.006);
  float hole = 1.0 - smoothstep(kHole - soft, kHole + soft, far);
  // The side that comes toward the eye is brighter.
  float nears = 1.0 - 0.5 * at.x / far;
  float outward = (far - kHole) / 0.3;
  float turn = atan(at.y, at.x);
  float threads = Noise(vec2(far * 42.0, 1.5 * sin(turn + spin) + 7.0)) * 0.6 +
                  Noise(vec2(far * 90.0, 2.5 * sin(turn * 2.0 + spin))) * 0.4;
  float ring = step(kHole, far) * smoothstep(0.0, 0.1, outward) *
               exp(-2.6 * max(outward, 0.0)) * (0.35 + 1.1 * threads) *
               (1.0 - smoothstep(0.75, 1.0, far));
  float rim = exp(-pow((far - kHole * 1.05) / 0.014, 2.0));
  vec2 lying = vec2(at.x, at.y / 0.15);
  float wide = length(lying);
  float lane = Noise(vec2(wide * 34.0, 2.0 * sin(atan(lying.y, lying.x) + spin)));
  float disk = smoothstep(0.36, 0.44, wide) * (1.0 - smoothstep(0.5, 1.0, wide)) *
               (0.5 + 0.9 * lane);
  // The near half passes in front of the hole.
  float front = 1.0 - smoothstep(-0.01, 0.01, at.y);
  float heat = (1.0 - hole) * (ring * 1.2 + rim) + disk * max(front, 1.0 - hole);
  heat *= nears;
  vec3 lit = mix(color.rgb, vec3(1.0, 0.97, 0.93), smoothstep(0.55, 1.25, heat)) *
             heat * how.x;
  float dark = 0.5 * (1.0 - smoothstep(0.25, 0.95, far));
  float hides = max(max(hole, dark), min(heat, 1.0) * 0.9);
  return vec4(lit, hides) * left;
}

vec4 Dust(float left) {
  float n = 0.65 * Noise(along * 2.2 + how.z * 37.0) +
            0.35 * Noise(along * 5.1 + how.z * 37.0);
  float body = 1.0 - smoothstep(0.35, 1.0, length(along));
  float there = smoothstep(n * 0.7, n * 0.7 + 0.25, body * left * 1.3) * how.y;
  vec3 lit = color.rgb * Lit() * (0.8 + 0.4 * n) * how.x;
  return vec4(lit * there, there);
}

// A star of soot, with embers along the edge while it's hot.
vec4 Soot(float left) {
  float seed = how.z * 61.0;
  float far = length(along);
  // Fourteen rays about a round patch.
  float turn = atan(along.y, along.x) * 2.2281692;
  float ray = floor(turn + seed);
  float across = abs(fract(turn + seed) - 0.5) * 2.0;
  float dice = Hash(vec2(mod(ray, 14.0), floor(seed)));
  float reach = 0.5 + 0.48 * dice * (1.0 - across) +
                0.2 * (Noise(along * 6.0 + seed) - 0.5);
  float grain = 0.6 * Noise(along * 14.0 + seed) + 0.4 * Noise(along * 37.0);
  float inside = reach - far;
  float soft = max(fwidth(inside), 0.01);
  float there = smoothstep(-soft, soft, inside);
  there *= smoothstep(grain - 0.12, grain + 0.12,
                      left * 1.2 * (0.75 + 1.2 * inside));
  float hot = clamp((how.x - 1.0) * 0.5, 0.0, 1.0);
  float glow = hot * smoothstep(0.2 * (1.0 - hot) + 0.45, 0.75, grain) *
               (1.0 - smoothstep(0.0, 0.4, inside));
  vec3 lit = mix(color.rgb * Lit(), vec3(1.5, 0.5, 0.1), glow);
  return vec4(lit, 1.0) * there * mix(0.86, 1.0, glow);
}

vec4 Ink(float left) {
  float seed = how.z * 57.0;
  float bristle = 0.55 * Noise(vec2(along.x * 0.9, along.y * 5.0 + seed)) +
                  0.45 * Noise(vec2(along.x * 2.2, along.y * 15.0 + seed));
  float inside = 1.0 - abs(along.y);
  inside += (Noise(vec2(along.x * 5.0 + seed, along.y * 2.0)) - 0.5) * 0.3;
  float soft = max(fwidth(inside), 0.03);
  float there = smoothstep(0.02, 0.02 + soft, inside);
  float dry = left * 1.12 - bristle;
  there *= smoothstep(-0.03, 0.03, dry);
  return vec4(color.rgb * Lit() * how.x, 1.0) * there * how.y;
}

void main() {
  if (style == kBend) {
    float ridge = 1.0 - along.y * along.y;
    // Half an alpha marks a blow's bend, which is wider than the lava's.
    pixel = vec4(color.rg, ridge * color.a, 0.5);
    return;
  }
  float left = color.a;
  if (style == kBrush) {
    pixel = Brush(left);
  } else if (style == kFlame) {
    pixel = Flame(left);
  } else if (style == kSpark) {
    pixel = Spark(left);
  } else if (style == kRift) {
    pixel = Rift(left);
  } else if (style == kFrost) {
    pixel = Frost(left);
  } else if (style == kWind) {
    pixel = Wind(left);
  } else if (style == kVoid) {
    pixel = Void(left);
  } else if (style == kDust) {
    pixel = Dust(left);
  } else if (style == kSoot) {
    pixel = Soot(left);
  } else if (style == kInk) {
    pixel = Ink(left);
  } else if (style == kSoft) {
    float far = clamp(1.0 - dot(along, along), 0.0, 1.0);
    float core = smoothstep(0.75, 1.0, far);
    float there = far * far * left;
    pixel = vec4(mix(color.rgb, vec3(1.0), 0.7 * core) * how.x, how.y) * there;
  } else {
    pixel = vec4(color.rgb * how.x, how.y) * left;
  }
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel *= 1.0 - fog;
}
