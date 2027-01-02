#version 330
// A tile of a force field, a pane of light with a bright rim. It gives off
// light by day and by night.

in vec3 world;
in vec3 normal;
in vec2 within;
in float depth;
flat in float up;
flat in float dice;
flat in float flash;
flat in float left;
uniform vec3 tint;
uniform vec3 eye;
uniform float clock;
// From 0 to 1, the share of the tiles that are lit.
uniform float lit;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

#include "style.glsl"

const float kTurn = 6.2831853;

void main() {
  // 1 on the edge of the tile.
  vec2 a = abs(within);
  float out_ = max(a.x, 0.5 * a.x + 0.8660254 * a.y);
  float pixelWide = max(fwidth(out_), 1e-4);
  vec3 view = normalize(eye - world);
  float toward = dot(normalize(normal), view);
  float facing = abs(toward);
  // The far walls are fainter, which keeps the boss readable between them.
  float near_ = mix(0.4, 1.0, step(0.0, toward));

  // Of the health, tiles with a high number go dark first and flicker before.
  float on = smoothstep(-0.02, 0.02, lit - dice);
  float weak = 1.0 - smoothstep(0.0, 0.08, abs(lit - dice));
  on *= 1.0 - 0.6 * weak * step(0.5, fract(7.0 * clock + 5.0 * dice));

  // The glisten. Each tile leans a little, and catches the light as the eye
  // passes, while broad bands of light go up round the wall.
  float turn = atan(world.x, world.z);
  float catches = sin(0.9 * clock + kTurn * dice * 7.0 +
                      9.0 * dot(view, vec3(0.7, 0.5, -0.6)));
  float glint = pow(max(catches, 0.0), 22.0);
  float band = sin(3.0 * turn + 5.0 * up - 1.1 * clock) *
               sin(2.0 * turn - 7.0 * up + 0.7 * clock);
  band = smoothstep(0.35, 1.0, band);

  float rim = 1.0 - smoothstep(0.05, 0.05 + 1.5 * pixelWide, 1.0 - out_);
  // From afar a rim is wider than the share it has of a tile.
  rim *= mix(1.0, 0.45, smoothstep(0.03, 0.12, pixelWide));
  float halo = smoothstep(0.55, 1.0, out_);
  // More of the wall lies behind a pixel where it is seen from the side.
  float edge_on = pow(1.0 - facing, 2.0);
  float foot = exp(-9.0 * up);

  float body = 0.1 + 0.16 * halo + 0.2 * edge_on + 0.2 * band + 0.5 * glint +
               0.35 * foot;
  float line = 0.5 + 0.3 * band + 0.3 * foot;
  float shows = mix(0.05, body, on) + rim * mix(0.12, line, on) + 0.7 * flash;
  vec3 pale = mix(tint, vec3(1.0), 0.65);
  float white = clamp(0.55 * rim * on + glint * on + 0.35 * band * on +
                          0.8 * flash + 0.3 * foot * on,
                      0.0, 1.0);
  vec3 color = mix(1.15 * tint, 1.35 * pale, white);

  // The top thins out, tile by tile.
  shows *= 1.0 - smoothstep(0.55 + 0.3 * dice, 0.8 + 0.2 * dice, up);
  shows *= left * near_;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  fog = FlatFog(fog, world.y, depth);
  pixel = vec4(mix(color, fogColor, fog), clamp(shows, 0.0, 0.95));
  if (pixel.a < 0.004) {
    discard;
  }
}
