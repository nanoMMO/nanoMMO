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
// The lamplight and the shade that a town's own walls leave.
in vec2 still;
#ifdef INSTANCED
// From instanced.vert, for each mesh.
flat in vec4 colDiffuse;
flat in vec4 traits;
flat in vec4 washed;
in vec3 rest;
#define emission traits.x
#define dissolve traits.y
#define rimmed traits.z
#define stone traits.w
#else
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
// What the clouds leave of the sun, by where its light would meet the sea, and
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
// Where its light comes from, which is higher than a low sun, for the ground.
uniform vec3 lightFrom;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
// The light along the edges of figures, monsters and trees.
uniform vec3 rim;
// hazeHeight is how far over the sea it thins out to a third.
uniform float haze;
uniform float hazeHeight;
// The light of fires and the like from above, and where it comes from, weighed
// by how bright it is. The last of glowPlace is 0 without any.
uniform highp sampler2D glowColor;
uniform highp sampler2D glowFrom;
uniform vec3 glowPlace;
// How covered the ground is, how soon it has puddles, its height and how deep
// in a hollow it is. landHalf is 0 without a land.
uniform highp sampler2D groundMap;
uniform float landHalf;
uniform vec3 seaGlow;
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
// 1 for a camera under water.
uniform float underwater;
uniform vec3 eye;
out vec4 pixel;

#include "light_net.glsl"
#include "wires.glsl"
#define STYLE_CASTS
#include "style.glsl"

// In meters, half a shadow's soft edge. A phone's map has wider texels.
const float kSoftness = 0.08;
#ifdef GL_ES
const int kReads = 8;
#else
const int kReads = 16;
#endif
const vec3 kLantern = vec3(1.9, 1.1, 0.5);
// What water leaves of the color of hair and cloth, and what lava leaves.
const vec3 kDamp = vec3(0.6, 0.64, 0.74);
const vec3 kCoal = vec3(0.1, 0.07, 0.09);
const vec3 kCoals = vec3(1.2, 0.42, 0.08);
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

// From 0, hidden, to 1, lit, by reads on a spiral turned at each pixel, of a
// place `lift` meters off the surface.
float Blocked(vec3 face, float lift, float towards, vec3 across, vec3 along) {
  float edge_on = smoothstep(0.05, 0.25, dot(face, shadowSun));
  if (shadowStrength <= 0.0 || towards <= 0.0 || edge_on <= 0.0) {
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
    return mix(1.0, 0.25 * lit, shadowStrength * fade * edge_on);
  }
  for (int i = 4; i < kReads; ++i) {
    vec2 shift = way * (radius * sqrt((float(i) - 3.5) / float(kReads - 4)));
    lit += texture(shadowMap,
                   vec3(at.xy + shift, at.z - bias + dot(slope, shift)));
    way = kGolden * way;
  }
  return mix(1.0, lit / float(kReads), shadowStrength * fade * edge_on);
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
  float soft = style == kOwn ? 0.03 : 0.01;
  return 1.0 - smoothstep(reach - soft, reach + soft, over);
}
#endif

