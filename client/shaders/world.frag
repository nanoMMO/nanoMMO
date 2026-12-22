#version 330

in vec3 normal;
in vec4 color;
in float depth;
in vec3 world;
in vec3 local;
in vec3 extent;
in vec3 corner;
// The lamplight and the shade that a town's own walls leave.
in vec2 still;
uniform vec4 colDiffuse;
// From 0 to 1, for cut stone.
uniform float stone;
uniform sampler2D texture0;
uniform float tile;
uniform float dissolve;
uniform vec3 ember;
// The middle's x and z, the height and the width, or 0 for none.
uniform vec4 clouds[64];
uniform float cloudShade;
// In meters. A phone's default precision is too low for the shadow map.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowTexel;
uniform float shadowDepth;
uniform float shadowStrength;
// The way to the sun the map was cast from, at least 27° up.
uniform vec3 shadowSun;
// Drawing into the shadow map, without the color.
uniform float casting;
// Drawing what the water mirrors, which is what's over it.
uniform float mirrored;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
// The light along the edges of figures, monsters and trees.
uniform vec3 rim;
uniform float rimmed;
// hazeHeight is how far over the sea it thins out to a third.
uniform float haze;
uniform float hazeHeight;
// The nearest point lights' places and reaches, and their colors.
uniform vec4 lights[8];
uniform vec3 lightColors[8];
uniform int lightCount;
uniform vec3 seaGlow;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
// From 0 by day to 1 at night, for the town's windows.
uniform float lamplight;
// In seconds, for bulbs to twinkle by.
uniform float clock;
// From 0, dry, to 1, soaked.
uniform float wetness;
uniform vec3 eye;
out vec4 pixel;

#include "wires.glsl"

// In meters, half a shadow's soft edge. A phone's map has wider texels.
const float kSoftness = 0.08;
// In meters under the still water, for a wave's trough to have its reflection.
const float kDip = 0.12;
#ifdef GL_ES
const int kReads = 8;
#else
const int kReads = 16;
#endif
const vec3 kLantern = vec3(1.9, 1.1, 0.5);
const mat2 kGolden = mat2(-0.737369, 0.675490, -0.675490, -0.737369);

float Clouded() {
  if (cloudShade <= 0.0) {
    return 1.0;
  }
  vec3 toward = normalize(sun);
  float shade = 1.0;
  for (int i = 0; i < 64; ++i) {
    vec4 cloud = clouds[i];
    if (cloud.w <= 0.0) {
      continue;
    }
    // Where the way to the sun passes the ball's height.
    vec2 up = world.xz + toward.xz / max(toward.y, 0.2) * (cloud.z - world.y);
    float far = smoothstep(0.3 * cloud.w, 1.1 * cloud.w, length(up - cloud.xy));
    shade *= 1.0 - cloudShade * (1.0 - far);
  }
  return max(shade, 1.0 - cloudShade);
}

