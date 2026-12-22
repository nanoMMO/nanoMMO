#version 330
// What the login screens add to the world: mist, lava, and the gates' light.

in vec2 uv;
in vec4 color;
in vec3 world;
in float depth;
// 0 for mist, 1 for a plain glow, 2 for lava on a slope and 3 for a gate.
uniform int kind;
uniform float seconds;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
// How far past white the color goes.
uniform float shine;
// A gate's middle, and its brighter color.
uniform vec3 middle;
uniform vec3 light;
out vec4 pixel;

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

// Fewer on a phone, whose GPU the cards of mist would keep busy.
#ifdef GL_ES
const int kOctaves = 2;
#else
const int kOctaves = 4;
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

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  if (kind == 0) {
    // The whole part of uv tells one card from the next.
    vec2 at = fract(uv) * 2.0 - 1.0;
    vec2 card = floor(uv);
    float soft = 1.0 - smoothstep(0.0, 1.0, length(at));
    float thick = Clouds(at * vec2(1.6, 1.1) + card * 3.7 +
                         vec2(seconds * 0.035, -seconds * 0.02));
    float alpha = color.a * soft * smoothstep(0.25, 0.8, thick);
    // It parts for the camera.
    alpha *= smoothstep(1.0, 8.0, depth);
    pixel = vec4(mix(color.rgb * shine, fogColor, fog * 0.8), alpha);
    return;
  }
  if (kind == 1) {
    float out_from = length(fract(uv) * 2.0 - 1.0);
    float soft = 1.0 - smoothstep(0.0, 1.0, out_from);
    pixel = vec4(color.rgb * shine, color.a * soft * soft * soft * (1.0 - fog));
    return;
  }
  if (kind == 2) {
    float heat = color.a;
    float flow = Clouds(vec2(uv.x * 1.3, uv.y * 0.22 - seconds * 0.25));
    float edge = 1.0 - smoothstep(0.35, 1.0, abs(uv.x) + 0.6 * (flow - 0.5));
    float crust = smoothstep(0.42, 0.62, flow + 0.35 * (1.0 - heat));
    vec3 molten = mix(vec3(1.0, 0.62, 0.2), vec3(0.75, 0.14, 0.03),
                      clamp(1.0 - heat + crust * 0.7, 0.0, 1.0));
    float bright = shine * mix(1.0, 0.3, crust) * (0.35 + 0.65 * heat);
    pixel = vec4(molten * bright, edge * smoothstep(0.0, 0.12, heat) *
                                      (1.0 - 0.35 * fog));
    return;
  }
  // From 0 on the rim to 1 in the middle.
  float in_from = uv.x;
  vec2 from = world.xy - middle.xy;
  from.y *= 0.62;
  float away = length(from);
  float turn = atan(from.y, from.x);
  // Turns faster near the middle, which winds the noise into arms.
  float wound = turn + 1.9 / (away + 0.55) - seconds * 0.16;
  vec2 arms = vec2(cos(wound), sin(wound));
  float cloud = Clouds(arms * (0.7 + away * 1.25) + vec2(0.0, seconds * 0.05));
  float fine = Clouds(arms * (1.4 + away * 3.2) - seconds * 0.07 + 11.0);
  float rim = exp(-in_from * 9.0);
  float heart = exp(-away * away * 1.6);
  float glow = smoothstep(0.36, 0.92, cloud * 0.75 + fine * 0.4);
  vec3 lit = mix(color.rgb * 0.07, color.rgb, glow);
  lit = mix(lit, light, clamp(heart * 0.8 + glow * glow * 0.45, 0.0, 1.0));
  lit += light * rim * 1.1;
  // It parts for the camera on its way through.
  float open = smoothstep(1.5, 9.0, depth);
  pixel = vec4(lit * shine, color.a * open * smoothstep(0.0, 0.03, in_from));
}
