#version 330
// Places a blade of grass by its number, bends it in the wind and lights it.

// Across the blade and up it, and which corner of its triangles it is.
in vec3 vertexPosition;
uniform mat4 mvp;
uniform vec3 eye;
// What the camera follows, or ahead of it.
uniform vec3 focus;
uniform vec3 right;
// In meters, how wide a pixel is a meter away.
uniform float pixel;
uniform float clock;

// A tile's low corner, its quarter turns and its dice.
uniform vec4 tiles[48];
// In meters, how far a tile is over its place, on an island that moves.
uniform float lifts[48];
uniform int perTile;
uniform bool stalkless;
// The most blades in a tile, the meters to where they thin out and to where
// they end, and how much wider fewer blades are.
uniform vec4 thins;

uniform highp sampler2D pattern;
uniform highp sampler2D ground;
uniform sampler2D meadow;
uniform sampler2D noise;
uniform sampler2D tread;
uniform float halfSize;
// Of the land.
uniform vec2 northwest;
uniform vec2 middle;

// The least height and its spread, of short grass and of tall.
uniform vec4 sizes;
// The width, the lean and the shine.
uniform vec3 blade;
uniform vec3 tips[3];
uniform vec3 heads[3];
// The share, the size and the glow.
uniform vec3 head;

// The way it blows, and from 0 to 1, how hard.
uniform vec3 wind;
uniform vec2 drift;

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
uniform highp sampler2D glowColor;
uniform highp sampler2D glowFrom;
uniform vec3 glowPlace;
uniform highp sampler2D groundMap;
uniform float landHalf;
uniform vec2 landMiddle;
uniform vec3 seaGlow;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float wetness;
// Corrupted ground. The low corner of a map, its squares per meter and the
// growth, 0 for none. Red is the height left and green the growth at which a
// square is cut.
uniform vec4 cutPlaces[2];
uniform sampler2D cutMap0;
uniform sampler2D cutMap1;

out vec3 shown;
// These are for wires.glsl.
out vec3 ink;
out vec3 which;
out vec2 where;
out float fogged;
// For the looks of style.glsl, the ground's color under the blade with how far
// up it the corner is, or -1 on a head, and what's left of the sun there.
out vec4 mass;
out float lightly;
out vec3 lamped;
// How high over the sea it is and how far from the camera, in meters.
out vec2 placed;

const float kTile = 8.0;
const float kCell = 2.0;
const float kTread = 32.0;

vec3 Unpacked(float color) {
  return vec3(floor(color / 65536.0), mod(floor(color / 256.0), 256.0),
              mod(color, 256.0)) / 255.0;
}

