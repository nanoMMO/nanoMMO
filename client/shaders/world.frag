#version 330
// The light is worked out for each pixel, from the normal the vertex shaders
// hand on, so that it follows the surface. Less of the sun's
// light gets through where a cloud is between the pixel and the sun, and
// none of it where a hill, a tree, a stone or a figure near the camera is,
// which the shadow map says.

in vec3 normal;
in vec4 color;
in float depth;
in vec3 world;
in vec3 local;
in vec3 extent;
uniform vec4 colDiffuse;
// Cut stone, from none to all of it.
uniform float stone;
uniform sampler2D texture0;
uniform float tile;
uniform float dissolve;
uniform vec3 ember;
// The middle of each ball the clouds are made of, x and z, its height, and
// how wide it is, or 0 for none.
uniform vec4 clouds[64];
uniform float cloudShade;
// The sun's shadow map, the depths of what's nearest the sun across a square
// around the camera, and from the world to the map. In metres, how wide one
// of its texels is and how deep it goes along the sun's light, and how much
// of the sun's light its shadows take away, from none to all of it. The GPU
// compares a depth with the four texels round a point and blends the
// answers. Its depths need more than the low precision a phone gives a
// texture by default.
uniform highp sampler2DShadow shadowMap;
uniform mat4 lightSpace;
uniform float shadowTexel;
uniform float shadowDepth;
uniform float shadowStrength;
// While the world's drawn from the sun into the shadow map, where the depth
// is what counts and the colour is left out.
uniform float casting;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
// What the ambient takes from the sky above and the ground below, by which
// way a face turns, and the sunlight the ground bounces up.
uniform vec3 skyTint;
uniform vec3 groundTint;
uniform vec3 bounce;
// The light along the edges of what's rimmed: figures, monsters and trees.
uniform vec3 rim;
uniform float rimmed;
// The haze in hollows, and how high over the sea it thins out to a third.
uniform float haze;
uniform float hazeHeight;
// The point lights nearest the camera, where each is and how far it reaches,
// and its colour, and the light a glowing sea casts on what's low beside it.
uniform vec4 lights[8];
uniform vec3 lightColors[8];
uniform int lightCount;
uniform vec3 seaGlow;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
// How far the windows of the town's buildings are lit from inside, from none
// by day to all of them at night.
uniform float lamplight;
// After rain: from dry to soaked.
uniform float wetness;
uniform vec3 eye;
out vec4 pixel;

// In metres, how far round a pixel the shadow map is read, about half the
// width of a shadow's soft edge, and in how many places, fewer on a phone or
// in a browser, where the map's texels are wider. Then the golden angle, by
// which each read turns from the one before, spreading them over a disc.
const float kSoftness = 0.08;
#ifdef GL_ES
const int kReads = 8;
#else
const int kReads = 16;
#endif
const mat2 kGolden = mat2(-0.737369, 0.675490, -0.675490, -0.737369);

float Clouded() {
  vec3 toward = normalize(sun);
  float shade = 1.0;
  for (int i = 0; i < 64; ++i) {
    vec4 cloud = clouds[i];
    if (cloud.w <= 0.0) {
      continue;
    }
    // Where the line from here to the sun passes the ball's height.
    vec2 up = world.xz + toward.xz / max(toward.y, 0.2) * (cloud.z - world.y);
    float far = smoothstep(0.3 * cloud.w, 1.1 * cloud.w, length(up - cloud.xy));
    shade *= 1.0 - cloudShade * (1.0 - far);
  }
  return max(shade, 1.0 - cloudShade);
}

