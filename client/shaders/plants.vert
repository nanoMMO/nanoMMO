#version 330
// Stands a plant in its place, sways it in the wind and lights it.

// The last is 1 for the color that the plant drew, plus 2 for one that glows,
// plus 4 for a leaf of a bush.
in vec4 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
// The place on a log, for bark.glsl.
in vec2 vertexTexCoord;
// Where it stands and its scale.
layout(location = 10) in vec4 place;
// Its yaw, its dice and its color.
layout(location = 11) in vec3 own;
// How the ground rises east and south, and the way feet push it.
layout(location = 12) in vec4 lay;
uniform mat4 mvp;
uniform vec3 eye;
uniform float clock;
// Its usual height, whether it bends, and its glow.
uniform vec3 nature;

// These are as in world.frag.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowDepth;
uniform float shadowStrength;
uniform vec3 shadowSun;
uniform vec3 sun;
uniform vec3 lightFrom;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
uniform float haze;
uniform float hazeHeight;
uniform sampler2D cloudMap;
uniform vec3 cloudPlace;
uniform vec2 slant;
uniform float cloudShade;
uniform float islandsFrom;
uniform highp sampler2D groundMap;
uniform float landHalf;
uniform vec2 landMiddle;
uniform vec3 seaGlow;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float wetness;
// As in world.frag.
uniform vec4 snowed;

out vec3 shown;
// These are for wires.glsl.
out vec3 ink;
out vec3 which;
out vec2 where;
out float fogged;
// These are for style.glsl, as grass.vert has them. A plant is a separate mass.
out vec4 mass;
out float lightly;
out vec3 lamped;
out vec3 rise;
// How high over the sea it is and how far from the camera, in meters.
out vec2 placed;
out vec2 grain;

#include "gusts.glsl"
#include "lamps.glsl"

vec3 Unpacked(float color) {
  return vec3(floor(color / 65536.0), mod(floor(color / 256.0), 256.0),
              mod(color, 256.0)) / 255.0;
}

float Shadow(vec3 at) {
  if (shadowStrength <= 0.0) {
    return 1.0;
  }
  vec4 seen = lightSpace * vec4(at + 0.06 * shadowSun, 1.0);
  vec3 map = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(map.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.88, 1.0, max(edge.x, edge.y));
  if (fade <= 0.0 || map.z >= 1.0) {
    return 1.0;
  }
  float lit = textureLod(shadowMap, vec3(map.xy, map.z - 0.03 / shadowDepth),
                         0.0);
  return mix(1.0, lit, shadowStrength * fade);
}

