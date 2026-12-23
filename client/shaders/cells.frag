#version 330
// Corruption cells. Flat black without light, with hairlines a fixed number of
// pixels wide. Cells cut from a surface keep its color and its shading.

in vec3 normal;
in vec3 world;
in vec2 face;
in vec2 extent;
in float depth;
flat in vec4 color;
flat in float dice;
uniform vec3 hairline;
uniform vec3 eye;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform vec4 colDiffuse;
out vec4 pixel;

#include "style.glsl"

// Three bits of kind over four of edges, in the alpha of the color.
const int kBlack = 0;
const int kCut = 1;
const int kBare = 2;
const int kFrame = 3;
const int kLit = 4;
const float kPixels = 1.6;

void main() {
  int bits = int(color.a * 255.0 + 0.5);
  int kind = bits / 16;
  int edges = bits - 16 * kind;
  vec3 facing = normalize(normal);
  // From the right, left, top and bottom edge of the face, in pixels.
  vec2 wide = max(fwidth(face), vec2(1e-6));
  vec2 high = (extent - face) / wide;
  vec2 low = (extent + face) / wide;
  float line = 1e6;
  line = (edges & 1) != 0 ? min(line, high.x) : line;
  line = (edges & 2) != 0 ? min(line, low.x) : line;
  line = (edges & 4) != 0 ? min(line, high.y) : line;
  line = (edges & 8) != 0 ? min(line, low.y) : line;
  // None on a face of a few pixels, which the lines would fill.
  float drawn = 1.0 - smoothstep(kPixels - 0.5, kPixels + 0.5, line);
  float across = min(extent.x / wide.x, extent.y / wide.y);
  drawn *= smoothstep(3.0, 7.0, across);
  if (kind == kFrame && (line > kPixels || drawn < 0.5)) {
    discard;
  }
  // Near black, in three values with a cold tint in the lit ones.
  float shift = 0.8 + 0.2 * floor(dice * 3.0);
  vec3 tone = dot(facing.xz, sun.xz) > 0.0 ? vec3(0.058, 0.066, 0.096)
                                           : vec3(0.012, 0.012, 0.018);
  tone = facing.y > 0.7 ? vec3(0.112, 0.124, 0.164) : tone;
  // As dark as the night round it.
  vec3 shown = tone * shift *
               clamp(dot(ambient + sunlight, vec3(0.5)), 0.35, 1.0);
  float mark = StyledGrassMark();
  if (kind == kCut || kind == kBare) {
    vec3 own = color.rgb * colDiffuse.rgb;
    float lit = 0.72 + 0.28 * smoothstep(-0.05, 0.05, dot(facing, sun));
    shown = own * (ambient + sunlight * max(dot(facing, normalize(sun)), 0.0));
    if (style != kOwn) {
      vec3 light = own * styleLight;
      vec3 shade = own * styleShade;
      if (Printed()) {
        PrintInks(own, stylePrint.x, light, shade);
        light = kind == kBare ? styleInks[kPaper] : light;
      }
      shown = facing.y > 0.5 || dot(facing, styleFrom) > 0.0 ? light : shade;
      shown = kind == kBare && facing.y <= 0.5 ? shown * lit : shown;
    }
  }
  // An ink line round the larger faces, in the pixels where they have room.
  float ink = min(min(high.x, low.x), min(high.y, low.y));
  float inked = kind <= kCut ? smoothstep(6.0, 11.0, across) : 0.0;
  shown *= 1.0 - inked * (1.0 - smoothstep(0.7, 1.7, ink));
  shown = mix(shown, hairline, kind == kFrame ? 1.0 : drawn);
  shown = kind == kLit ? hairline * color.rgb : shown;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  fog = StyledFog(fog, world.y, depth);
  pixel = vec4(mix(shown, fogColor, fog), mark);
}
