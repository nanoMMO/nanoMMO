#version 330

in vec3 normal;
in vec4 color;
in float depth;
in vec3 world;
in vec3 local;
in vec3 extent;
in vec3 corner;
#ifndef MASONRY
in vec3 rounded;
in vec4 massed;
#endif
#ifdef BARK
in highp vec2 grain;
#endif
// The lamplight and the shade that a town's walls leave.
in vec2 still;
#ifdef INSTANCED
// From instanced.vert, for each mesh.
flat in vec4 colDiffuse;
flat in vec4 traits;
flat in vec4 washed;
in vec3 rest;
// Meters to a unit of `rest` on what shows wear, under 0 on bone, or 0.
in float wears;
// Surface in figures.proto.
flat in float made;
// How far the mesh faces up, before the bones.
in float upward;
#define emission max(traits.x, 0.0)
// Under 0, how fresh a blow on a player is, [0, 1].
#define struck max(-traits.x, 0.0)
#define dissolve traits.y
#define rimmed traits.z
#define stone traits.w
#define matte washed.w
// A struck player is pale above kPales, and red below.
const float kPales = 0.7;
const vec3 kBlow = vec3(1.25, 1.2, 1.1);
const vec3 kHurts = vec3(0.86, 0.13, 0.09);
#else
const float matte = 0.0;
uniform vec4 colDiffuse;
// From 0 to 1, for cut stone.
uniform float stone;
uniform float dissolve;
uniform float rimmed;
uniform float emission;
#endif
uniform sampler2D texture0;
uniform float tile;
// 1 for the marks on the ground, which end unevenly.
uniform float ragged;
uniform vec3 ember;
// What the clouds leave of the sun, by where that light would meet the sea, and
// how far across the ground it goes for a meter down.
uniform sampler2D cloudMap;
uniform vec3 cloudPlace;
uniform vec2 slant;
uniform float cloudShade;
// In meters over the sea, under which the floating islands shade.
uniform float islandsFrom;
// In meters. A phone's default precision is too low for the shadow map.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowTexel;
uniform float shadowDepth;
uniform float shadowStrength;
// The way to the sun the map was cast from, at least 27° up.
uniform vec3 shadowSun;
uniform vec3 sun;
// Where the light comes from, which is higher than a low sun, for the ground.
uniform vec3 lightFrom;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
// hazeHeight is how far over the sea it thins out to a third.
uniform float haze;
uniform float hazeHeight;
// The light of fires and the like from above, and where it comes from, weighed
// by how bright it is. The last of glowPlace is 0 without any.
uniform highp sampler2D glowColor;
uniform highp sampler2D glowFrom;
uniform vec3 glowPlace;
uniform vec3 seaGlow;
// The share of the light of lamps, fires and spells that this gets.
uniform vec3 nearShare;
uniform vec3 fogColor;
uniform vec3 zenith;
uniform float fogNear;
uniform float fogFar;
// From 0 by day to 1 at night, for the town's windows.
uniform float lamplight;
// In seconds, for bulbs to twinkle by.
uniform float clock;
// From 0, dry, to 1, soaked.
uniform float wetness;
// From 0 to 1, how hard it rains.
uniform float raining;
// The color of the snow on the leaves, and the share of them under it.
uniform vec4 snowed;
// To where foliage.vert covers the crowns with leaves, in meters, and 0 where it
// doesn't.
uniform float leafed;
// 1 for a camera under water.
uniform float underwater;
uniform vec3 eye;
out vec4 pixel;

#include "ground.glsl"
#include "light_net.glsl"
#include "wires.glsl"
#define STYLE_CASTS
#include "style.glsl"
#ifdef INSTANCED
#include "wear.glsl"
#endif

// In meters, half a shadow's soft edge. A phone's map has wider texels.
const float kSoftness = 0.08;
#ifdef GL_ES
const int kReads = 8;
#else
const int kReads = 16;
#endif
const vec3 kLantern = vec3(1.9, 1.1, 0.5);
// Of lamplight by day, for the lamps in a house.
const float kIndoors = 0.5;
// The alpha at the far edge of a lock of hair, as in figures.cc.
const float kHairAcross = 180.0;
// What water leaves of the color of hair and cloth, and what lava leaves.
const vec3 kDamp = vec3(0.6, 0.64, 0.74);
const vec3 kCoal = vec3(0.1, 0.07, 0.09);
const vec3 kCoals = vec3(1.2, 0.42, 0.08);
// In meters, how far a smooth hill is over the triangles at most.
const float kHillLift = 0.8;
const mat2 kGolden = mat2(-0.737369, 0.675490, -0.675490, -0.737369);

