// The look of the whole frame once the world is drawn, which is fine lines
// where the depth breaks, the paper and the strength of the colors. The values
// come from Style in style.h. The view for nerds stays as it is where the wires
// stand alone.

// How far each pixel is, as OpenGL keeps it.
uniform highp sampler2D depthMap;
// A pixel as a share of the frame.
uniform vec2 finishPixel;
// In meters, the nearest and the farthest the camera draws, and how wide a
// pixel is a meter away.
uniform vec3 finishView;
// From the screen back to the world.
uniform mat4 finishBack;
// How strong the lines are, from 0 to 1, their width in pixels, how dark they
// are beside what they border, and how sharp a fold takes one.
uniform vec4 finishLine;
// In meters, where a line has thinned to a third.
uniform float finishReach;
// Where the fog begins and where it is full, in meters.
uniform vec2 finishFog;
// The colors' strength, where 1 leaves them alone.
uniform float finishSaturation;
// A print's key ink, and how much of it a line takes.
uniform vec4 finishInk;
// From 0 to 1, how much of the paper shows in the picture.
uniform float finishPaper;

#include "wires.glsl"

float FinishMeters(float depth) {
  float near = finishView.x;
  float far = finishView.y;
  return near * far / (far - depth * (far - near));
}

float FinishDice(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

float FinishNoise(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(FinishDice(i), FinishDice(i + vec2(1.0, 0.0)), f.x),
             mix(FinishDice(i + vec2(0.0, 1.0)), FinishDice(i + vec2(1.0)),
                 f.x),
             f.y);
}

// From 0 to 1, the line at a pixel. The depth OpenGL keeps is even across a
// flat face however it leans, so twice a pixel's depth less the neighbors' is
// zero on one, and more where two faces fold or one thing ends before another.
// `folds` is 0 for a pixel that takes a line at a break alone.
float FinishEdge(vec2 at, float depth, float away, float wide, float folds) {
  vec2 reach = finishPixel * wide;
  float left = texture(depthMap, at - vec2(reach.x, 0.0)).r;
  float right = texture(depthMap, at + vec2(reach.x, 0.0)).r;
  float below = texture(depthMap, at - vec2(0.0, reach.y)).r;
  float above = texture(depthMap, at + vec2(0.0, reach.y)).r;
  // In meters, against the width of a pixel there, which is how far the
  // slope of what's seen turns.
  float turns = away * (finishView.y - finishView.x) /
                (finishView.x * finishView.y * finishView.z * wide);
  vec2 back = (vec2(left, below) - depth) * turns;
  vec2 on = (vec2(right, above) - depth) * turns;
  // How far a face leans away that goes on through the pixel. Seen at a flat
  // angle the slope turns far at a fold that is hardly there, which would hatch
  // the ground in the distance.
  vec2 leans = min(abs(back), abs(on)) * vec2(lessThan(back * on, vec2(0.0)));
  vec2 turned = back + on;
  vec2 grazes = leans * leans / (3.0 * 3.0);
  vec2 folded = turned / (1.0 + grazes * grazes);
  // On the nearer side of a break, which keeps a line as wide as it's read.
  float out_of = max(folded.x, 0.0) + max(folded.y, 0.0);
  // A fold that turns in takes a fainter line, and the far side of a break,
  // which turns in much further, takes none.
  float into = max(-folded.x, 0.0) + max(-folded.y, 0.0);
  into *= 1.0 - smoothstep(5.0, 9.0, into);
  float fold = smoothstep(finishLine.w, 2.2 * finishLine.w, out_of + 0.4 * into);
  // A break goes on much further than the face leans.
  vec2 broken = max(turned, 0.0) / (1.0 + 0.4 * leans);
  float torn = smoothstep(8.0, 14.0, broken.x + broken.y);
  return max(torn, fold * folds);
}

// How much of the look a pixel takes, which is none where wires stand alone.
float FinishShown(vec3 place, float depth) {
  if (wires.x + wires.y <= 0.0) {
    return 1.0;
  }
  float look;
  if (depth >= 0.99999) {
    float turned = smoothstep(0.5 * wave.w, 0.8 * wave.w, wave.z);
    look = mix(wires.y, wires.x, turned);
  } else {
    float behind = Behind(place.xz);
    look = mix(wires.x, wires.y, behind > 0.0 ? exp(-behind / 9.0) : 1.0);
  }
  return 1.0 - clamp(look - 1.0, 0.0, 1.0);
}

// `mark` is the frame's alpha, which is low on a blade of grass and a little
// short of 1 on a tree's leaves.
vec3 Finished(vec3 color, vec2 at, float mark) {
  // A bent place lies between pixels, where the nearest texels on the two
  // sides aren't equally far and a flat slope would take lines.
  at = (floor(at / finishPixel) + 0.5) * finishPixel;
  float depth = texture(depthMap, at).r;
  float away = FinishMeters(depth);
  vec4 back = finishBack * vec4(at * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
  vec3 place = back.xyz / back.w;
  float shown = FinishShown(place, depth);
  if (shown <= 0.0) {
    return color;
  }
  vec3 graded = color;
  float grey = dot(graded, vec3(0.299, 0.587, 0.114));
  graded = max(mix(vec3(grey), graded, finishSaturation), 0.0);
  float gone = 1.0 - smoothstep(finishReach, 2.0 * finishReach, away);
  // Lines on what the fog takes would leave a drawing on blank paper.
  gone *= 1.0 - smoothstep(0.05, 0.5, (away - finishFog.x) /
                                          max(finishFog.y - finishFog.x, 1.0));
  float drawn = finishLine.x * gone * smoothstep(0.55, 0.75, mark);
  if (drawn > 0.0) {
    // Wider up close, and a drawn line swells and thins along the way.
    float wide = finishLine.y * mix(1.7, 1.0, smoothstep(2.0, 16.0, away));
    float taper = 0.6 + 0.7 * FinishNoise(place.xz * 1.3 + place.y * 1.9);
    // A cut line is wide in one place and fine in the next.
    wide *= 1.0 + finishInk.a *
                      (1.5 * FinishNoise(place.xz * 0.7 - place.y * 1.1) - 0.6);
    float thin = mix(1.0, 0.4, smoothstep(0.0, finishReach, away));
    float line = FinishEdge(at, depth, away, wide,
                            smoothstep(0.965, 0.975, mark)) *
                 min(taper * thin, 1.0);
    // A dark of what the line borders, with more color to it.
    vec3 ink = graded * finishLine.z;
    float inked = dot(ink, vec3(0.299, 0.587, 0.114));
    ink = max(mix(vec3(inked), ink, 1.35), 0.0);
    ink = mix(ink, finishInk.rgb, finishInk.a);
    graded = mix(graded, ink, line * drawn);
  }
  if (finishPaper > 0.0) {
    // The paper's fibers and tooth, and how unevenly a block lays the ink,
    // which are still on the screen as the paper is. In pixels of a frame
    // 1080 high.
    vec2 p = at * vec2(finishPixel.y / finishPixel.x, 1.0) * 1080.0;
    float fiber = FinishNoise(p * vec2(0.035, 0.45) + 7.0) - 0.5;
    float uneven = FinishNoise(p * 0.011) + 0.5 * FinishNoise(p * 0.037) - 0.75;
    float tooth = FinishDice(floor(p * 0.75)) - 0.5;
    graded *= 1.0 + finishPaper *
                        (0.022 * fiber + 0.045 * uneven + 0.012 * tooth);
  }
  return mix(color, graded, shown);
}
