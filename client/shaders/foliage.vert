#version 330
// Places a leaf of a crown by its number, turns it in the wind and finds how it
// stands to the light.

// From the middle of a unit ball to the leaf's foot, and its number.
layout(location = 0) in vec4 grows;
// Across the leaf from -1 to 1, along it from 0 to 1, its dice, and which
// corner of its triangle this is.
layout(location = 1) in vec4 corner;
// Of the clump, its middle and its turn, its half axes along x, up, along z and
// down, the crown's middle and the clump's color, and a leaf's length, dice,
// how many leaves the clump shows, and a leaf's length up close. A tier of a
// fir has its tip for a middle, and its radius, its height, its boughs and -1.
layout(location = 10) in vec4 middle;
layout(location = 11) in vec4 reach;
layout(location = 12) in vec4 crown;
layout(location = 13) in vec4 leaf;

uniform mat4 mvp;
uniform vec3 eye;
uniform float clock;

// These are as in world.frag.
uniform vec3 sun;
uniform vec3 lightFrom;
uniform vec3 sunlight;
uniform float haze;
uniform float hazeHeight;
uniform vec3 seaGlow;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform vec4 snowed;

out vec3 own;
// How far it faces the light, across the leaf, along it, and how much of the
// sun behind it comes through.
out vec4 stands;
// The light of lamps, and from -1 to 1, how blue or how yellow the leaf is
// beside its neighbors.
out vec4 lamped;
out vec3 misted;
// How high over the sea it is, how far from the camera, how much of the fog it
// takes, and whether snow lies on it.
out vec4 placed;
// These are for wires.glsl.
out vec3 which;
out vec2 where;

#define PLACING
#include "parting.glsl"
#include "gusts.glsl"
#include "lamps.glsl"

float Dice(float seed, float die) {
  return fract(sin(seed * 91.7 + die * 37.3) * 4375.85);
}

// From -1 to 1 over a crown, whose leaves stand out in tufts with hollows
// between them. `p` is in tufts.
float Tuft(vec3 p) {
  return sin(p.x + 1.7 * sin(0.8 * p.z)) * sin(1.1 * p.y + 1.3 * sin(p.x + p.z));
}

