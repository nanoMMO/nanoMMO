#version 330
// A figure for the interface, with the lines and the paper that the world has.
// The frame is twice as large as the picture, which smooths the edges. A light
// contour parts it from the dark page, as print.frag does for the items.

in vec2 fragTexCoord;
uniform sampler2D texture0;
// Width of the contour, as a share of the picture's height.
uniform float contour;
out vec4 finalColor;

#include "finish.glsl"

const int kWays = 8;
const vec3 kEdge = vec3(0.830, 0.729, 0.573);

// The least and the most of what the figure covers round a place.
vec2 CoveredRound(vec2 at) {
  vec2 found = vec2(1.0, 0.0);
  vec2 reach = contour * vec2(finishPixel.x / finishPixel.y, 1.0);
  for (int i = 0; i < kWays; ++i) {
    float turn = 6.2831853 * float(i) / float(kWays);
    float covers = texture(texture0, at + reach * vec2(cos(turn), sin(turn))).a;
    found = vec2(min(found.x, covers), max(found.y, covers));
  }
  return found;
}

void main() {
  vec3 color = vec3(0.0);
  float covered = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 corner = vec2(float(i % 2), float(i / 2)) - 0.5;
    vec2 at = fragTexCoord + corner * finishPixel;
    vec4 drawn = texture(texture0, at);
    vec2 beside = CoveredRound(at);
    // Ink along the outline would close over thin things, such as a sword.
    vec3 figure = Finished(drawn.rgb, at, min(drawn.a, beside.x));
    float covers = max(drawn.a, beside.y);
    color += covers * mix(kEdge, figure, drawn.a);
    covered += covers;
  }
  finalColor = vec4(color / max(covered, 0.001), covered / 4.0);
}
