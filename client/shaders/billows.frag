#version 330
// Fire and smoke in flat tones with ink in the creases, as a print has them.

in vec3 way;
in vec3 world;
in float depth;
flat in vec4 turning;
// Heat, what's left, the height of the bumps and the seed.
flat in vec4 lobe;
flat in vec4 fire;
flat in vec3 soot;
uniform vec3 styleLight;
uniform vec3 styleShade;
uniform vec3 lightFrom;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform vec3 eye;
out vec4 pixel;

#include "billows.glsl"

const vec3 kWhite = vec3(1.7, 1.56, 1.22);
const vec3 kGold = vec3(1.36, 0.84, 0.2);
const vec3 kFlame = vec3(1.02, 0.34, 0.06);
const vec3 kEmber = vec3(0.46, 0.09, 0.05);
const vec3 kInk = vec3(0.07, 0.03, 0.05);

float Hash3(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.zyx + 31.32);
  return fract((p.x + p.y) * p.z);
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

// A crisp edge at `from`, about a pixel wide.
float Over(float from, float value) {
  float soft = clamp(fwidth(value), 0.004, 0.12);
  return smoothstep(from - soft, from + soft, value);
}

void main() {
  vec3 toward = normalize(way);
  vec3 own;
  float crease;
  Bulge(toward, lobe.z, own, crease);
  vec3 normal = Turned(turning, own);
  vec3 view = normalize(eye - world);
  vec3 at = toward + 13.0 * lobe.w;
  float grain = Noise3(at * 3.2);
  float hem = 0.0;
  if (lobe.y < 0.998) {
    float torn = 0.68 * grain + 0.32 * Noise3(at * 8.5) - (1.04 - 1.1 * lobe.y);
    if (torn < 0.0) {
      discard;
    }
    hem = 1.0 - smoothstep(0.02, 0.05, torn);
  }
  float facing = dot(normal, view);
  float heat = lobe.x;
  // While it burns, a bump is brightest in its middle. As it cools, soot
  // covers the bumps from the top and the creases still glow.
  float burns = smoothstep(0.35, 0.7, heat);
  float top = smoothstep(0.0, 0.3, crease);
  float inner = dot(normal, normalize(fire.xyz - world + 1e-4));
  float hot = heat + 0.15 * (grain - 0.5) + 0.12 * inner +
              mix(0.16 * (0.45 - top), 0.34 * (facing - 0.62), burns);

  // Strokes across the edge of the shade, as in print.glsl.
  float hatch = abs(fract(dot(toward, vec3(5.1, 7.3, 4.3))) - 0.5);
  float lit = dot(normal, normalize(lightFrom)) + 0.3 * (hatch - 0.25) +
              0.2 * (grain - 0.5);
  vec3 smoke = mix(soot * styleShade * 0.55, soot * styleShade, Over(-0.25, lit));
  smoke = mix(smoke, soot * styleLight * 1.25, Over(0.38, lit));
  float under = inner + 0.3 * (hatch - 0.25) - 1.3 * (1.0 - fire.w);
  smoke = mix(smoke, kEmber * 1.25, Over(0.12, under));
  smoke = mix(smoke, kFlame * 0.9, Over(0.62, under));

  vec3 color = mix(smoke, kEmber, Over(0.24, hot));
  color = mix(color, kFlame, Over(0.4, hot));
  color = mix(color, kGold, Over(0.64, hot));
  color = mix(color, kWhite, Over(0.88, hot));

  // Ink lies in the creases and round the outline, wide in one place and fine
  // in the next.
  float swell = 0.35 + 1.3 * Noise3(at * 2.1 + 5.0);
  float line = 1.0 - Over(0.034 * swell, crease);
  line = max(line, 1.0 - Over(0.2 * swell, facing));
  line = max(line, hem);
  vec3 ink = mix(kInk, vec3(0.62, 0.13, 0.03), Over(0.62, hot));
  color = mix(color, ink, line * (1.0 - 0.75 * Over(0.95, hot)));

  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // The styles draw a line at the breaks of the depth and none at its folds.
  pixel = vec4(mix(color, fogColor, fog), 0.96);
}
