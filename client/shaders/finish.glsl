// What a look does to the whole frame once the world is drawn, which is fine
// lines where the depth breaks and a grade. Style in style.h has what goes in
// these. The view for nerds stays as it is where its wires stand alone.

// Above 0 for a look that finishes the frame.
uniform float finish;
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
// The colors' strength and the contrast, where 1 and 0 leave them alone.
uniform vec2 finishGrade;
// A print's key ink, and how much of it a line takes.
uniform vec4 finishInk;
// From 0 to 1, how much of the paper shows in the picture.
uniform float finishPaper;
// Above 0 for a painted land, where a figure's line is clean and the land's
// is broken.
uniform float finishPaint;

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
// flat face however it leans, so twice a pixel's depth less its neighbors' is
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
  float across = (left + right - 2.0 * depth) * turns;
  float along = (below + above - 2.0 * depth) * turns;
  // On the nearer side of a break, which keeps a line as wide as it's read.
  float out_of = max(across, 0.0) + max(along, 0.0);
  // A fold that turns in takes a fainter line, and the far side of a break,
  // which turns in much further, takes none.
  float into = max(-across, 0.0) + max(-along, 0.0);
  into *= 1.0 - smoothstep(5.0, 9.0, into);
  float fold = smoothstep(finishLine.w, 2.2 * finishLine.w, out_of + 0.4 * into);
  return mix(smoothstep(8.0, 14.0, out_of), fold, folds);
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
  if (finish <= 0.0) {
    return color;
  }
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
  graded = max(mix(vec3(grey), graded, finishGrade.x), 0.0);
  vec3 curved = min(graded, 1.0);
  graded = mix(graded, curved * curved * (3.0 - 2.0 * curved),
               finishGrade.y * step(max(graded.r, max(graded.g, graded.b)), 1.0));
  // A figure of a painted land leaves 0.98 and a crown's leaves 0.96.
  float figure = finishPaint > 0.0
                     ? step(0.972, mark) * (1.0 - step(0.99, mark))
                     : 0.0;
  float crown = finishPaint > 0.0 ? step(0.9, mark) * (1.0 - step(0.972, mark))
                                  : 0.0;
  float gone = 1.0 - smoothstep(finishReach, 2.0 * finishReach, away);
  gone = mix(gone, 1.0 - smoothstep(70.0, 110.0, away), figure);
  float drawn = finishLine.x * gone * smoothstep(0.55, 0.75, mark) *
                (1.0 - crown);
  if (drawn > 0.0) {
    // Wider up close, and a drawn line swells and thins along its way.
    float wide = finishLine.y * mix(1.7, 1.0, smoothstep(2.0, 16.0, away));
    float taper = 0.6 + 0.7 * FinishNoise(place.xz * 1.3 + place.y * 1.9);
    // A cut line is wide in one place and fine in the next.
    wide *= 1.0 + finishInk.a * (1.0 - finishPaint) *
                      (1.5 * FinishNoise(place.xz * 0.7 - place.y * 1.1) - 0.6);
    float thin = mix(1.0, 0.4, smoothstep(0.0, finishReach, away));
    if (finishPaint > 0.0) {
      // The land's line is fine and broken in places, and a figure's is whole.
      taper = mix(smoothstep(0.3, 0.55, taper - 0.6) * 1.3, 1.0, figure);
      thin = mix(thin, 1.0, figure);
    }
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
    // The paper's fibers, its tooth, and how unevenly a block lays its ink,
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