void main() {
  own = vec3(0.0);
  stands = vec4(0.0);
  lamped = vec4(0.0);
  misted = vec3(0.0);
  placed = vec4(0.0);
  which = vec3(1.0);
  where = vec2(0.0);
  // Past the far side, for a leaf that isn't there.
  gl_Position = vec4(0.0, 0.0, 2.0, 1.0);

  float grown = clamp((leaf.z - grows.w) / (0.3 * leaf.z), 0.0, 1.0);
  if (grown <= 0.0) {
    return;
  }
  float dice = fract(corner.z + leaf.y);
  vec2 turn = vec2(cos(middle.w), sin(middle.w));
  mat3 turned = mat3(turn.x, 0.0, -turn.y, 0.0, 1.0, 0.0, turn.y, 0.0, turn.x);
  bool tier = reach.w < 0.0;
  vec3 root;
  vec3 outward;
  // How far it stands out of its clump, from -1 to 1.
  float raised;
  float crest = 0.0;
  if (tier) {
    // Down the cone from its tip, to a rim that is further out and lower at the
    // ends of the boughs.
    float down = sqrt(0.08 + 0.92 * (0.5 * grows.y + 0.5));
    vec2 way = normalize(grows.xz + vec2(1e-5, 0.0));
    float bough = 0.5 + 0.5 * cos(reach.z * atan(way.y, way.x));
    vec3 edge = vec3(way.x, 0.0, way.y) * reach.x * mix(0.7, 0.97, bough);
    edge.y = -reach.y * mix(0.8, 0.97, bough);
    root = middle.xyz + turned * (edge * down);
    outward = normalize(turned * vec3(way.x * reach.y, reach.x, way.y * reach.y));
    raised = (1.4 * down - 0.9) + 0.5 * (bough - 0.5);
  } else {
    vec3 axes = vec3(reach.x, grows.y < 0.0 ? reach.w : reach.y, reach.z);
    vec3 at = turned * (grows.xyz * axes);
    outward = normalize(turned * (grows.xyz / axes));
    raised = Tuft(at / (0.62 * leaf.w) + 17.0 * leaf.y);
    // Over the corners of the crown's faces, also in a hollow.
    // The faces of the crown end at 0.85 of the ball's height, where a leaf at
    // the top would hover over them.
    crest = smoothstep(0.7, 1.0, grows.y);
    root = middle.xyz + at * (1.0 - 0.15 * crest) +
           outward * leaf.w * mix(0.24 + 0.3 * raised, 0.1, crest);
  }

  // The crown bows to a gust as a whole and swings back, higher leaves further.
  float bowed = Gust(crown.xz);
  float swing = sin(1.7 * clock + 0.35 * dot(crown.xz, vec2(0.8, 0.6)));
  vec3 bow = vec3(wind.x, 0.0, wind.y) *
             (wind.z * (0.2 * bowed + 0.035 * (0.4 + bowed) * swing) *
              clamp(1.0 + 0.25 * (root.y - crown.y), 0.3, 1.7));
  root += bow;

  float left = Left(root, vec4(1.0));
  if (tier) {
    // The leaves of a fir lie in more layers than those of a clump.
    left *= left;
  }
  float size = leaf.x * (0.72 + 0.56 * Dice(dice, 1.0)) * grown * left;
  if (size < 0.02) {
    return;
  }

  // Leaves lie over each other as shingles do, from the top of a clump down,
  // each turned a different way.
  vec3 level = normalize(cross(outward, vec3(0.03, 1.0, 0.05)));
  vec3 down = cross(outward, level);
  float spin = (tier ? 0.9 : 2.6) * (Dice(dice, 2.0) - 0.5);
  float lifted = tier ? 0.02 + 0.3 * Dice(dice, 3.0)
                      : 0.25 + 0.5 * Dice(dice, 3.0) + 0.15 * raised;
  lifted *= 1.0 - 0.6 * crest;
  vec3 along = cos(spin) * down + sin(spin) * level + outward * lifted;
  float gust = Gust(root.xz);
  float sway = clock * (2.4 + 2.2 * Dice(dice, 4.0)) + 6.2831853 * dice;
  along += wind.z * ((0.03 + 0.12 * gust) * sin(sway) * outward +
                     (0.03 + 0.08 * gust) * cos(1.3 * sway) * level +
                     0.18 * gust * vec3(wind.x, 0.15, wind.y));
  along = normalize(along);
  vec3 across = normalize(cross(along, outward));
  // Turns leaves seen from their edge toward the camera, where they would leave
  // a thin line.
  vec3 view = normalize(eye - root);
  vec3 open = cross(along, view);
  open *= dot(open, across) < 0.0 ? -1.0 : 1.0;
  float edgewise = 1.0 - abs(dot(cross(across, along), view));
  across = normalize(mix(across, open, 0.75 * edgewise * edgewise) + 1e-5);
  vec3 face = cross(across, along);
  face *= dot(face, outward) < 0.0 ? -1.0 : 1.0;

  float t = corner.y;
  float wide = tier ? 0.36 : 0.62;
  vec3 point = root + size * (along * t + 0.5 * wide * across * corner.x -
                              face * (0.09 * abs(corner.x) + 0.2 * t * t));

  // A clump is lit as a ball and as a part of its crown.
  vec3 round = normalize(root - bow - crown.xyz);
  vec3 facing = normalize(mix(round, outward, 0.45));
  vec3 key = normalize(0.6 * lightFrom + 0.35 * view + vec3(0.0, 1.0, 0.0));
  float form = dot(facing, key) + 0.2 + 0.25 * (Dice(dice, 5.0) - 0.5) +
               0.26 * raised;
  vec3 toward = normalize(sun);
  float through = pow(max(dot(-view, toward), 0.0), 4.0) *
                  (1.0 - abs(dot(facing, view)));

  vec3 color = vec3(floor(crown.w / 65536.0),
                    mod(floor(crown.w / 256.0), 256.0), mod(crown.w, 256.0)) /
               255.0;
  float tint = Dice(dice, 6.0) - 0.5;
  own = color * (1.0 + 0.12 * wind.z * gust);
  stands = vec4(form, corner.x, t, through);

  gl_Position = mvp * vec4(point, 1.0);
  float depth = gl_Position.w;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying = exp(-max(point.y, 0.0) * 1.1 / hazeHeight);
  float hazy = min(haze * lying, 0.9) * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  lamped.rgb = Nearby(root, facing) + seaGlow * exp(-max(point.y, 0.0) / 1.2);
  misted = fogColor + sunlight * 0.35 * pow(max(dot(-view, toward), 0.0), 8.0) +
           lamped.rgb * 0.35 * (1.0 - fog);
  lamped.w = 2.0 * tint;
  float snowy = facing.y + 0.3 * (Dice(dice, 7.0) - 0.5) > 1.0 - snowed.a
                    ? step(0.001, snowed.a)
                    : 0.0;
  placed = vec4(point.y, depth, fog, snowy);
  int nth = int(corner.w + 0.5);
  which = vec3(nth == 0, nth == 1, nth == 2);
  where = point.xz;
}