void main() {
  rise = vec3(1.0);
  float s = sin(own.x);
  float c = cos(own.x);
  vec3 stood = vertexPosition.xyz;
  vec3 local = vec3(c * stood.x - s * stood.z, stood.y,
                    s * stood.x + c * stood.z) * place.w;
  vec3 facing = vec3(c * vertexNormal.x - s * vertexNormal.z, vertexNormal.y,
                     s * vertexNormal.x + c * vertexNormal.z);
  float up = clamp(stood.y / nature.x, 0.0, 1.2);

  // Shadows are looked up here, since a swaying corner would cross their edges.
  vec3 still = place.xyz + local + vec3(0.0, dot(lay.xy, local.xz), 0.0);
  if (nature.y > 0.0) {
    float gust = Gust(place.xz);
    float flutter = sin(clock * (2.4 + 2.6 * wind.z) + 6.2831853 * own.y +
                        1.7 * local.x + 1.3 * local.z);
    vec2 bend = wind.xy * wind.z * (0.1 + 0.36 * gust) +
                vec2(-wind.y, wind.x) * flutter * (0.02 + 0.07 * wind.z);
    float tall = nature.x * place.w;
    bend += 0.4 * lay.zw;
    local.xz += bend * up * up * tall;
    local.y *= 1.0 - 0.45 * min(dot(bend, bend), 1.0) * up;
  }
  local.y += dot(lay.xy, local.xz);
  vec3 at = place.xyz + local;

  vec3 look = normalize(eye - at);
  int marks = int(vertexPosition.w + 0.5);
  bool tinted = (marks & 1) != 0;
  bool glows = (marks & 2) != 0;
  bool leaf = (marks & 4) != 0;
  // How a leaf stands to the light, as foliage.vert has it.
  vec3 key = normalize(0.6 * lightFrom + 0.35 * look + vec3(0.0, 1.0, 0.0));
  float form = leaf ? dot(facing, key) + 0.2 : 1.0;
  if (leaf) {
    rise = vec3(1.18 * vertexColor.a * (1.0 + 0.12 * smoothstep(0.9, 0.94, form)));
  }
  facing *= dot(facing, look) < 0.0 ? -1.0 : 1.0;
  // Thin leaves take some of the light that falls on the ground round them.
  facing = normalize(mix(facing, vec3(0.0, 1.0, 0.0), 0.35 * nature.y));

  vec3 albedo = vertexColor.rgb * (tinted ? Unpacked(own.z) : vec3(1.0));
  albedo *= 0.92 + 0.16 * fract(own.y * 13.0);
  if (snowed.a > 0.0 && !glows) {
    // On the tips and on what lies flat, and thinner on the blossoms.
    float lies = up + 0.35 * abs(vertexNormal.y) + 0.12 * fract(own.y * 7.0);
    albedo = mix(albedo, snowed.rgb,
                 (tinted ? 0.5 : 0.95) * smoothstep(0.55, 1.15, lies));
  }
  // Darker at its foot, where the light doesn't reach.
  float rooted = glows ? 1.0 : mix(0.68, 1.0, smoothstep(0.0, 0.45, up));

  vec3 toward = normalize(sun);
  float shade = Shadow(still);
  if (cloudShade > 0.0) {
    vec2 below = place.xz - slant * place.y;
    vec2 left = textureLod(
        cloudMap, (below - cloudPlace.xy) * cloudPlace.z + 0.5, 0.0).rg;
    shade *= place.y < islandsFrom ? left.r * left.g : left.r;
  }
  float wrapped = clamp((dot(facing, lightFrom) + 0.15) / 1.15, 0.0, 1.0);
  float skyward = facing.y * 0.5 + 0.5;
  vec4 soil = landHalf > 0.0
                  ? textureLod(groundMap,
                               (place.xz - landMiddle) / (2.0 * landHalf) + 0.5,
                               0.0)
                  : vec4(0.0);
  vec3 light = (ambient * mix(groundTint, skyTint, skyward) +
                bounce * (1.0 - skyward)) * (1.0 - 0.25 * soil.r) +
               sunlight * wrapped * shade +
               seaGlow * exp(-max(at.y, 0.0) / 1.2);
  vec3 near = Nearby(at, facing);
  vec3 lit = rooted * (albedo * light +
                       near * mix(albedo,
                                  vec3(dot(albedo, vec3(0.3, 0.59, 0.11))),
                                  0.35));
  lamped = near + seaGlow * exp(-max(at.y, 0.0) / 1.2);
  // The sun shines through a leaf that stands between it and the eye.
  float through = pow(max(dot(-look, toward), 0.0), 3.0);
  lit += albedo * sunlight * shade * nature.y * up * (0.08 + 0.5 * through);
  lit *= 1.0 - 0.22 * wetness;
  if (glows) {
    lit += albedo * nature.z *
           (0.88 + 0.12 * sin(clock * 1.9 + 6.2831853 * own.y));
  }

  gl_Position = mvp * vec4(at, 1.0);
  float depth = gl_Position.w;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying =
      exp(-max(at.y, 0.0) * 1.1 / hazeHeight) * (1.0 + 1.5 * soil.a);
  float hazy = min(haze * lying, 0.9) * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  vec3 misted =
      fogColor + sunlight * 0.35 * pow(max(dot(-look, toward), 0.0), 8.0) +
      near * 0.35 * (1.0 - fog);
  shown = mix(lit, misted, fog);
  ink = albedo;
  grain = vertexTexCoord;
  int nth = gl_VertexID % 3;
  which = vec3(nth == 0, nth == 1, nth == 2);
  where = at.xz;
  fogged = fog;
  placed = vec2(at.y, depth);
  // What glows keeps the color it has, and the rest is one mass.
  mass = vec4(albedo * (1.0 - 0.22 * wetness), glows ? -1.0 : 2.0);
  // Without the facing for leaves, which turn to the eye and would change tone.
  lightly = shade * smoothstep(-0.02, 0.02, form) *
            (nature.y > 0.0
                         ? 1.0
                         : smoothstep(-0.35, 0.05, dot(facing, toward)));
}