// How much of the sun reaches the pixel past what the shadow map holds, from
// 0, hidden, to 1, lit. The reads lie on a disc in a spiral, turned by a
// different angle at each pixel, and each is compared with the depth the
// pixel's surface has there, from how its depth changes from one pixel to
// the next, so that a surface doesn't cast stripes of shadow on its own
// face. That spreads a shadow's edge into a smooth fall a few centimetres
// wide. A face that turns almost edge on to the sun leaves its shade to the
// smooth light of its normal, as the map holds the face's own flat
// triangle. Out towards the map's edge, the shadows fade.
float Blocked(vec3 face, float towards, vec3 across, vec3 along) {
  float edge_on = smoothstep(0.05, 0.25, dot(face, normalize(sun)));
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
  // How far the surface's depth changes across the map, up to a slope of 20
  // to 1, and the bias that keeps it off itself between texels.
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

// The clouds' shadows and the shadow map's, together.
float Hash3(vec3 p) {
  return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
}

// Value noise, smooth between whole numbers.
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

// How light a box of cut stone is here, darker along its edges and between
// the courses of blocks up a tall side, with a grain.
float Stone(vec3 facing) {
  vec3 at = local * extent;
  vec3 axis = abs(facing);
  // In metres, to the box's sides, of which the face this pixel is on is the
  // nearest, so its edges are the next nearest, however the box is turned.
  vec3 from = 0.5 * extent - abs(at);
  float edge = from.x + from.y + from.z - min(from.x, min(from.y, from.z)) -
               max(from.x, max(from.y, from.z));
  // At least a pixel and a half wide, however far off or steeply seen, so
  // that an edge stays a crisp line where five centimetres is less than a
  // pixel.
  float edge_width = max(0.05, 1.5 * fwidth(edge));
  float shade = mix(0.55, 1.0, smoothstep(0.0, edge_width, edge));
  if (axis.y < 0.5 && extent.y > 1.2) {
    float course = abs(fract(at.y / 0.5 + 0.5) - 0.5) * 0.5;
    float course_width = max(0.02, 1.5 * fwidth(course));
    shade *= mix(0.7, 1.0, smoothstep(0.0, course_width, course));
  }
  // The fine grain only where a pixel is small enough to show it, and the
  // coarse grain stronger in its place where it isn't, as it would only
  // flicker.
  float fine = 1.0 - smoothstep(0.03, 0.09, length(fwidth(world)));
  float grain = mix(Noise3(world * 3.0),
                    0.6 * Noise3(world * 3.0) + 0.4 * Noise3(world * 11.0),
                    fine);
  return shade * (0.84 + 0.3 * grain);
}

// The light of fires and glows near the pixel, fading out to their reach,
// and wrapping a little round the side turned away.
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
  return Clouded() * Blocked(face, towards, across, along);
}