float Dice(float seed, float die) {
  return fract(sin(seed * 91.7 + die * 37.3) * 4375.85);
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

vec3 Nearby(vec3 at, vec3 facing) {
  if (glowPlace.z <= 0.0) {
    return vec3(0.0);
  }
  vec2 where = (at.xz - glowPlace.xy) * glowPlace.z + 0.5;
  vec4 from = textureLod(glowFrom, where, 0.0);
  if (from.w < 1e-4) {
    return vec3(0.0);
  }
  vec3 apart = from.xyz / from.w - vec3(0.0, at.y, 0.0);
  float turned = dot(facing, apart / max(length(apart), 0.001)) * 0.6 + 0.4;
  float off = max(abs(apart.y) - 1.5, 0.0);
  vec2 edge = abs(where - 0.5);
  vec4 lamps = textureLod(glowColor, where, 0.0);
  float most = max(lamps.r, max(lamps.g, lamps.b));
  // Without what is for the figures alone.
  vec3 glow = lamps.rgb * (1.0 - clamp(lamps.a / max(most, 1e-4) - 1.0, 0.0, 1.0));
  return glow / (1.0 + 0.4 * max(glow.r, max(glow.g, glow.b))) *
         max(turned, 0.0) *
         exp(-off * off / 14.0) *
         (1.0 - smoothstep(0.44, 0.5, max(edge.x, edge.y)));
}

// Height left of a blade, from 0 to 1.
float Cut(vec4 place, sampler2D map, vec2 at) {
  ivec2 square = ivec2(floor((at - place.xy) * place.z));
  if (place.w <= 0.0 || square.x < 0 || square.y < 0 || square.x > 63 ||
      square.y > 63) {
    return 1.0;
  }
  vec4 cut = texelFetch(map, square, 0);
  return place.w > cut.g ? cut.r : 1.0;
}

void main() {
  shown = vec3(0.0);
  ink = vec3(0.0);
  which = vec3(1.0);
  where = vec2(0.0);
  fogged = 0.0;
  placed = vec2(0.0);
  mass = vec4(0.0);
  lightly = 0.0;
  lamped = vec3(0.0);
  // Past the far side, for a blade that isn't there.
  gl_Position = vec4(0.0, 0.0, 2.0, 1.0);

  int tile = gl_InstanceID / perTile;
  int k = gl_InstanceID - tile * perTile;
  vec4 place = tiles[tile];
  vec4 own = texelFetch(pattern, ivec2(k % 128, k / 128), 0);
  float quarter = place.z;
  vec2 turn = quarter < 0.5   ? vec2(1.0, 0.0)
              : quarter < 1.5 ? vec2(0.0, 1.0)
              : quarter < 2.5 ? vec2(-1.0, 0.0)
                              : vec2(0.0, -1.0);
  vec2 inside = (own.xy - 0.5) * kTile;
  vec2 within = vec2(turn.x * inside.x - turn.y * inside.y,
                     turn.y * inside.x + turn.x * inside.y) + 0.5 * kTile;
  vec2 at = place.xy + within;
  float clump = fract(floor(own.w) / 256.0 + place.w);
  float dice = fract(fract(own.w) + place.w);

  vec2 cells = (at - northwest) / kCell;
  ivec2 cell = ivec2(floor(cells));
  vec2 part = cells - vec2(cell);
  highp vec4 low = texelFetch(ground, cell, 0);
  low.r += lifts[tile];
  float away = distance(vec3(at.x, low.r, at.y), eye);
  float apart = min(away, distance(vec3(at.x, low.r, at.y), focus));

  float room = thins.x * pow(min(1.0, thins.y / apart), 1.7);
  float grown = clamp((room - float(k)) / (0.3 * room), 0.0, 1.0);
  vec4 spot = textureLod(meadow, (at - northwest) / (2.0 * halfSize), 0.0);
  float bar = fract(clump + 0.2 * dice);
  grown *= clamp((spot.r * 1.15 - bar) / 0.15, 0.0, 1.0);
  float far = smoothstep(0.25 * thins.z, 0.95 * thins.z, away);
  grown *= 1.0 - smoothstep(0.65 * thins.z, thins.z, away);
  grown *= smoothstep(0.5, 1.8, away);
  // None in the wood of a trunk, and taller beside it, where no feet come.
  float wood = 2.0 * spot.a;
  grown *= smoothstep(0.12, 0.3, wood);
  float left = 1.0;
  if (cutPlaces[0].w > 0.0) {
    left = Cut(cutPlaces[0], cutMap0, at) * Cut(cutPlaces[1], cutMap1, at);
  }
  if (grown < 0.03 || left < 0.03) {
    return;
  }

  // The ground's own triangle under the blade.
  highp vec4 high = texelFetch(ground, cell + ivec2(1), 0);
  high.r += lifts[tile];
  bool upper = part.x >= part.y;
  highp vec4 side = texelFetch(
      ground, cell + (upper ? ivec2(1, 0) : ivec2(0, 1)), 0);
  side.r += lifts[tile];
  vec3 share = upper ? vec3(1.0 - part.x, part.x - part.y, part.y)
                     : vec3(1.0 - part.y, part.y - part.x, part.x);
  vec3 root = vec3(at.x, dot(share, vec3(low.r, side.r, high.r)), at.y);
  vec2 slope = (upper ? vec2(side.r - low.r, high.r - side.r)
                      : vec2(high.r - side.r, side.r - low.r)) / kCell;
  vec3 flatly = normalize(vec3(-slope.x, 1.0, -slope.y));
  vec2 leaning = share.x * low.gb + share.y * side.gb + share.z * high.gb;
  vec3 smoothly = vec3(
      leaning.x, sqrt(max(1.0 - dot(leaning, leaning), 0.0)), leaning.y);
  vec3 under = normalize(mix(flatly, smoothly, 0.4));
  vec3 earth = share.x * Unpacked(low.a) + share.y * Unpacked(side.a) +
               share.z * Unpacked(high.a);

  // Clump by clump, or the edge of a tall patch would be a slope.
  float tall = smoothstep(
      0.0, 1.0, clamp(1.6 * spot.g - 0.6 * fract(5.0 * clump), 0.0, 1.0));
  float size = Dice(dice, 1.0);
  float height = mix(sizes.x + sizes.y * size, sizes.z + sizes.w * size, tall);
  height *= spot.b * grown * (0.8 + 0.4 * clump) *
            (1.0 + 0.7 * (1.0 - smoothstep(0.3, 1.3, wood))) * left;

  float facing = 6.2831853 * own.z + quarter * 1.5707963;
  vec2 way = vec2(cos(facing), sin(facing));
  vec4 waves = textureLod(noise, (at - drift) / 72.0, 0.0);
  vec4 ruffles = textureLod(noise, (at - 2.0 * drift) / 24.0, 0.0);
  float gust = smoothstep(0.35, 0.95, 0.7 * waves.r + 0.3 * ruffles.g);
  float sway = clock * (2.6 + 3.0 * wind.z) + 6.2831853 * dice +
               dot(at, vec2(0.7, 0.5));
  vec2 bend = way * blade.y * (0.5 + Dice(dice, 2.0));
  float give = wind.z * mix(0.85, 1.1, tall);
  bend += wind.xy * give * (0.16 + 0.8 * gust);
  bend += (vec2(-wind.y, wind.x) * sin(sway) + wind.xy * cos(1.3 * sway)) *
          give * (0.05 + 0.09 * gust);

  vec2 off = abs(at - middle);
  float mapped = 1.0 - smoothstep(11.5, 15.5, max(off.x, off.y));
  vec4 trodden = textureLod(tread, at / kTread, 0.0);
  vec2 push = (trodden.rg * 255.0 - 128.0) / 127.0 * mapped;
  float pushed = min(length(push), 1.0);
  bend = bend * (1.0 - pushed) + push * 0.97;
  // Squared, since a foot bends the grass more than it lowers it.
  height *= 1.0 - 0.7 * trodden.b * trodden.b * mapped;
  float most = length(bend);
  bend *= min(1.0, 0.96 / max(most, 0.001));
  most = min(most, 0.96);

  vec3 tip = height * vec3(bend.x, sqrt(1.0 - most * most) +
                                       dot(bend, slope) * most, bend.y);
  vec3 bow = vec3(0.15 * tip.x, height * mix(0.55, 0.25, most * most),
                  0.15 * tip.z);

  // Heads sit on top of thinner blades.
  bool headed = head.x > 0.0 &&
                Dice(dice, 3.0) < 2.0 * head.x * smoothstep(0.3, 0.8, waves.a);
  float t = vertexPosition.y;
  float across = vertexPosition.x * 0.5 * blade.x * mix(1.0, 1.35, tall) *
                 (0.75 + 0.5 * Dice(dice, 4.0)) * thins.w *
                 pow(max(1.0, apart / thins.y), 0.75);
  // From afar a head stands without its stalk.
  bool crown = headed && (t > 0.45 || stalkless);
  if (headed) {
    float wide = head.y * (1.0 + 0.015 * away);
    float high = min(2.0 * wide / max(height, 0.001), 0.5);
    across = crown ? 0.5 * vertexPosition.x * wide : 0.5 * across;
    t = crown ? 1.0 - 2.0 * high * (1.0 - t) : t > 0.1 ? 1.0 - high : t;
  }

  vec3 broad = vec3(-way.y, 0.0, way.x);
  // Turned a little to the eye, which keeps an edge-on blade from flickering.
  broad += right * (dot(broad, right) < 0.0 ? -0.6 : 0.6);
  broad = normalize(broad);
  vec3 along = 2.0 * (1.0 - t) * bow + 2.0 * t * (tip - bow);
  vec3 point = root + 2.0 * (1.0 - t) * t * bow + t * t * tip;
  float least = 0.6 * pixel * away * sign(vertexPosition.x);
  across = abs(across) < abs(least) ? least : across;
  point += broad * across;

  vec3 look = normalize(eye - point);
  vec3 leaf = normalize(cross(broad, along) + vec3(0.0, 0.0001, 0.0));
  leaf *= dot(leaf, look) < 0.0 ? -1.0 : 1.0;
  leaf = normalize(leaf + broad * vertexPosition.x * 0.4);
  vec3 face = normalize(under + leaf * 0.5 * t * (1.0 - far));

  vec4 patches = textureLod(noise, at / 55.0, 0.0);
  vec3 color = mix(tips[0], tips[1], smoothstep(0.35, 0.75, patches.b));
  color = mix(color, tips[2], smoothstep(0.6, 0.9, patches.a) * 0.8);
  vec3 turf = color;
  color *= 0.9 + 0.1 * clump + 0.1 * dice;
  color = mix(color, earth, max(0.8 * far, 0.22 * (1.0 - tall)));
  float rooted = mix(mix(0.9, 0.62, tall), 1.0, far);
  vec3 albedo = mix(earth * rooted, color, pow(t, mix(1.0, 1.3, tall)));

  vec3 toward = normalize(sun);
  float shade = Shadow(root + vec3(0.0, 0.7 * t * height, 0.0));
  if (cloudShade > 0.0) {
    vec2 below = at - slant * root.y;
    vec2 left = textureLod(
        cloudMap, (below - cloudPlace.xy) * cloudPlace.z + 0.5, 0.0).rg;
    shade *= root.y < islandsFrom ? left.r * left.g : left.r;
  }
  float wrapped = clamp((dot(face, lightFrom) + 0.15) / 1.15, 0.0, 1.0);
  float up = face.y * 0.5 + 0.5;
  vec4 soil = landHalf > 0.0
                  ? textureLod(groundMap,
                               (at - landMiddle) / (2.0 * landHalf) + 0.5, 0.0)
                  : vec4(0.0);
  vec3 light = (ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up)) *
                   (1.0 - 0.25 * soil.r) +
               sunlight * wrapped * shade +
               seaGlow * exp(-max(point.y, 0.0) / 1.2);
  vec3 near = Nearby(point, face);
  vec3 lit = albedo * light +
             near * mix(albedo, vec3(dot(albedo, vec3(0.3, 0.59, 0.11))), 0.6);
  float through = pow(max(dot(-look, toward), 0.0), 3.0);
  lit += color * vec3(1.1, 1.05, 0.7) * sunlight * shade * blade.z * t *
         (0.12 + 0.75 * through) * (1.0 - far);
  lit *= 1.0 + 0.22 * wind.z * (gust - 0.4) * t;
  lit *= 1.0 - 0.14 * wetness;
  lit *= 1.0 - 0.3 * trodden.b * mapped * mix(0.4, 1.0, tall);
  if (crown) {
    lit = heads[int(3.0 * fract(clump * 7.0))] * (light + near + head.z);
  }

  gl_Position = mvp * vec4(point, 1.0);
  float depth = gl_Position.w;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying =
      exp(-max(point.y, 0.0) * 1.1 / hazeHeight) * (1.0 + 1.5 * soil.a);
  float hazy = min(haze * lying, 0.9) * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  vec3 misted =
      fogColor + sunlight * 0.35 * pow(max(dot(-look, toward), 0.0), 8.0) +
      near * 0.35 * (1.0 - fog);
  shown = mix(lit, misted, fog);
  ink = color;
  int nth = int(vertexPosition.z);
  which = vec3(nth == 0, nth == 1, nth == 2);
  where = point.xz;
  fogged = fog;
  placed = vec2(point.y, depth);
  mass = vec4(mix(turf, earth, max(0.8 * far, 0.3)) * 0.9 *
                  (1.0 - 0.38 * wetness),
              crown ? -1.0 : t);
  lightly = shade;
  lamped = near + seaGlow * exp(-max(point.y, 0.0) / 1.2);
}
