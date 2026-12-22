#version 330
// The skills' ice, stones, leaves and petals, in the land's light.

in vec3 normal;
in vec3 color;
in vec3 how;
in vec3 world;
in float depth;
uniform vec3 sun;
uniform vec3 lightFrom;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform vec3 eye;
out vec4 pixel;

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

void main() {
  float hem = 0.0;
  if (how.z < 0.998) {
    float grain = 0.6 * Noise3(world * 7.0) + 0.4 * Noise3(world * 21.0);
    float over = grain - (1.08 - 1.16 * how.z);
    if (over < 0.0) {
      discard;
    }
    hem = 1.0 - smoothstep(0.0, 0.07, over);
  }
  vec3 facing = normalize(gl_FrontFacing ? normal : -normal);
  vec3 toward = normalize(sun);
  vec3 view = normalize(eye - world);
  float wrapped = clamp((dot(facing, lightFrom) + 0.25) / 1.25, 0.0, 1.0);
  float up = facing.y * 0.5 + 0.5;
  vec3 fill = ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up);
  vec3 lit = color * (fill + sunlight * wrapped);
  if (how.y > 0.0) {
    float edge = pow(1.0 - max(dot(facing, view), 0.0), 2.5);
    float gleam = pow(max(dot(reflect(-toward, facing), view), 0.0), 18.0);
    // Light that came in at the far side.
    float through = 0.35 + 0.65 * max(dot(-facing, toward), 0.0);
    vec3 clear = color * (0.85 * fill + sunlight * (0.7 * wrapped * wrapped +
                                                    0.4 * through));
    lit = mix(lit, clear, how.y) +
          how.y * (color * edge * 0.55 * (ambient + 0.4 * sunlight) +
                   sunlight * gleam * 1.1);
  }
  // What shines goes out like paper that burns.
  lit = mix(lit, color * 2.4, how.x) + color * 3.0 * hem * min(how.x * 9.0, 1.0);
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(mix(lit, fogColor, fog), 1.0);
}
