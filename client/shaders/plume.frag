#version 330
// The ash over the volcano, on one card that faces the camera.

in vec2 uv;
in float depth;
uniform float seconds;
// From 0 to 1, how hard it throws.
uniform float strength;
// Where the lightning is on the card, and how bright.
uniform vec3 flash;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

// The card's size in meters, as LoginScene::DrawPlume has it.
const float kHalf = 150.0;
const float kTall = 96.0;
const float kGrows = 23.0;

vec2 Hash2(vec2 p) {
  p = fract(p * vec2(0.1031, 0.1030));
  p += dot(p, p.yx + 33.33);
  return fract((p.xx + p.yx) * p.xy * 43.7);
}

float Noise(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(Hash2(cell).x, Hash2(cell + vec2(1.0, 0.0)).x, f.x),
             mix(Hash2(cell + vec2(0.0, 1.0)).x,
                 Hash2(cell + vec2(1.0, 1.0)).x, f.x), f.y);
}

// Round heads side by side, as a cauliflower's.
float Heads(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = p - cell;
  float nearest = 1.0;
  for (int j = -1; j <= 1; ++j) {
    for (int i = -1; i <= 1; ++i) {
      vec2 to = vec2(float(i), float(j));
      vec2 away = to + 0.15 + 0.7 * Hash2(cell + to) - f;
      nearest = min(nearest, dot(away, away));
    }
  }
  return 1.0 - nearest;
}

float Billows(vec2 p) {
#ifdef GL_ES
  return 0.62 * Heads(p) + 0.38 * Noise(p * 2.7 + 3.1);
#else
  return 0.56 * Heads(p) + 0.28 * Heads(p * 2.17 + 5.3) +
         0.16 * Heads(p * 4.6 + 11.9);
#endif
}

void main() {
  float up = uv.y;
  // Blown over as it climbs, and wide where it stops climbing.
  float x = uv.x - 0.20 * up * up;
  float wide = 0.060 + 0.17 * up + 0.62 * pow(smoothstep(0.18, 1.0, up), 1.4);
  wide *= 0.75 + 0.5 * Noise(vec2(3.0 * sign(x), 5.0 * up - 0.09 * seconds));
  float side = abs(x) / wide;
  if (side > 1.7) {
    discard;
  }
  // In heads across and up, which grow from 7 m to 30 m as they climb.
  float head = 7.0 + kGrows * up;
  vec2 p = vec2(x * kHalf / head,
                kTall / kGrows * log(head) - 0.16 * seconds);
  vec2 slow = p * 0.45 + vec2(0.0, 0.05 * seconds);
  p += 0.7 * (vec2(Noise(slow), Noise(slow + 17.0)) - 0.5);
  float heads = Billows(p);
  float thick = 1.12 - side * side * 0.95 + 1.5 * (heads - 0.74);
  float alpha = smoothstep(0.0, 0.18, thick) * smoothstep(0.0, 0.03, up) *
                (1.0 - smoothstep(0.80, 1.0, up));
  if (alpha < 0.003) {
    discard;
  }
  // How far each head turns down to the fire, and to the dusk on its left.
  float down = (heads - Billows(p - vec2(0.10 * sign(x), 0.26))) * 2.6;
  float left = (heads - Billows(p - vec2(0.26, -0.10))) * 2.6;
  float core = exp(-side * side * 1.8);
  float hot = exp(-up * (5.2 - 2.4 * strength));
  vec3 ash = mix(vec3(0.030, 0.024, 0.040), vec3(0.165, 0.122, 0.150),
                 smoothstep(0.55, 0.92, heads));
  ash += vec3(0.150, 0.085, 0.095) * clamp(0.35 + left, 0.0, 1.0);
  vec3 fire = mix(vec3(1.0, 0.20, 0.04), vec3(1.0, 0.55, 0.18), hot * core);
  ash += fire * clamp(0.22 + down, 0.0, 1.2) * hot * (1.15 + 0.9 * strength);
  // The gaps between the heads show how hot it is inside.
  float gap = smoothstep(0.80, 0.42, heads);
  ash += fire * gap * core * exp(-up * (6.6 - 3.2 * strength)) *
         (2.2 + 1.6 * strength);
  vec2 off = (uv - flash.xy) * vec2(1.0, 0.8);
  float close = exp(-dot(off, off) * 22.0);
  ash += vec3(0.60, 0.58, 1.0) * flash.z * close *
         (0.25 + 1.6 * gap + 0.8 * clamp(0.3 + left, 0.0, 1.0));
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(mix(ash, fogColor, 0.16 * fog), alpha);
}