void main() {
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
    pixel = vec4(1.0);
    return;
  }
  vec3 facing = normalize(normal);
  vec3 toward = normalize(sun);
  float towards = dot(facing, toward);
  // From one pixel to the next, before a branch, where they'd be unknown.
  vec3 across = dFdx(world);
  vec3 along = dFdy(world);
  // The triangle's own way, which the shadow map holds, where the normal
  // the vertices hand on is smoothed with their neighbours'.
  vec3 crossed = cross(across, along);
  vec3 face = dot(crossed, crossed) > 1e-20 ? normalize(crossed) : facing;
  face = dot(face, facing) < 0.0 ? -face : face;
  float shade = Shadowed(face, towards, across, along);
  // Smooth, the sun's light wraps a little past the side turned to it, which
  // softens where light turns to shade.
  float wrapped = clamp((towards + 0.15) / 1.15, 0.0, 1.0);
  float sunlit = wrapped * shade;
  float up = facing.y * 0.5 + 0.5;
  vec3 fill = ambient * mix(groundTint, skyTint, up) + bounce * (1.0 - up);
  vec3 light = fill + sunlight * sunlit + emission + Nearby(facing);
  vec3 lit = colDiffuse.rgb * color.rgb * light;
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
  // Wood, which its alpha marks, has a grain along it, in streaks.
  bool wood = abs(color.a * 255.0 - 254.0) < 0.5;
  bool leaves = abs(color.a * 255.0 - 252.0) < 0.5;
  if (wood) {
    float streak = Noise3(vec3(world.x * 18.0, world.y * 0.9, world.z * 18.0));
    float fine = Noise3(vec3(world.x * 60.0, world.y * 3.0, world.z * 60.0));
    lit *= 0.72 + 0.38 * streak + 0.12 * fine;
  }
  // Bark, which its alpha marks too, drawn as a cartoon's is, in three flat
  // tones with crisp edges between them: dark furrows that wander up the
  // trunk, the bark, and light along the tops of the ridges, with patches of
  // moss, more of them on its north side.
  bool bark = abs(color.a * 255.0 - 253.0) < 0.5;
  if (bark) {
    vec3 warp = vec3(Noise3(world * vec3(1.7, 0.45, 1.7)),
                     0.0,
                     Noise3(world * vec3(1.7, 0.45, 1.7) + 7.3)) - 0.5;
    vec3 at = world + 0.12 * warp;
    float grain = Noise3(vec3(at.x * 13.0, at.y * 0.45, at.z * 13.0));
    // From the middle of a furrow, where the grain crosses a half, out.
    float across = abs(grain - 0.5) * 2.0;
    float soft = max(1.2 * fwidth(across), 0.03);
    float furrow = 1.0 - smoothstep(0.09 - soft, 0.09 + soft, across);
    float crest = smoothstep(0.5 - soft, 0.5 + soft, across);
    vec3 tone = mix(color.rgb, color.rgb * vec3(0.42, 0.34, 0.4), furrow);
    tone = mix(tone, color.rgb * vec3(1.28, 1.16, 0.98), 0.7 * crest);
    float patchy = Noise3(world * vec3(2.2, 1.2, 2.2) + 3.1);
    float north = smoothstep(-0.2, 0.6, -facing.z);
    float moss = smoothstep(0.78, 0.81, patchy + 0.3 * north);
    tone = mix(tone, vec3(0.34, 0.45, 0.2), 0.75 * moss * (1.0 - furrow * 0.5));
    lit = colDiffuse.rgb * tone * light;
  }
  // A window, which its alpha marks, glows warm from a lamp inside as night
  // falls.
  bool lamp = abs(color.a * 255.0 - 251.0) < 0.5;
  if (lamp) {
    lit = mix(lit, vec3(1.0, 0.66, 0.3) * 1.6, lamplight);
  }
  lit += ember * 4.0 * burning;
  vec3 view = normalize(eye - world);
  bool bark_or_leaves = bark || leaves;
  float rimming = max(rimmed, bark_or_leaves ? 1.0 : 0.0);
  if (rimming > 0.0) {
    // Brightest along the edges with the sun behind them, and a soft shine
    // where the sun comes off a figure to the eye.
    float edge = pow(1.0 - max(dot(facing, view), 0.0), 2.0);
    float behind = 0.35 + 0.65 * max(dot(-view, toward), 0.0);
    lit += rim * edge * behind * rimming;
    float gleam = pow(max(dot(facing, normalize(toward + view)), 0.0), 24.0);
    lit += sunlight * gleam * shade * 0.3 * rimmed;
  }
  // Wet, what faces up is darker, and the light shines off it, where it
  // comes back to the eye, out of the shadows.
  float wet = wetness * smoothstep(0.55, 0.9, facing.y);
  vec3 reflected = reflect(-toward, facing);
  float shine = pow(max(dot(reflected, view), 0.0), 60.0);
  lit = lit * (1.0 - 0.38 * wet) + sunlight * shine * shade * 0.45 * wet;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // The haze lies low, gathers with distance, and takes the sun's colour
  // where the eye looks towards it, as the fog does.
  float lying = exp(-max(world.y, 0.0) * 1.1 / hazeHeight);
  float hazy = haze * lying * (1.0 - exp(-depth * 0.035));
  fog = 1.0 - (1.0 - fog) * (1.0 - hazy);
  float sunward = pow(max(dot(-view, toward), 0.0), 8.0);
  vec3 misted = fogColor + sunlight * 0.45 * sunward;
  pixel = vec4(mix(lit, misted, fog),
               colDiffuse.a * (wood || bark_or_leaves || lamp ? 1.0 : color.a));
}
