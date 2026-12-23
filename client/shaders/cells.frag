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
  // Fainter far off, where a pixel covers more than the line.
  float drawn = 1.0 - smoothstep(kPixels - 0.5, kPixels + 0.5, line);
  if (kind == kFrame && line > kPixels) {
    discard;
  }
  // Matt, with a fixed tone per direction for its form to show.
  float up = abs(facing.y);
  float across = abs(facing.x);
  float third = floor(dice * 3.0);
  float tone = up > 0.7 ? 0.05 + 0.028 * third
                        : across > 0.7 ? 0.028 + 0.012 * third
                                       : 0.01 + 0.006 * third;
  vec3 shown = vec3(tone, tone, tone * 1.18);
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
  shown = mix(shown, hairline, kind == kFrame ? 1.0 : drawn);
  shown = kind == kLit ? hairline * color.rgb : shown;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  fog = StyledFog(fog, world.y, depth);
  pixel = vec4(mix(shown, fogColor, fog), mark);
}