// Darker along its edges and between the courses of blocks, with a grain.
float Stone(vec3 facing) {
  vec3 at = local * extent;
  vec3 axis = abs(facing);
  // The pixel's own face is the nearest, which makes its edges the next.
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

vec3 Nearby(vec3 facing) {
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
  return sum + Glowing(world.xz, rimmed) * max(turned, 0.0) * exp(-off * off / 14.0);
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

// What the waves leave of the sun under them, by where its light comes through.
vec3 OnBed(float level) {
  float down = max(-world.y, 0.0);
  float line = LightNet(1.3 * (world.xz - slant * world.y), clock);
  // It breaks off along its way, more so in deep water.
  float share = 0.6 - 0.16 * down +
                0.5 * sin(1.1 * world.x + 1.9 * sin(0.8 * world.z));
  float wide = 0.1 * clamp(share, 0.0, 1.0);
  float net = 1.0 - smoothstep(0.3 * wide, 1.7 * wide + fwidth(line), line);
  return underwater * net * smoothstep(0.0, 0.25, share) *
         smoothstep(0.2, 0.7, level) * exp(-0.15 * down) *
         (1.0 - smoothstep(3.5, 13.0, distance(eye, world))) *
         vec3(0.4, 0.46, 0.4);
}

float Shadowed(vec3 face, float lift, float towards, vec3 across, vec3 along) {
  return (underwater > 0.0 ? 0.4 : 1.0) * Clouded() *
         Blocked(face, lift, towards, across, along);
}

#ifdef MASONRY
#include "masonry.glsl"
#endif
#ifdef PARTING
#include "parting.glsl"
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
#endif
#ifndef MASONRY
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
  float whole = Left(world, color);
  if (trunkLeft < 1.0 ? Covered(gl_FragCoord.xyz) : Parted(whole)) {
    discard;
  }
#endif
#ifdef BARK
  barkGrain = grain;
  barkPixel = vec3(fwidth(grain), sqrt(min(dot(across, across),
                                           dot(along, along))));
#endif
  // The triangle's own normal, as the shadow map holds it.
  vec3 crossed = cross(across, along);
  vec3 face = dot(crossed, crossed) > 1e-20 ? normalize(crossed) : facing;
#ifdef MASONRY
  face = dot(face, facing) < 0.0 ? -face : face;
#else
  face = dot(face, outward) < 0.0 ? -face : face;
#endif
  bool creeper = ragged <= 0.0 && abs(color.a * 255.0 - 248.0) < 0.5;
  // The leaves on a wall leave no shadows on one another, and those that turn
  // from the sun are in the shade, as Blocked() leaves that to the light.
  float shade = creeper ? Shadowed(facing, 0.2, towards, across, along) *
                              smoothstep(0.0, 0.2, dot(facing, shadowSun))
                        : Shadowed(face, shadowTexel, towards, across, along);
#ifndef MASONRY
  // Though lit as the ground is, it's in its shade on the side away from the
  // sun.
  if (grown > 0.0) {
    shade *= 1.0 - grown * shadowStrength *
                       (1.0 - smoothstep(0.05, 0.25, dot(face, shadowSun)));
  }
#endif

  // The color's alpha marks wood, leaves, bark, windows, bulbs and stars.
  bool wood = abs(color.a * 255.0 - 254.0) < 0.5;
  bool bark = abs(color.a * 255.0 - 253.0) < 0.5;
  bool leaves = abs(color.a * 255.0 - 252.0) < 0.5;
  bool lamp = abs(color.a * 255.0 - 251.0) < 0.5;
  bool bulb = abs(color.a * 255.0 - 250.0) < 0.5;
  bool star = abs(color.a * 255.0 - 249.0) < 0.5;
  // On a figure, from 192 to 247, the share of the light that paper lets
  // through to its side in the shade.
  bool sheer = rimmed > 0.5 && color.a > 191.5 / 255.0 &&
               color.a < 247.5 / 255.0;
  float through = sheer ? (color.a * 255.0 - 192.0) / 55.0 : 0.0;
  vec3 base = colDiffuse.rgb * color.rgb;
#ifdef MASONRY
  vec3 mass = base;
#else
  vec3 mass = colDiffuse.rgb * massed.rgb;
#ifdef BARK
  if (bark && barkGrain.x > 0.5) {
    vec2 grown_on = BarkGrowth(world, facing);
    base = mix(base, kBarkMoss, grown_on.x);
    mass = mix(mass, kBarkMoss, rooted ? 0.0 : grown_on.x);
    base = mix(base, kLichen, grown_on.y);
    mass = mix(mass, kLichen, rooted ? 0.0 : grown_on.y);
    barkHere = BarkAt(1.0 - smoothstep(-0.3, 0.6, towards),
                      style == kFlat && Printed() ? 1.0 : 0.0);
    if (style == kOwn) {
      base *= (1.0 + 0.13 * barkHere.tone) * (1.0 - 0.5 * barkHere.cut) *
              (1.0 + 0.16 * barkHere.edge);
    }
  }
#endif
  if (rooted) {
    base = mix(base, mass, grown);
    mass = base;
  }
#endif
  float coals = 0.0;
#ifdef INSTANCED
  if (washed.x > 0.0) {
    float line = washed.y + 0.02 * sin(11.0 * world.x + 7.0 * world.z);
    float soaked = washed.x * (1.0 - smoothstep(-0.02, 0.02, world.y - line));
    vec3 damp = mix(vec3(1.0), kDamp, soaked);
    base *= damp;
    mass *= damp;
  }
  if (washed.z > 0.0) {
    // Patches that shrink as it wears off, with edges that glow at first.
    float burnt = 0.9 * washed.z - StyleNoise(vec3(7.0, 4.0, 7.0) * rest);
    float coal = 0.9 * smoothstep(0.0, 0.03, burnt);
    base = mix(base, kCoal, coal);
    mass = mix(mass, kCoal, coal);
    coals = (1.0 - smoothstep(0.015, 0.035, abs(burnt))) *
            smoothstep(0.55, 0.9, washed.z);
  }
#endif
  if (stone > 0.0 && extent.x > 0.0) {
    float cut = mix(1.0, Stone(facing), stone);
    base *= cut;
    mass *= cut;
  }
  if (tile > 0.0) {
    vec3 blend = pow(abs(facing), vec3(4.0));
    blend /= blend.x + blend.y + blend.z;
    vec3 tiled = texture(texture0, world.zy / tile).rgb * blend.x +
                 texture(texture0, world.xz / tile).rgb * blend.y +
                 texture(texture0, world.xy / tile).rgb * blend.z;
    base *= tiled;
    mass *= tiled;
  }
  if (wood) {
    float streak = Noise3(vec3(world.x * 18.0, world.y * 0.9, world.z * 18.0));
    float fine = Noise3(vec3(world.x * 60.0, world.y * 3.0, world.z * 60.0));
    base *= 0.72 + 0.38 * streak + 0.12 * fine;
  }

  // Less of the sky's light under trees and at the foot of what stands up.
  float level = smoothstep(0.5, 0.9, facing.y);
  vec4 spot = vec4(0.0, 0.0, -1000.0, 0.0);
  float over = 1000.0;
  if (landHalf > 0.0) {
    spot = texture(groundMap, world.xz / (2.0 * landHalf) + 0.5);
    over = max(world.y - spot.b, 0.0);
  }
  float open =
      1.0 - mix(0.15, 0.25, level) * spot.r * (1.0 - smoothstep(1.0, 4.5, over));
  open *= 1.0 - 0.3 * exp(-over * 2.0) * (1.0 - level);

  // Wraps a little past the side turned to the sun, for softer shade.
  float wrapped = clamp((towards + 0.15) / 1.15, 0.0, 1.0);
  float sunlit = wrapped * shade;
  float up = facing.y * 0.5 + 0.5;
  vec3 fill = ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up);
  fill *= 1.0 - 0.62 * still.y;
#ifdef MASONRY
  // Its corners have what reaches them of the sky and the torches.
  fill = fill * work.sky + work.torchlight;
  open = 1.0;
  base = work.color;
  sunlit *= Indoors(work, face, world, lightSpace, shadowStrength);
#endif
  // Eyes used to a lamp see little of the moon beside it.
  float lamps = still.x * lamplight;
  float moon = 1.0 - 0.75 * min(1.5 * lamps, 1.0);
  vec3 lit = base * (fill * open + sunlight * sunlit * moon + emission +
                     kLantern * lamps);
#ifdef MASONRY
  lit += work.glow * mix(fill + sunlight, vec3(1.0), work.own);
#endif
  // A fire shows its own color on land that has none of it, as grass has no red,
  // while a figure keeps its own.
  vec3 near = Nearby(facing);
  lit += near * mix(base, vec3(dot(base, vec3(0.3, 0.59, 0.11))),
                    mix(0.6, 0.1, rimmed));
  // What the fires, the lamps and the surface's glow add, for a look's pools.
  vec3 lamped = emission + kLantern * lamps + near;
  vec3 unlit = lit;
  if (lamp) {
    // Some rooms burn low and some bright, by the pane's own color.
    float glow = 0.55 + 1.1 * dot(color.rgb, vec3(0.45, 0.4, 0.15)) / 0.42;
    vec3 flame = mix(vec3(1.0, 0.5, 0.16), vec3(1.0, 0.76, 0.4),
                     clamp(glow - 0.6, 0.0, 1.0));
    lit = mix(lit, flame * 1.25 * clamp(glow, 0.5, 1.5), lamplight);
  }
  // The last bits of a bulb's color set it twinkling out of step.
  if (bulb || star) {
    float dice = fract(sin(dot(floor(color.rgb * 255.0 + 0.5),
                               vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    float twinkle = bulb
        ? 0.45 + 0.55 * (0.5 + 0.5 * sin(clock * (1.6 + dice) + dice * 40.0))
        : 1.0;
    lit = color.rgb * (1.1 + 2.4 * lamplight) * twinkle +
          lit * 0.25 * (1.0 - lamplight);
  }
  lit += ember * 4.0 * burning + kCoals * coals;
  // What a window, a bulb, a star or an ember shines with.
  vec3 aglow = max(lit - unlit, 0.0);
  vec3 view = normalize(eye - world);
  bool bark_or_leaves = bark || leaves;
  float rimming = max(rimmed, bark_or_leaves ? 1.0 : 0.0);
#ifndef MASONRY
  rimming *= 1.0 - grown;
#endif
  if (rimming > 0.0) {
    float edge = pow(1.0 - max(dot(facing, view), 0.0), 2.0);
    float behind = 0.35 + 0.65 * max(dot(-view, toward), 0.0);
    lit += rim * edge * behind * rimming;
    float gleam = pow(max(dot(facing, normalize(toward + view)), 0.0), 24.0);
    lit += sunlight * gleam * shade * 0.3 * rimmed;
  }
  float kind = rimmed > 0.5 ? kFigure
               : leaves   ? kLeaves
               : bark     ? kBark
               : creeper  ? kCreeper
                          : kLand;
#ifndef MASONRY
  kind = grown > 0.5 ? kClimbed : kind;
#endif
  if (style != kOwn) {
    // What a style takes of the light is worked out apart from the game's
    // own, since a term that the two shared would be rounded another way.
    float dimmed = max(1.0 - 1.125 * still.x * lamplight, 0.25);
    float flatness = smoothstep(0.5, 0.92, facing.y);
    float roofed = spot.r * (1.0 - smoothstep(1.0, 4.4, world.y - spot.b));
    float foot = exp(-2.1 * max(world.y - spot.b, 0.0)) * (1.0 - flatness);
    float shut = 1.0 - (1.0 - still.y) *
                           (1.0 - mix(0.15, 0.25, flatness) * roofed) *
                           (1.0 - 0.3 * foot);
#ifdef MASONRY
    lit = Styled(lit, work.color, lamped + work.torchlight,
                 aglow + work.glow * mix(fill + sunlight, vec3(1.0), work.own),
                 world, local, facing,
                 min(min(shade, dimmed),
                     Indoors(work, face, world, lightSpace, shadowStrength)),
                 0.0, 1.0 - work.sky, kind);
#else
    lit = Styled(lit, mass, lamped, aglow, world, local, facing,
                 min(shade, dimmed), rooted ? 0.0 : massed.a - through, shut,
                 kind);
#endif
  }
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
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying = exp(-max(world.y, 0.0) * 1.1 / hazeHeight) *
                (1.0 + 1.5 * spot.a * exp(-over / 1.5));
  float hazy = min(haze * lying, 0.9) * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  float sunward = pow(max(dot(-view, toward), 0.0), 8.0);
  // Thick mist hides the lamps' light in it as well.
  vec3 misted =
      fogColor + sunlight * 0.35 * sunward + near * 0.35 * (1.0 - fog);
  vec3 own = colDiffuse.rgb * color.rgb;
#ifdef MASONRY
  own = work.color;
#endif
  vec3 shown = Wired(mix(lit, misted, fog), own, corner, Behind(world.xz), fog);
  if (style != kOwn) {
    fog = StyledFog(fog, world.y, depth);
    shown = Wired(mix(lit, misted, fog), own, corner, Behind(world.xz), fog);
  }
#ifdef MASONRY
  pixel = vec4(shown, 1.0);
  return;
#endif
  if (ragged > 0.0) {
    float worn = 0.6 * Noise3(vec3(world.xz * 2.3, 0.0)) +
                 0.4 * Noise3(vec3(world.xz * 8.5, 5.0));
    pixel = vec4(shown, colDiffuse.a * color.a *
                            smoothstep(0.0, 0.5, 1.5 * color.a + worn - 0.58));
    return;
  }
  pixel = vec4(shown,
               colDiffuse.a * StyledMark(sheer && !Painted() ? kLeaves : kind) *
                   (wood || bark_or_leaves || lamp || bulb || star || creeper || sheer
                        ? 1.0
                        : color.a));
  if (underwater > 0.0) {
    // No lines past where the water hides what they're round.
    pixel.a = mix(pixel.a, min(pixel.a, StyledGrassMark()),
                  smoothstep(0.35, 0.75, fog));
  }
#ifdef PARTING
  if (trunkLeft < 1.0) {
    if (style == kFlat && styleLined > 0.5) {
      vec3 ink = 0.34 * shown;
      ink = Printed() ? mix(ink, styleInks[kKey], 0.8) : ink;
      shown = mix(shown, ink, 0.9 * LayerEdge(gl_FragCoord.xyz));
    }
    pixel = vec4(shown, trunkLeft * smoothstep(woodGives.x, woodGives.y,
                                               distance(world, lens)));
    return;
  }
  // No lines round the dots, as none are drawn round blades.
  pixel.a = whole < 1.0 ? StyledGrassMark() : pixel.a;
#endif
}