float Clouded() {
  if (cloudShade <= 0.0) {
    return 1.0;
  }
  vec2 ground = world.xz - slant * world.y;
  vec2 left =
      texture(cloudMap, (ground - cloudPlace.xy) * cloudPlace.z + 0.5).rg;
  return world.y < islandsFrom ? left.r * left.g : left.r;
}

// How squarely the shadow map's sun meets a triangle or the smooth surface that
// it's part of. By the triangle alone, those of a bumpy surface would each fade
// a shadow over it by another share.
float Squarely(vec3 face, vec3 facing) {
  return max(dot(face, shadowSun), dot(facing, shadowSun));
}

// From 0, hidden, to 1, lit, by reads on a spiral turned at each pixel, of a
// place `lift` meters off the surface.
float Blocked(vec3 face, float squarely, float lift, float towards, vec3 across,
              vec3 along) {
  float shows = smoothstep(0.05, 0.25, squarely);
  if (shadowStrength <= 0.0 || towards <= 0.0 || shows <= 0.0) {
    return 1.0;
  }
  vec3 lifted = world + face * lift;
  vec4 seen = lightSpace * vec4(lifted, 1.0);
  vec3 at = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(at.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.88, 1.0, max(edge.x, edge.y));
  if (fade <= 0.0 || at.z >= 1.0) {
    return 1.0;
  }
  // How the depth changes across the map, and the bias against striped faces.
  float size = float(textureSize(shadowMap, 0).x);
  float wide = shadowTexel * size;
  mat3 turn = mat3(lightSpace) * 0.5;
  vec3 x = turn * across;
  vec3 y = turn * along;
  float area = x.x * y.y - x.y * y.x;
  vec2 slope = abs(area) > 1e-14
                   ? vec2(y.y * x.z - x.y * y.z, x.x * y.z - y.x * x.z) / area
                   : vec2(0.0);
  float steepest = 20.0 * wide / shadowDepth;
  slope *= min(1.0, steepest / max(length(slope), 1e-6));
  float bias = 0.02 / shadowDepth + (abs(slope.x) + abs(slope.y)) / size;
  float radius = max(kSoftness, 1.5 * shadowTexel) / wide;
  float spin = 6.2831853 * fract(52.9829189 * fract(dot(
                               gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  vec2 way = vec2(cos(spin), sin(spin));
  float lit = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 shift = way * (radius * sqrt((float(i) + 0.5) / 4.0));
    lit += texture(shadowMap,
                   vec3(at.xy + shift, at.z - bias + dot(slope, shift)));
    way = kGolden * way;
  }
  // Most pixels are far from a shadow's edge, and need no more reads.
  bool edgeless = lit < 0.001 || lit > 3.999;
  if (edgeless) {
    return mix(1.0, 0.25 * lit, shadowStrength * fade * shows);
  }
  for (int i = 4; i < kReads; ++i) {
    vec2 shift = way * (radius * sqrt((float(i) - 3.5) / float(kReads - 4)));
    lit += texture(shadowMap,
                   vec3(at.xy + shift, at.z - bias + dot(slope, shift)));
    way = kGolden * way;
  }
  return mix(1.0, lit / float(kReads), shadowStrength * fade * shows);
}

float Hash3(vec3 p) {
  return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

// Value noise.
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

#ifndef MASONRY
// The highest that the ground climbs.
const float kReach = 0.87;

// From 0 to 1, how much of the ground lies on what stands in it, in tongues
// that climb it unevenly.
float Overgrown(vec3 at, float over) {
  float climbs = 0.82 * Noise3(vec3(at.x * 2.9, at.y * 1.1, at.z * 2.9)) +
                 0.18 * Noise3(at * vec3(11.0, 8.0, 11.0));
  float reach = 0.09 + 0.75 * climbs * climbs;
  return 1.0 - smoothstep(reach - 0.01, reach + 0.01, over);
}
#endif

// Darker along the edges and between the courses of blocks, with a grain.
float Stone(vec3 facing) {
  vec3 at = local * extent;
  vec3 axis = abs(facing);
  // The pixel's face is the nearest, which makes the edges the next.
  vec3 from = 0.5 * extent - abs(at);
  float edge = from.x + from.y + from.z - min(from.x, min(from.y, from.z)) -
               max(from.x, max(from.y, from.z));
  // At least a pixel and a half wide, which keeps a far edge crisp.
  float edge_width = max(0.05, 1.5 * fwidth(edge));
  float shade = mix(0.55, 1.0, smoothstep(0.0, edge_width, edge));
  if (axis.y < 0.5 && extent.y > 1.2) {
    float course = abs(fract(at.y / 0.5 + 0.5) - 0.5) * 0.5;
    float course_width = max(0.02, 1.5 * fwidth(course));
    shade *= mix(0.7, 1.0, smoothstep(0.0, course_width, course));
  }
  // The fine grain would flicker where a pixel is too large to show it.
  float fine = 1.0 - smoothstep(0.03, 0.09, length(fwidth(world)));
  float grain = mix(Noise3(world * 3.0),
                    0.6 * Noise3(world * 3.0) + 0.4 * Noise3(world * 11.0),
                    fine);
  return shade * (0.84 + 0.3 * grain);
}

// As glow.frag added it up, with or without what the land is painted with.
vec3 Glowing(vec2 ground, float whole) {
  vec2 at = (ground - glowPlace.xy) * glowPlace.z + 0.5;
  vec2 edge = abs(at - 0.5);
  vec4 lamps = texture(glowColor, at);
  float most = max(lamps.r, max(lamps.g, lamps.b));
  vec3 glow = lamps.rgb *
              (1.0 - (1.0 - whole) * min(lamps.a / max(most, 1e-4), 1.0));
  // A house of lit windows would be far past white where they all reach.
  return glow / (1.0 + 0.4 * max(glow.r, max(glow.g, glow.b))) *
         (1.0 - smoothstep(0.44, 0.5, max(edge.x, edge.y)));
}

// The way to the lamps and fires around `at`, by their strength there, or 0.
vec3 TowardLamps(vec3 at) {
  if (glowPlace.z <= 0.0) {
    return vec3(0.0);
  }
  vec4 from = texture(glowFrom, (at.xz - glowPlace.xy) * glowPlace.z + 0.5);
  return from.w < 1e-4
      ? vec3(0.0)
      : normalize(from.xyz / from.w - vec3(0.0, at.y, 0.0));
}

// `whole` is 1 for what the land isn't painted with too, or 0.
vec3 Nearby(vec3 facing, float whole) {
  vec3 sum = seaGlow * exp(-max(world.y, 0.0) / 1.2);
  if (glowPlace.z <= 0.0) {
    return sum;
  }
  vec4 from = texture(glowFrom, (world.xz - glowPlace.xy) * glowPlace.z + 0.5);
  if (from.w < 1e-4) {
    return sum;
  }
  vec3 apart = from.xyz / from.w - vec3(0.0, world.y, 0.0);
  float turned = dot(facing, apart / max(length(apart), 0.001)) * 0.6 + 0.4;
  // Less for what's high over the light or far below it.
  float off = max(abs(apart.y) - 1.5, 0.0);
  return sum + Glowing(world.xz, whole) * max(turned, 0.0) * exp(-off * off / 14.0);
}

// From 0 to 1, where drops have just hit a puddle.
float Drops(vec2 at) {
  float rings = 0.0;
  for (int i = 0; i < 2; ++i) {
    vec2 spot = at * (i == 0 ? 2.6 : 3.7) + float(i) * 17.3;
    vec2 cell = floor(spot);
    float dice = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
    float t = fract(clock * (1.1 + 0.5 * dice) + dice * 13.0);
    float turn = floor(clock * (1.1 + 0.5 * dice) + dice * 13.0);
    vec2 hit = 0.3 + 0.4 * vec2(fract(dice * 57.0 + turn * 0.37),
                                fract(dice * 91.0 + turn * 0.61));
    float away = length(spot - cell - hit);
    rings += (1.0 - t) * (1.0 - smoothstep(0.0, 0.07, abs(away - 0.3 * t)));
  }
  return min(rings, 1.0);
}

// What the waves leave of the sun under them, by where the light comes through.
vec3 OnBed(float level) {
  float down = max(-world.y, 0.0);
  float line = LightNet(1.3 * (world.xz - slant * world.y), clock);
  // It breaks off along the way, more so in deep water.
  float share = 0.6 - 0.16 * down +
                0.5 * sin(1.1 * world.x + 1.9 * sin(0.8 * world.z));
  float wide = 0.1 * clamp(share, 0.0, 1.0);
  float net = 1.0 - smoothstep(0.3 * wide, 1.7 * wide + fwidth(line), line);
  return underwater * net * smoothstep(0.0, 0.25, share) *
         smoothstep(0.2, 0.7, level) * exp(-0.15 * down) *
         (1.0 - smoothstep(3.5, 13.0, distance(eye, world))) *
         vec3(0.4, 0.46, 0.4);
}

float Shadowed(vec3 face, float squarely, float lift, float towards,
               vec3 across, vec3 along) {
  return (underwater > 0.0 ? 0.4 : 1.0) * Clouded() *
         Blocked(face, squarely, lift, towards, across, along);
}

#ifdef MASONRY
#include "masonry.glsl"
#endif
#ifdef PARTING
#include "parting.glsl"
#endif
#if !defined(MASONRY) && !defined(INSTANCED)
#define CRAGS
#include "crag.glsl"
#endif

// What a window, a bulb or a star shines with over `lit`, the color in the
// light that falls on it. `burns` is the lamplight there.
vec3 Shine(vec3 lit, bool lamp, bool bulb, float burns) {
  if (lamp) {
    // Some rooms burn low and some bright, by the pane's color.
    float glow = 0.55 + 1.1 * dot(color.rgb, vec3(0.45, 0.4, 0.15)) / 0.42;
    vec3 flame = mix(vec3(1.0, 0.5, 0.16), vec3(1.0, 0.76, 0.4),
                     clamp(glow - 0.6, 0.0, 1.0));
    return burns * max(flame * 1.25 * clamp(glow, 0.5, 1.5) - lit, 0.0);
  }
  // The last bits of a bulb's color set it twinkling out of step.
  float dice = fract(sin(dot(floor(color.rgb * 255.0 + 0.5),
                             vec3(12.9898, 78.233, 37.719))) * 43758.5453);
  float twinkle = bulb
      ? 0.45 + 0.55 * (0.5 + 0.5 * sin(clock * (1.6 + dice) + dice * 40.0))
      : 1.0;
  return max(color.rgb * (1.1 + 2.4 * lamplight) * twinkle -
                 lit * (0.75 + 0.25 * lamplight),
             0.0);
}

#ifndef MASONRY
// Volcanic glass, which breaks in large planes that each lean a different way.
//
//      _________
//     |   /     |     a face of a column, with the edges lit on one side
//     |__/\     |
//     |    \____|
//     |____/    |
//
// `pixel_size` is in meters. Edges too thin for the pixels fade out.
vec3 Obsidian(vec3 own, vec3 at, vec3 facing, vec3 view, vec3 toward,
              float sunny, float pixel_size) {
  bool level = facing.y > 0.6;
  vec3 side = level ? vec3(1.0, 0.0, 0.0)
                    : normalize(vec3(-facing.z, 1e-4, facing.x));
  vec3 up = level ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
  vec2 size = level ? vec2(1.3, 1.3) : vec2(1.15, 2.7);
  // Faces that turn elsewhere are cut elsewhere.
  vec2 where = (vec2(dot(at, side), dot(at, up)) +
                17.0 * floor(3.0 * facing.xz + 0.5)) / size;
  vec2 home = floor(where);
  float nearest = 9.0;
  float second = 9.0;
  vec2 cell = home;
  vec2 to = vec2(0.0);
  vec2 beside = vec2(0.0);
  for (int j = -1; j <= 1; ++j) {
    for (int i = -1; i <= 1; ++i) {
      vec2 next = home + vec2(i, j);
      vec2 way = next - where + vec2(FlatDice(next), FlatDice(next + 41.0));
      float far = dot(way, way);
      if (far < nearest) {
        second = nearest;
        beside = to;
        nearest = far;
        to = way;
        cell = next;
      } else if (far < second) {
        second = far;
        beside = way;
      }
    }
  }
  vec2 lean = vec2(FlatDice(cell + 7.0), FlatDice(cell + 19.0)) - 0.5;
  vec3 turned = normalize(facing + 0.55 * (side * lean.x + up * lean.y));
  vec2 light = normalize(vec2(dot(toward, side), dot(toward, up)) + 1e-4);
  float tone = 0.94 + 0.95 * dot(lean, light);
  tone *= 0.93 + 0.14 * smoothstep(0.45, 0.5, FlatNoise(where * vec2(1.1, 3.1)));
  // Meters to the edge.
  float edge = 0.5 * (second - nearest) /
               max(length((beside - to) / size), 1e-3);
  float bevel = (1.0 - smoothstep(0.012, 0.018 + pixel_size, edge)) *
                (1.0 - smoothstep(0.02, 0.07, pixel_size));
  tone += 0.8 * bevel * smoothstep(0.3, 0.7, dot(normalize(beside - to), light));

  // Black glass leaves little of the blue that the shade has.
  vec3 shade = mix(styleShade, vec3(StyleLuma(styleShade)), 0.45);
  float lit = smoothstep(-0.02, 0.02, dot(facing, toward));
  vec3 shown = own * tone * mix(shade, styleLight, sunny * lit);
  vec3 bounced = reflect(-view, turned);
  float glint = smoothstep(0.94, 0.95, dot(bounced, toward)) * sunny;
  float flatly = pow(1.0 - max(dot(facing, view), 0.0), 4.0);
  vec3 mirrored = mix(fogColor, zenith, smoothstep(0.0, 0.7, bounced.y));
  // A sheen around the fires, and the planes that mirror one stand out of it.
  float caught = dot(bounced, TowardLamps(at));
  float burns = 0.09 * smoothstep(-0.2, 0.74, caught) +
                0.16 * smoothstep(0.74, 0.86, caught) +
                0.3 * smoothstep(0.9, 0.96, caught);
  return mix(shown, mirrored, 0.03 + 0.12 * flatly) +
         0.09 * glint * styleLight + burns * Glowing(at.xz, 1.0);
}
#endif

void main() {
  // Blended away. With a discard in it, the shader would run for what's hidden
  // behind other things too.
  float burning = 0.0;
  if (dissolve > 0.0) {
    float grain = 0.6 * Noise3(world * 6.0) + 0.4 * Noise3(world * 19.0);
    float left = grain - (1.2 * dissolve - 0.1);
    if (left < 0.0) {
      pixel = vec4(0.0);
      return;
    }
    burning = 1.0 - smoothstep(0.0, 0.06, left);
  }
  vec3 facing = normalize(gl_FrontFacing ? normal : -normal);
#ifdef MASONRY
  Stonework work = Lay(facing, world, eye, sun);
  facing = work.facing;
  styleIndoors = 1.0 - smoothstep(0.92, 0.99, baked.x);
  styleCold = lamplight * lamplight * (1.0 - smoothstep(0.1, 0.65, baked.y));
#endif
#ifndef MASONRY
  float level = facing.y;
  vec3 plane = facing;
  facing = StyleFacing(facing, rounded);
  bool rooted = massed.a > 1.5;
  float grown = 0.0;
  vec3 outward = facing;
  if (rooted && massed.a < 2.5 + kReach) {
    grown = Overgrown(world, massed.a - 2.5);
    facing = normalize(mix(facing, normalize(rounded), grown));
  }
#endif
  vec3 toward = normalize(sun);
  float towards = dot(facing, lightFrom);
  // Before a branch, where they'd be unknown.
  vec3 across = dFdx(world);
  vec3 along = dFdy(world);
#ifdef PARTING
  float whole = min(Left(world, color), cutLeft);
  if (trunkLeft < 1.0 ? Covered(gl_FragCoord.xyz) : Parted(whole)) {
    discard;
  }
#endif
#ifdef BARK
  barkGrain = grain;
  barkPixel = vec3(fwidth(grain), sqrt(min(dot(across, across),
                                           dot(along, along))));
#endif
  // The triangle's normal, as the shadow map holds it.
  vec3 crossed = cross(across, along);
  vec3 face = dot(crossed, crossed) > 1e-20 ? normalize(crossed) : facing;
#ifdef MASONRY
  face = dot(face, facing) < 0.0 ? -face : face;
#else
  face = dot(face, outward) < 0.0 ? -face : face;
#endif
  float squarely = Squarely(face, facing);
  bool creeper = ragged <= 0.0 && abs(color.a * 255.0 - 248.0) < 0.5;
  vec4 spot = vec4(0.0, 0.0, -1000.0, 0.0);
  float over = 1000.0;
  if (landHalf > 0.0) {
    spot = GroundAt(world.xz);
    over = max(world.y - spot.b, 0.0);
  }
  float lift = shadowTexel;
  float hill = 1.0;
#ifndef MASONRY
  if (landHalf > 0.0 && shadowStrength > 0.0 &&
      dot(facing, shadowSun) < 0.6) {
    float met = MeetsHill(world, spot.b, shadowSun);
    hill = HillLeaves(met, shadowStrength);
    // Near the edge of the light, triangles don't shade those beside them.
    lift += kHillLift * (1.0 - smoothstep(0.2, 0.44, met));
  }
#endif
  // The leaves on a wall leave no shadows on one another, and those that turn
  // from the sun are in the shade, as Blocked() leaves that to the light.
  float shade =
      creeper ? Shadowed(facing, squarely, 0.2, towards, across, along) *
                    smoothstep(0.0, 0.2, dot(facing, shadowSun))
              : Shadowed(face, squarely, lift, towards, across, along) * hill;
#ifndef MASONRY
  // The walls of a room that the sun grazes are in the shade.
  if (still.x < 0.0) {
    styleIndoors = 1.0;
    shade *= shadowStrength * smoothstep(0.05, 0.25, dot(face, shadowSun));
  }
  // Though lit as the ground is, it's in the shade on the side away from the
  // sun.
  if (grown > 0.0) {
    shade *= 1.0 - grown * shadowStrength *
                       (1.0 - smoothstep(0.05, 0.25, dot(face, shadowSun)));
  }
#endif

  // The color's alpha marks wood, leaves, bark, windows, bulbs, stars, volcanic
  // glass and the ground of a slope.
  bool wood = abs(color.a * 255.0 - 254.0) < 0.5;
  bool bark = abs(color.a * 255.0 - 253.0) < 0.5;
  bool leaves = abs(color.a * 255.0 - 252.0) < 0.5;
  bool lamp = abs(color.a * 255.0 - 251.0) < 0.5;
  bool bulb = abs(color.a * 255.0 - 250.0) < 0.5;
  bool star = abs(color.a * 255.0 - 249.0) < 0.5;
  bool glass = rimmed < 0.5 && abs(color.a * 255.0 - 247.0) < 0.5;
  // On a figure, from 192 to 247, the share of the light that paper lets
  // through to the side in the shade.
  bool sheer = rimmed > 0.5 && color.a > 191.5 / 255.0 &&
               color.a < 247.5 / 255.0;
  float through = sheer ? (color.a * 255.0 - 192.0) / 55.0 : 0.0;
#ifdef MASONRY
  vec3 own = work.color;
#else
  vec3 own = colDiffuse.rgb * color.rgb;
  // The color among the neighbors, as in round.glsl.
  vec3 mass = colDiffuse.rgb * massed.rgb;
  if (rooted) {
    mass = mix(own, mass, grown);
  }
#ifdef BARK
  if (bark && barkGrain.x > 0.5) {
    vec2 grown_on = (rooted ? 1.0 - grown : 1.0) * BarkGrowth(world, facing);
    mass = mix(mass, kBarkMoss, grown_on.x);
    mass = mix(mass, kLichen, grown_on.y);
    barkHere = BarkAt(1.0 - smoothstep(-0.3, 0.6, towards),
                      Printed() ? 1.0 : 0.0);
  }
#endif
#endif
  bool slope = false;
  bool soil = false;
  bool boulder = false;
  vec3 worn = vec3(1.0);
#ifdef CRAGS
  soil = ragged <= 0.0 && abs(color.a - kSoil) < 0.002;
  slope = ragged <= 0.0 && color.a > kBareFrom - 0.002 &&
          color.a < kBareTo + 0.002;
  if (slope) {
    Crag crag = CragAt(world, facing, toward,
                       (color.a - kBareFrom) / (kBareTo - kBareFrom),
                       max(length(across), length(along)));
    // `massed` has the turf.
    mass = mix(mass, own, crag.shows);
    own = mass;
    facing = normalize(mix(facing, crag.facing, crag.shows));
    worn = vec3(mix(1.0, crag.tone, crag.shows));
  }
  boulder = ragged <= 0.0 && color.a > kBoulderFrom - 0.002 &&
            color.a < kBoulderTo + 0.002;
  if (boulder && grown < 1.0) {
    Crag crag = BoulderAt(
        world, facing,
        rooted ? (color.a - kBoulderFrom) / (kBoulderTo - kBoulderFrom) : 0.0,
        max(length(across), length(along)));
    // `massed` has the moss, or the rock's mean where there's none.
    mass = mix(colDiffuse.rgb * massed.rgb, mass, max(crag.shows, grown));
    worn = vec3(mix(1.0, crag.tone, crag.shows * (1.0 - grown)));
  }
#endif
  float coals = 0.0;
#ifdef INSTANCED
  if (washed.x > 0.0) {
    float line = washed.y + 0.02 * sin(11.0 * world.x + 7.0 * world.z);
    float soaked = washed.x * (1.0 - smoothstep(-0.02, 0.02, world.y - line));
    mass *= mix(vec3(1.0), kDamp, soaked);
  }
  if (washed.z > 0.0) {
    // Patches that shrink as it wears off, with edges that glow at first.
    float burnt = 0.9 * washed.z - StyleNoise(vec3(7.0, 4.0, 7.0) * rest);
    float coal = 0.9 * smoothstep(0.0, 0.03, burnt);
    mass = mix(mass, kCoal, coal);
    coals = (1.0 - smoothstep(0.015, 0.035, abs(burnt))) *
            smoothstep(0.55, 0.9, washed.z);
  }
#endif
#ifndef MASONRY
  if (stone > 0.0 && extent.x > 0.0) {
    mass *= mix(1.0, Stone(facing), stone);
  }
  if (tile > 0.0) {
    vec3 blend = pow(abs(facing), vec3(4.0));
    blend /= blend.x + blend.y + blend.z;
    mass *= texture(texture0, world.zy / tile).rgb * blend.x +
            texture(texture0, world.xz / tile).rgb * blend.y +
            texture(texture0, world.xy / tile).rgb * blend.z;
  }
#endif

  // Eyes used to a lamp see little of the moon beside it.
  float burns = still.x < 0.0 ? max(lamplight, kIndoors) : lamplight;
  float lamps = abs(still.x) * burns;
#ifdef MASONRY
  lamps = work.lanterns * lamplight;
#endif
  float dimmed = max(1.0 - 1.125 * lamps, 0.25);
#ifdef MASONRY
  // A land with a bright star has torches that burn all day.
  flatLeft = dimmed;
#endif
  // What the fires, the lamps and the surface's glow add.
  // The ivy of a castle isn't painted with the light of the lamps, as that of a
  // town is.
  bool unpainted = creeper && still.x <= 0.0;
  vec3 near = Nearby(facing, unpainted ? 1.0 : rimmed) * nearShare;
  vec3 lamped = emission + kLantern * lamps + near;
  // What an ember, a window, a bulb or a star shines with.
  vec3 aglow = ember * 4.0 * burning + kCoals * coals;
  float up = facing.y * 0.5 + 0.5;
  vec3 fill = ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up);
#ifdef MASONRY
  // The corners have what reaches them of the sky and the torches.
  fill = fill * (1.0 - 0.62 * still.y) * work.sky + work.torchlight;
#else
  if (lamp || bulb || star) {
    aglow += Shine(own * (fill + lamped +
                          sunlight * shade * max(towards, 0.0) * dimmed),
                   lamp, bulb, burns);
  }
#endif
  vec3 view = normalize(eye - world);
  float kind = rimmed > 0.5 ? kFigure
               : leaves   ? kLeaves
               : bark     ? kBark
               : creeper  ? kCreeper
                          : kLand;
#ifdef MASONRY
  vec3 lit = FlatSurface(
      own, lamped + work.torchlight,
      aglow + work.glow * mix(fill + sunlight, vec3(1.0), work.own), world,
      facing,
      min(min(shade, dimmed),
          Indoors(work, face, world, lightSpace, shadowStrength)),
      0.0, matte, vec3(1.0), kind);
  lit *= InRoom(work);
#else
  kind = grown > 0.5 ? kClimbed : kind;
  if (leaves && snowed.a > 0.0) {
    // On what's nearly flat too, since the trees of a sky island are one mesh
    // and rounded as one.
    float lies = max(facing.y, 2.0 * level - 1.2);
    if (lies + 0.3 * (StyleNoise(world * 1.4) - 0.5) > 1.0 - snowed.a) {
      mass = snowed.rgb;
      kind = kSnowed;
    }
  }
  if (leaves && leafed > 0.0) {
    // Dark up close, as the inside of a crown that shows between the leaves.
    mass *= mix(0.6, 1.0, smoothstep(0.2 * leafed, leafed, distance(eye, world)));
  }
#ifdef INSTANCED
  float sheen = rooted ? 0.0 : massed.a * color.g / max(massed.g, 0.01);
  if (wears != 0.0 && sheen > 0.0) {
    worn = FlatHair(massed.rgb, rest * abs(wears), clamp(sheen, 0.4, 1.4),
                    clamp(color.a * 255.0 / kHairAcross, 0.0, 1.0),
                    distance(eye, world));
    sheen = 0.0;
  } else if (wears != 0.0) {
    worn = Wear(mass, rest * abs(wears), upward, made, wears < 0.0,
                matte > 0.5, facing, view, distance(eye, world));
  }
#else
  float sheen = rooted ? 0.0 : massed.a * color.g / max(massed.g, 0.01);
#endif
  vec3 lit =
      FlatSurface(mass, lamped, aglow, world, facing,
                  min(shade, dimmed), sheen - through, matte, worn, kind);
#endif
  if (underwater > 0.0) {
    lit *= 1.0 + OnBed(facing.y);
  }
#ifdef MASONRY
  lit += sunlight * shade * work.gloss *
         pow(max(dot(reflect(-toward, facing), view), 0.0), 40.0);
#endif
  if (wetness > 0.0) {
    float wet = wetness * smoothstep(0.55, 0.9, facing.y);
#ifdef MASONRY
    wet *= work.outdoors;
#else
    wet *= step(0.0, still.x);
#endif
    lit *= 1.0 - 0.24 * wet;
    // The puddles lie on the ground alone, where it's flat.
    float bar = mix(1.0, 0.6, wetness);
    float pool = smoothstep(bar, bar + 0.045, spot.g) *
                 smoothstep(0.95, 0.985, facing.y) *
                 (1.0 - smoothstep(0.12, 0.25, world.y - spot.b)) *
                 (1.0 - rimmed) * smoothstep(0.02, 0.1, world.y);
#ifdef MASONRY
    pool = 0.0;
#endif
    vec3 surface = facing;
    if (pool > 0.0) {
      float ring = raining > 0.0 ? raining * Drops(world.xz) : 0.0;
      surface = normalize(vec3(0.12 * ring, 1.0, 0.12 * ring));
      vec3 bounced = reflect(-view, surface);
      vec3 mirrored = mix(fogColor, zenith, smoothstep(0.0, 0.6, bounced.y));
      if (glowPlace.z > 0.0) {
        mirrored += 0.8 * Glowing(world.xz + 1.5 * bounced.xz, 1.0);
      }
      float flatly = pow(1.0 - max(dot(surface, view), 0.0), 2.5);
      lit = mix(lit * (1.0 - 0.45 * pool), mirrored,
                pool * (0.2 + 0.75 * flatly)) +
            mirrored * 0.3 * ring * pool;
    }
    float shine = max(dot(reflect(-toward, surface), view), 0.0);
    lit += sunlight * shade *
           (0.45 * wet * pow(shine, 60.0) + 1.5 * pool * pow(shine, 240.0));
  }
#ifndef MASONRY
  if (glass) {
    lit = Obsidian(own, world, plane, view, toward, min(shade, dimmed),
                   max(length(across), length(along))) +
          own * FlatGlow(lamped);
  }
#endif
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying = exp(-max(world.y, 0.0) * 1.1 / hazeHeight) *
                (1.0 + 1.5 * spot.a * exp(-over / 1.5));
  float hazy = min(haze * lying, 0.9) * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  float sunward = pow(max(dot(-view, toward), 0.0), 8.0);
  // Thick mist hides the lamps' light in it as well.
  vec3 misted =
      fogColor + sunlight * 0.35 * sunward + near * 0.35 * (1.0 - fog);
  fog = FlatFog(fog, world.y, depth);
  vec3 shown = Wired(mix(lit, misted, fog), own, corner, Behind(world.xz), fog);
#ifdef MASONRY
  pixel = vec4(shown, 1.0);
  return;
#endif
#ifdef INSTANCED
  if (struck > 0.0) {
    // One flat color, since a light would leave dark cloth dark.
    shown = mix(shown, struck > kPales ? kBlow : kHurts,
                0.85 * smoothstep(0.0, kPales, struck));
  }
#endif
  if (ragged > 0.0) {
    float worn = 0.6 * Noise3(vec3(world.xz * 2.3, 0.0)) +
                 0.4 * Noise3(vec3(world.xz * 8.5, 5.0));
    pixel = vec4(shown, colDiffuse.a * color.a *
                            smoothstep(0.0, 0.5, 1.5 * color.a + worn - 0.58));
    return;
  }
  // Ground is lit as if it were round, and lines along the triangles would
  // show what it's made of.
  float mark = sheer || soil || slope || boulder ? kOutlineMark : StyledMark(kind);
  pixel = vec4(shown,
               colDiffuse.a * mark *
                   (wood || bark || leaves || lamp || bulb || star || creeper ||
                            sheer || glass || slope || soil || boulder
                        ? 1.0
                        : color.a));
  if (underwater > 0.0) {
    // No lines past where the water hides what they're round.
    pixel.a = mix(pixel.a, min(pixel.a, kGrassMark),
                  smoothstep(0.35, 0.75, fog));
  }
#ifdef PARTING
  if (trunkLeft < 1.0) {
    vec3 ink = 0.34 * shown;
    ink = Printed() ? mix(ink, styleInks[kKey], 0.8) : ink;
    shown = mix(shown, ink, 0.9 * LayerEdge(gl_FragCoord.xyz));
    pixel = vec4(shown, trunkLeft * smoothstep(woodGives.x, woodGives.y,
                                               distance(world, lens)));
    return;
  }
  // No lines round the dots, as none are drawn round blades.
  pixel.a = whole < 1.0 ? kGrassMark : pixel.a;
#endif
}
