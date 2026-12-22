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
// How strongly the sky round a low sun takes its color.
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
uniform vec3 clouds;
out vec4 pixel;

#include "wires.glsl"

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

float Billows(vec2 p) {
  return 0.52 * Noise(p) + 0.28 * Noise(p * 2.1 + 5.2)
         + 0.2 * Noise(p * 4.3 + 11.7);
}

// The ceiling in faces, as the rest of the world is low-poly. The alpha is how
// much of the sky it hides.
vec4 Ceiling(vec3 look) {
  const vec2 kDrift = vec2(0.06, 0.024);
  vec2 at = look.xz / (look.y + 0.18) * 5.5 + seconds * kDrift;
  // A grid of triangles, each lit as one face over the heights at its corners.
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
  float closed = smoothstep(0.95 - overcast, 1.2 - overcast, thick + 0.2);
  return vec4(color, closed * smoothstep(0.0, 0.22, look.y));
}

void main() {
  vec3 look = normalize(direction);
  vec3 toward = normalize(sun);
  vec3 color = mix(horizon, zenith, smoothstep(0.0, 0.6, max(look.y, 0.0)));
  // The sky is cut into cells, with a star in a few of them.
  if (stars > 0.0 && look.y > 0.0) {
    vec2 at = look.xz / (look.y + 0.4) * 110.0;
    vec2 cell = floor(at);
    if (Hash(cell) > 0.982) {
      vec2 middle = cell + 0.25 + 0.5 * vec2(Hash(cell + 3.1), Hash(cell + 7.7));
      float near = 1.0 - smoothstep(0.05, 0.16, length(at - middle));
      float twinkle = 0.75 + 0.25 * sin(seconds * (2.0 + 3.0 * Hash(cell + 1.3))
                                        + 40.0 * Hash(cell + 9.1));
      float bright = 1.2 + 2.2 * Hash(cell + 5.3);
      color += vec3(0.9, 0.95, 1.0) * stars * near * bright * twinkle
               * smoothstep(0.02, 0.25, look.y);
    }
  }

  // From 0, high up, to 1, on the horizon.
  float low = 1.0 - smoothstep(0.0, 0.45, toward.y);
  vec3 tint = mix(disc, disc_low, low);
  float radius = radians(size * 0.5) * mix(1.0, swell, low);
  float facing = dot(look, toward);
  // From its middle, where 1 is the disc's edge.
  float r = acos(clamp(facing, -1.0, 1.0)) / radius;
  float near = max(facing, 0.0);
  float sunny = 1.0 - moon;

  color += tint * (0.06 * pow(near, 48.0) + 0.02 * pow(near, 6.0))
           * (1.0 - 0.6 * moon);
  float along = 1.0 - smoothstep(0.0, 0.55, look.y);
  color += disc_low * 0.04 * sky_glow * sunny * low * pow(near, 3.0) * along;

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
    // A ball, lit from the side its phase says.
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
  if (wires.x + wires.y > 0.0) {
    // The wave reaches the sky as it nears the end of its way.
    float turned = smoothstep(0.5 * wave.w, 0.8 * wave.w, wave.z);
    color = WiredAs(color, vec3(0.2, 0.26, 0.36), corner,
                    mix(wires.y, wires.x, turned), 0.0, 0.0);
  }
  pixel = vec4(color, 1.0);
}
