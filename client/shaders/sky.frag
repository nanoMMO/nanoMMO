#version 330
// Its colour from the horizon up, then the glow around the sun or the moon,
// and its disc, which swells and warms as it nears the horizon.

in vec3 direction;
uniform vec3 horizon;
uniform vec3 zenith;
uniform vec3 sun;
// The disc's colour overhead and on the horizon, how wide it is overhead, in
// degrees across, and how many times as wide it is on the horizon.
uniform vec3 disc;
uniform vec3 disc_low;
uniform float size;
uniform float swell;
// How strongly the sky round a low sun takes its colour.
uniform float sky_glow;
// The sun's rays, how many and how bright.
uniform float rays;
uniform float ray_glow;
// From the sun at 0 to the moon at 1, how far through its nights the moon is,
// from new at 0 through full at 0.5, and how dark the patches on its face are.
uniform float moon;
uniform float phase;
uniform float patches;
uniform float stars;
uniform float seconds;
out vec4 pixel;

const float kPi = 3.14159265;

float Hash(vec2 p) {
  return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Smooth noise from 0 to 1, from the hashes at the corners of its cell.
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

void main() {
  vec3 look = normalize(direction);
  vec3 toward = normalize(sun);
  vec3 color = mix(horizon, zenith, smoothstep(0.0, 0.6, max(look.y, 0.0)));
  // The stars, which come from the sky cut into cells, as seen looking up,
  // with a star in a few of them, bright enough to bloom, each twinkling in
  // its own time, and fewer down by the horizon.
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

  // How low it is, from high up at 0 to on the horizon at 1, which swells it
  // and turns its colour to the horizon's.
  float low = 1.0 - smoothstep(0.0, 0.45, toward.y);
  vec3 tint = mix(disc, disc_low, low);
  float radius = radians(size * 0.5) * mix(1.0, swell, low);
  float facing = dot(look, toward);
  // How far from its middle, where 1 is the disc's edge.
  float r = acos(clamp(facing, -1.0, 1.0)) / radius;
  float near = max(facing, 0.0);
  float sunny = 1.0 - moon;

  // The soft glow round it, smaller round the moon.
  color += tint * (0.06 * pow(near, 48.0) + 0.02 * pow(near, 6.0))
           * (1.0 - 0.6 * moon);
  // At sunrise and sunset, the sky round the sun takes its colour in a wide
  // glow along the horizon.
  float along = 1.0 - smoothstep(0.0, 0.55, look.y);
  color += disc_low * 0.04 * sky_glow * sunny * low * pow(near, 3.0) * along;

  // Across the disc and up, as seen from inside it, which the sun's rays and
  // the moon's face are drawn in.
  vec3 right = normalize(cross(toward, vec3(0.0, 1.0, 0.0)));
  vec3 up = cross(right, toward);
  vec2 plane = vec2(dot(look, right), dot(look, up));

  // The sun's soft ring just past its edge, and its rays, turning slowly,
  // which the bloom spreads.
  float ring = exp(-pow((r - 1.45) / 0.3, 2.0));
  color += tint * 0.06 * ring * sunny;
  if (rays > 0.0 && r > 1.0) {
    float turn = atan(plane.y, plane.x);
    float beam = pow(0.5 + 0.5 * cos(turn * rays + seconds * 0.08), 10.0);
    float fade = exp(-(r - 1.0) * 0.45);
    color += tint * ray_glow * beam * fade * sunny * step(0.0, facing);
  }

  // The disc, with its edge smoothed over a few pixels' worth of angle, and a
  // core that's brighter still.
  float inside = 1.0 - smoothstep(0.92, 1.0, r);
  vec3 face = tint * (1.0 + 0.5 * (1.0 - r * r) * sunny);
  if (moon > 0.5 && inside > 0.0) {
    // The moon as a ball, lit from the side its phase says, with darker
    // patches on its face, and the side away from the light faint against the
    // sky.
    vec2 uv = plane / sin(radius);
    float z = sqrt(max(1.0 - dot(uv, uv), 0.0));
    float turn = mix(0.25 * kPi, 1.75 * kPi, phase) - kPi;
    vec3 light = vec3(sin(turn), 0.0, cos(turn));
    float lit = smoothstep(-0.06, 0.06, dot(vec3(uv, z), light));
    float spots = Noise(uv * 1.8 + 3.0) * 0.6 + Noise(uv * 4.5 + 9.0) * 0.4;
    float dark = patches * smoothstep(0.32, 0.58, spots);
    // Just past white where it's brightest, which keeps the patches from
    // washing out in the bloom.
    vec3 pale = tint / max(max(tint.r, tint.g), max(tint.b, 0.001)) * 1.1;
    face = mix(color + pale * 0.04, pale * (1.0 - dark), lit);
  }
  pixel = vec4(mix(color, face, inside), 1.0);
}