// From 0, hidden, to 1, lit, by reads on a spiral turned at each pixel.
float Blocked(vec3 face, float towards, vec3 across, vec3 along) {
  float edge_on = smoothstep(0.05, 0.25, dot(face, shadowSun));
  if (shadowStrength <= 0.0 || towards <= 0.0 || edge_on <= 0.0) {
    return 1.0;
  }
  vec3 lifted = world + face * shadowTexel;
  vec4 seen = lightSpace * vec4(lifted, 1.0);
  vec3 at = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(at.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.8, 1.0, max(edge.x, edge.y));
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
  for (int i = 0; i < kReads; ++i) {
    vec2 shift = way * (radius * sqrt((float(i) + 0.5) / float(kReads)));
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

vec3 Nearby(vec3 facing) {
  vec3 sum = vec3(0.0);
  for (int i = 0; i < 8; ++i) {
    if (i >= lightCount) {
      break;
    }
    vec3 apart = lights[i].xyz - world;
    float far = length(apart);
    float fall = clamp(1.0 - far / lights[i].w, 0.0, 1.0);
    float turned = dot(facing, apart / max(far, 0.001)) * 0.6 + 0.4;
    sum += lightColors[i] * fall * fall * max(turned, 0.0);
  }
  return sum + seaGlow * exp(-max(world.y, 0.0) / 1.2);
}

float Shadowed(vec3 face, float towards, vec3 across, vec3 along) {
  // The clouds' shadows would double what a reflection costs.
  float clouded = mirrored > 0.0 ? 1.0 : Clouded();
  return clouded * Blocked(face, towards, across, along);
}

#ifdef MASONRY
#include "masonry.glsl"
#endif

void main() {
  if (mirrored > 0.0 && world.y < -kDip) {
    discard;
  }
  float burning = 0.0;
  if (dissolve > 0.0) {
    float grain = 0.6 * Noise3(world * 6.0) + 0.4 * Noise3(world * 19.0);
    float left = grain - (1.2 * dissolve - 0.1);
    if (left < 0.0) {
      discard;
    }
    burning = 1.0 - smoothstep(0.0, 0.06, left);
  }
  if (casting > 0.0) {
#ifdef MASONRY
    LetLightIn();
#endif
    pixel = vec4(1.0);
    return;
  }
  vec3 facing = normalize(gl_FrontFacing ? normal : -normal);
#ifdef MASONRY
  Stonework work = Lay(facing, world, eye, sun);
  facing = work.facing;
#endif
  vec3 toward = normalize(sun);
  float towards = dot(facing, toward);
  // Before a branch, where they'd be unknown.
  vec3 across = dFdx(world);
  vec3 along = dFdy(world);
  // The triangle's own normal, as the shadow map holds it.
  vec3 crossed = cross(across, along);
  vec3 face = dot(crossed, crossed) > 1e-20 ? normalize(crossed) : facing;
  face = dot(face, facing) < 0.0 ? -face : face;
  float shade = Shadowed(face, towards, across, along);
  // Wraps a little past the side turned to the sun, for softer shade.
  float wrapped = clamp((towards + 0.15) / 1.15, 0.0, 1.0);
  float sunlit = wrapped * shade;
  float up = facing.y * 0.5 + 0.5;
  vec3 fill = ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up);
  fill *= 1.0 - 0.62 * still.y;
#ifdef MASONRY
  fill = fill * work.sky + work.torchlight;
  sunlit *= Indoors(work, world, lightSpace, shadowStrength);
#endif
  vec3 light = fill + sunlight * sunlit + emission + Nearby(facing) +
               kLantern * still.x * lamplight;
  vec3 lit = colDiffuse.rgb * color.rgb * light;
#ifdef MASONRY
  lit = work.color * light +
        work.glow * mix(fill + sunlight, vec3(1.0), work.own);
#endif
  if (stone > 0.0 && extent.x > 0.0) {
    lit *= mix(1.0, Stone(facing), stone);
  }
  if (tile > 0.0) {
    vec3 blend = pow(abs(facing), vec3(4.0));
    blend /= blend.x + blend.y + blend.z;
    lit *= texture(texture0, world.zy / tile).rgb * blend.x +
           texture(texture0, world.xz / tile).rgb * blend.y +
           texture(texture0, world.xy / tile).rgb * blend.z;
  }
  // The color's alpha marks wood, leaves, bark, windows, bulbs and stars.
  bool wood = abs(color.a * 255.0 - 254.0) < 0.5;
  bool leaves = abs(color.a * 255.0 - 252.0) < 0.5;
  if (wood) {
    float streak = Noise3(vec3(world.x * 18.0, world.y * 0.9, world.z * 18.0));
    float fine = Noise3(vec3(world.x * 60.0, world.y * 3.0, world.z * 60.0));
    lit *= 0.72 + 0.38 * streak + 0.12 * fine;
  }
  bool bark = abs(color.a * 255.0 - 253.0) < 0.5;
  bool lamp = abs(color.a * 255.0 - 251.0) < 0.5;
  if (lamp) {
    // Some rooms burn low and some bright, by the pane's own color.
    float glow = 0.55 + 1.1 * dot(color.rgb, vec3(0.45, 0.4, 0.15)) / 0.42;
    vec3 flame = mix(vec3(1.0, 0.5, 0.16), vec3(1.0, 0.76, 0.4),
                     clamp(glow - 0.6, 0.0, 1.0));
    lit = mix(lit, flame * 1.25 * clamp(glow, 0.5, 1.5), lamplight);
  }
  // The last bits of a bulb's color set it twinkling out of step.
  bool bulb = abs(color.a * 255.0 - 250.0) < 0.5;
  bool star = abs(color.a * 255.0 - 249.0) < 0.5;
  if (bulb || star) {
    float dice = fract(sin(dot(floor(color.rgb * 255.0 + 0.5),
                               vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    float twinkle = bulb
        ? 0.45 + 0.55 * (0.5 + 0.5 * sin(clock * (1.6 + dice) + dice * 40.0))
        : 1.0;
    lit = color.rgb * (1.1 + 2.4 * lamplight) * twinkle +
          lit * 0.25 * (1.0 - lamplight);
  }
  lit += ember * 4.0 * burning;
  vec3 view = normalize(eye - world);
  bool bark_or_leaves = bark || leaves;
  float rimming = max(rimmed, bark_or_leaves ? 1.0 : 0.0);
  if (rimming > 0.0) {
    float edge = pow(1.0 - max(dot(facing, view), 0.0), 2.0);
    float behind = 0.35 + 0.65 * max(dot(-view, toward), 0.0);
    lit += rim * edge * behind * rimming;
    float gleam = pow(max(dot(facing, normalize(toward + view)), 0.0), 24.0);
    lit += sunlight * gleam * shade * 0.3 * rimmed;
  }
  float wet = wetness * smoothstep(0.55, 0.9, facing.y);
#ifdef MASONRY
  wet *= work.outdoors;
  lit += sunlight * shade * work.gloss *
         pow(max(dot(reflect(-toward, facing), view), 0.0), 40.0);
#endif
  vec3 reflected = reflect(-toward, facing);
  float shine = pow(max(dot(reflected, view), 0.0), 60.0);
  lit = lit * (1.0 - 0.38 * wet) + sunlight * shine * shade * 0.45 * wet;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  float lying = exp(-max(world.y, 0.0) * 1.1 / hazeHeight);
  float hazy = haze * lying * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  float sunward = pow(max(dot(-view, toward), 0.0), 8.0);
  vec3 misted = fogColor + sunlight * 0.45 * sunward;
  vec3 own = colDiffuse.rgb * color.rgb;
#ifdef MASONRY
  own = work.color;
#endif
  vec3 shown = Wired(mix(lit, misted, fog), own, corner, Behind(world.xz), fog);
#ifdef MASONRY
  pixel = vec4(shown, 1.0);
  return;
#endif
  pixel = vec4(shown,
               colDiffuse.a * (wood || bark_or_leaves || lamp || bulb || star
                                  ? 1.0
                                  : color.a));
}
