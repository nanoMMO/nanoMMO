#version 330
// What the login screens add to the world: mist, lava, runes and light.

in vec2 uv;
in vec4 color;
in vec3 world;
in float depth;
// 0 for mist, 1 for a plain glow, 2 for lava on a slope, 3 for a rune, 4 for
// the light a gate's way through goes by in and 5 for a spark out of focus.
uniform int kind;
uniform float seconds;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
// How far past white the color goes.
uniform float shine;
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

float Stroke(vec2 p, vec2 a, vec2 b) {
  vec2 along = b - a;
  return length(p - a - along * clamp(dot(p - a, along) / dot(along, along),
                                      0.0, 1.0));
}

// How far the nearest stroke is of a stem with a few twigs, as runes are cut.
float Rune(vec2 p, float number) {
  float nearest = Stroke(p, vec2(0.0, -0.82), vec2(0.0, 0.82));
  for (int i = 0; i < 3; ++i) {
    vec2 dice = vec2(number * 1.7 + 3.0, float(i) * 5.3 + 1.0);
    float side = Hash(dice) < 0.5 ? -1.0 : 1.0;
    float from = 0.82 - 0.55 * float(i);
    float rise = Hash(dice + 9.0) < 0.35 ? 0.34 : -0.38;
    vec2 tip = vec2(0.46 * side, from + rise);
    if (Hash(dice + 4.0) < 0.78) {
      nearest = min(nearest, Stroke(p, vec2(0.0, from), tip));
      if (Hash(dice + 6.0) < 0.35) {
        nearest = min(nearest, Stroke(p, tip, vec2(0.0, from + 2.0 * rise)));
      }
    }
  }
  return nearest;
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
  vec2 at = fract(uv) * 2.0 - 1.0;
  if (kind == 3) {
    float line = Rune(at * 1.25, floor(uv.x));
    float cut = 1.0 - smoothstep(0.05, 0.10, line);
    float around = exp(-line * 7.0) * (1.0 - smoothstep(0.7, 1.0, length(at)));
    pixel = vec4(mix(color.rgb, vec3(1.0), 0.45 * cut) * shine,
                 color.a * clamp(cut + 0.42 * around, 0.0, 1.0));
    return;
  }
  if (kind == 4) {
    float away = length(at);
    float turn = atan(at.y, at.x);
    // Streaks out from the middle, which go by faster near the edge.
    vec2 way = vec2(cos(turn), sin(turn));
    float rush = 0.55 * log(away + 0.02) - seconds * 1.1;
    float thin = Clouds(way * 9.0 + vec2(rush, -rush) * 1.3);
    float wide = Clouds(way * 3.2 + vec2(-rush, rush) * 0.8 + 5.0);
    float streaks = smoothstep(0.50, 0.85, thin) + 0.5 * smoothstep(0.4, 0.9, wide);
    float middle = exp(-away * away * 5.0);
    pixel = vec4(color.rgb * shine * (streaks * smoothstep(0.05, 0.6, away) +
                                      1.6 * middle + 0.12), color.a);
    return;
  }
  float disc = 1.0 - smoothstep(0.45, 1.0, length(at));
  pixel = vec4(color.rgb * shine, color.a * disc);
}
