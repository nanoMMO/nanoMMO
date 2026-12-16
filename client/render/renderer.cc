#include "client/render/renderer.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "client/render/glsl.h"
#include "client/render/picking.h"
#include "client/render/scene.h"
#include "client/scenery/sky.h"
#include "client/scenery/towers.h"
#include "common/content/text.h"
#include "common/terrain/noise.h"
#include "server/world/duels.h"

namespace nanommo {

namespace {

constexpr const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Where in the model, which is a unit across, and how big it's drawn.
out vec3 local;
out vec3 extent;

void main() {
  normal = mat3(matNormal) * vertexNormal;
  color = vertexColor;
  local = vertexPosition;
  extent = vec3(length(matModel[0].xyz), length(matModel[1].xyz),
                length(matModel[2].xyz));
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
)";

constexpr const char* kSkinnedVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 boneMatrices[128];
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Left at none, as a figure is never cut stone.
out vec3 local;
out vec3 extent;

void main() {
  mat4 skin = boneMatrices[int(vertexBoneIndices.x)] * vertexBoneWeights.x
            + boneMatrices[int(vertexBoneIndices.y)] * vertexBoneWeights.y
            + boneMatrices[int(vertexBoneIndices.z)] * vertexBoneWeights.z
            + boneMatrices[int(vertexBoneIndices.w)] * vertexBoneWeights.w;
  normal = mat3(matNormal) * mat3(skin) * vertexNormal;
  color = vertexColor;
  local = vec3(0.0);
  extent = vec3(0.0);
  world = (matModel * skin * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * skin * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
)";

// The light is worked out for each pixel, from the normal the vertex shaders
// hand on, so that cel shading's bands follow the surface. Less of the sun's
// light gets through where a cloud is between the pixel and the sun, and
// none of it where a hill, a tree, a stone or a figure near the camera is,
// which the shadow map says.
constexpr const char* kFragmentShader = R"(#version 330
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
// of the sun's light its shadows take away, from none to all of it. Its
// depths need more than the low precision a phone gives a texture by
// default.
uniform highp sampler2D shadowMap;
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
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
uniform float bands;
// After rain: from dry to soaked.
uniform float wetness;
uniform vec3 eye;
out vec4 pixel;

// How far apart, in texels, the shadow map's depths are that a pixel is
// compared with. Further apart softens a shadow's edge.
const float kSpread = 0.8;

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
// 0, hidden, to 1, lit. The pixel is looked up a little off its surface, and
// compared a little nearer the sun, more the more its surface leans away
// from the sun, so that a surface doesn't cast stripes of shadow on its own
// face. Sixteen depths around it are compared, each weighted by where
// between them the pixel falls, which is nine lookups blended between their
// neighbours. That softens a shadow's edge over a few texels, and keeps it
// smooth as it moves. Out towards the map's edge, the shadows fade.
float Blocked(vec3 facing, float towards) {
  if (shadowStrength <= 0.0 || towards <= 0.0) {
    return 1.0;
  }
  float leaning = sqrt(max(1.0 - towards * towards, 0.0));
  vec3 lifted = world + facing * (shadowTexel * 1.5 * leaning);
  vec4 seen = lightSpace * vec4(lifted, 1.0);
  vec3 at = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(at.xy - 0.5) * 2.0;
  float fade = 1.0 - smoothstep(0.8, 1.0, max(edge.x, edge.y));
  if (fade <= 0.0 || at.z >= 1.0) {
    return 1.0;
  }
  float slope = min(leaning / towards, 5.0);
  float bias = shadowTexel * (0.5 + 1.5 * kSpread * slope) / shadowDepth;
  float size = float(textureSize(shadowMap, 0).x) / kSpread;
  vec2 texel = at.xy * size - 0.5;
  vec2 corner = floor(texel);
  vec2 part = texel - corner;
  float lit = 0.0;
  for (int y = 0; y < 4; ++y) {
    float down = y == 0 ? 1.0 - part.y : (y == 3 ? part.y : 1.0);
    for (int x = 0; x < 4; ++x) {
      float across = x == 0 ? 1.0 - part.x : (x == 3 ? part.x : 1.0);
      vec2 uv = (corner + vec2(float(x) - 0.5, float(y) - 0.5)) / size;
      float nearest = texture(shadowMap, uv).r;
      lit += across * down * step(at.z - bias, nearest);
    }
  }
  return mix(1.0, lit / 9.0, shadowStrength * fade);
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

float Shadowed(vec3 facing, float towards) {
  return Clouded() * Blocked(facing, towards);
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
  float shade = Shadowed(facing, towards);
  float sunlit = max(towards, 0.0) * shade;
  // Cel shading, like raylib's example: the sun's light in a few flat bands,
  // as a cartoon's colours are, where no bands is smooth.
  if (bands > 0.0) {
    sunlit = min(floor(sunlit * bands), bands - 1.0) / (bands - 1.0);
  }
  vec3 light = ambient + sunlight * sunlit + emission;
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
  lit += ember * 4.0 * burning;
  // Wet, what faces up is darker, and the light shines off it, where it
  // comes back to the eye, out of the shadows.
  float wet = wetness * smoothstep(0.55, 0.9, facing.y);
  vec3 reflected = reflect(-toward, facing);
  float shine = pow(max(dot(reflected, normalize(eye - world)), 0.0), 60.0);
  lit = lit * (1.0 - 0.38 * wet) + sunlight * shine * shade * 0.45 * wet;
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(mix(lit, fogColor, fog),
               colDiffuse.a * (wood || bark ? 1.0 : color.a));
}
)";

// Cel shading's outlines: each vertex pushed out along its normal, in metres,
// so that the model is drawn a little bigger.
constexpr const char* kOutlineVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float thickness;
out float depth;

void main() {
  vec3 normal = normalize(mat3(matNormal) * vertexNormal);
  vec4 at = matModel * vec4(vertexPosition, 1.0)
          + vec4(normal * thickness, 0.0);
  gl_Position = matProjection * matView * at;
  depth = gl_Position.w;
}
)";

// For models with bones, posed like the skinned vertex shader.
constexpr const char* kSkinnedOutlineVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
uniform mat4 matProjection;
uniform mat4 boneMatrices[128];
uniform float thickness;
out float depth;

void main() {
  mat4 skin = boneMatrices[int(vertexBoneIndices.x)] * vertexBoneWeights.x
            + boneMatrices[int(vertexBoneIndices.y)] * vertexBoneWeights.y
            + boneMatrices[int(vertexBoneIndices.z)] * vertexBoneWeights.z
            + boneMatrices[int(vertexBoneIndices.w)] * vertexBoneWeights.w;
  vec3 normal = normalize(mat3(matNormal) * mat3(skin) * vertexNormal);
  vec4 at = matModel * skin * vec4(vertexPosition, 1.0)
          + vec4(normal * thickness, 0.0);
  gl_Position = matProjection * matView * at;
  depth = gl_Position.w;
}
)";

// Nearly black, into the fog like the rest of the world.
constexpr const char* kOutlineFragmentShader = R"(#version 330
in float depth;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(mix(vec3(0.05), fogColor, fog), 1.0);
}
)";

// In metres, so that an outline is thinner the further away it is. A
// figure's arms are about 12 centimetres across, so it's a third of that.
constexpr float kOutlineThickness = 0.04f;

constexpr std::array<float, 3> kPreviewBackground = {0.1f, 0.04f, 0.05f};

// The sun's light in three bands: in shadow, half lit and lit.
constexpr float kBands = 3.0f;

// A shadow reaches out from a figure's middle about as far as its shoulders
// are wide, in metres, and it's black, at about a third of the way to opaque.
// With the sun's shadows on, it's lighter, where the figure touches the
// ground.
constexpr float kShadowRadius = 0.42f;
// Around the monster the player picked, in the red of its nameplate.
constexpr float kRingInner = 0.55f;
constexpr float kRingOuter = 0.68f;
constexpr Color kRing = {235, 90, 75, 220};
// Where the player's walking to.
constexpr Color kDestination = {255, 255, 255, 200};
// A duel's flag, in gold, a pole a little taller than a player, and its
// furthest ring fainter, as it's there to be seen from inside.
constexpr Color kFlag = {255, 211, 77, 230};
constexpr Color kFlagEdge = {255, 211, 77, 110};
constexpr Vector3 kPole{0.12f, 2.4f, 0.12f};
// A monster's skill on its way, in the skill's colour: its whole shape faint,
// as much as has filled stronger, and its edge, to step out past, strongest.
constexpr float kTelegraphShape = 0.18f;
constexpr float kTelegraphFill = 0.4f;
constexpr float kTelegraphEdge = 0.85f;
// In metres: the edge's width, and the widest band a shape is drawn in, so
// that it lies on the ground.
constexpr float kTelegraphRim = 0.12f;
constexpr float kBand = 0.5f;
constexpr float kShadowDarkness = 82.0f;
constexpr float kContactDarkness = 34.0f;
// The sun's shadows come in as the sun rises, from its height, along the
// way to it, where 1 is overhead, and their strength from there to where
// they're full.
constexpr float kShadowsFrom = 0.05f;
constexpr float kShadowsFull = 0.25f;
// In metres, how far a figure reaches out from where it stands, with what it
// holds, for the shadow map to take it in.
constexpr float kFigureReach = 3.0f;

// A soft dark patch under a figure, dark in the middle and fading out at the
// edge, with each corner on the ground, so it lies on a slope. It stands in
// for the figure's shadow while the sun casts none, and sits it on the
// ground while it does.
void DrawShadow(const Terrain& terrain, Vector3 at, float radius,
                unsigned char darkness) {
  constexpr int kSides = 16;
  auto corner = [&](float distance, int i, unsigned char alpha) {
    const float turn = 2.0f * PI * i / kSides;
    const float x = at.x + distance * std::cos(turn);
    const float z = at.z + distance * std::sin(turn);
    rlColor4ub(0, 0, 0, alpha);
    // A little above it, so the ground doesn't cover it.
    rlVertex3f(x, terrain.Height(x, z) + 0.03f, z);
  };
  const float inner = 0.6f * radius;
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i < kSides; ++i) {
    // The middle, as dark all over, then a ring that fades out.
    corner(0.0f, i, darkness);
    corner(inner, i + 1, darkness);
    corner(inner, i, darkness);
    corner(inner, i, darkness);
    corner(inner, i + 1, darkness);
    corner(radius, i + 1, 0);
    corner(inner, i, darkness);
    corner(radius, i + 1, 0);
    corner(radius, i, 0);
  }
  rlEnd();
}

// A ring at a figure's feet, lying on the slope as a shadow does, or a slice of
// it arc radians wide about the yaw. A wide one gets more sides, about a metre
// apiece, to follow the ground.
void DrawRing(const Terrain& terrain, Vector3 at, float inner, float outer,
              Color color, float yaw = 0.0f, float arc = 2.0f * PI) {
  const int sides = std::max(32, static_cast<int>(outer * arc));
  // The yaw goes round from z towards x, and the turns from x towards z.
  const float first = PI / 2.0f - yaw - arc / 2.0f;
  auto corner = [&](float distance, int i) {
    const float turn = first + arc * i / sides;
    const float x = at.x + distance * std::cos(turn);
    const float z = at.z + distance * std::sin(turn);
    rlColor4ub(color.r, color.g, color.b, color.a);
    // A little above the ground, so that the ground doesn't cover it.
    rlVertex3f(x, terrain.Height(x, z) + 0.04f, z);
  };
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i < sides; ++i) {
    corner(inner, i);
    corner(outer, i + 1);
    corner(outer, i);
    corner(inner, i);
    corner(inner, i + 1);
    corner(outer, i + 1);
  }
  rlEnd();
}

// The shape of a monster's skill on its way: all of it faint, as much as has
// filled stronger, and its edges strongest.
void DrawTelegraph(const Terrain& terrain, const Telegraph& telegraph) {
  const monsters::Skill& skill = telegraph.skill;
  const Color color = GetColor(skill.color());
  const Vector3 at{telegraph.at.x, 0.0f, telegraph.at.z};
  // From the monster out, in bands, each a slice of a ring, so that a wide
  // shape lies on the ground too.
  const auto slice = [&](float inner, float outer, float alpha, float yaw,
                         float arc) {
    const int bands = static_cast<int>(std::ceil((outer - inner) / kBand));
    for (int band = 0; band < bands; ++band) {
      const float from = inner + static_cast<float>(band) * kBand;
      DrawRing(terrain, at, from, std::min(from + kBand, outer),
               Fade(color, alpha), yaw, arc);
    }
  };
  const float arc =
      skill.shape() == monsters::CONE ? skill.arc() * DEG2RAD : 2.0f * PI;
  const float size = skill.size();
  slice(0.0f, size, kTelegraphShape, telegraph.yaw, arc);
  slice(0.0f, size * telegraph.Filled(), kTelegraphFill, telegraph.yaw, arc);
  slice(size - kTelegraphRim, size, kTelegraphEdge, telegraph.yaw, arc);
  // A cone's sides are edges too, each a slice as narrow as the rim at the
  // end.
  if (skill.shape() == monsters::CONE) {
    const float side = kTelegraphRim / size;
    for (const float way : {-1.0f, 1.0f}) {
      slice(0.0f, size, kTelegraphEdge,
            telegraph.yaw + way * (arc - side) / 2.0f, side);
    }
  }
}

// The fog as far as it's lifted: from all of it within a couple of metres, to
// the atmosphere's own.
Atmosphere Lifted(Atmosphere atmosphere, float clear) {
  constexpr float kNearest = 2.0f;
  atmosphere.fog_near *= clear;
  atmosphere.fog_far = kNearest + (atmosphere.fog_far - kNearest) * clear;
  return atmosphere;
}

void SetFog(Shader shader, const Atmosphere& atmosphere) {
  // Into the sky's colour, so that far away things fade into the sky.
  SetShaderValue(shader, GetShaderLocation(shader, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "fogNear"),
                 &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "fogFar"),
                 &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
}

void SetAtmosphere(Shader shader, const Atmosphere& atmosphere) {
  SetFog(shader, atmosphere);
  SetShaderValue(shader, GetShaderLocation(shader, "sun"),
                 atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "sunlight"),
                 atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "ambient"),
                 atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "wetness"),
                 &atmosphere.wetness, SHADER_UNIFORM_FLOAT);
}

}  // namespace

Renderer::Renderer(const Content& content)
    : cube_shader_(LoadGlsl(kVertexShader, kFragmentShader)),
      character_shader_(LoadGlsl(kSkinnedVertexShader, kFragmentShader)),
      outline_{.still = LoadGlsl(kOutlineVertexShader, kOutlineFragmentShader),
               .skinned = LoadGlsl(kSkinnedOutlineVertexShader,
                                   kOutlineFragmentShader)},
      cube_(LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f))),
      disc_(LoadModelFromMesh(Disc().Upload())),
      spire_(LoadModelFromMesh(Spire().Upload())),
      ball_(LoadModelFromMesh(GenMeshSphere(1.0f, 8, 10))),
      rock_(LoadModelFromMesh(GenMeshSphere(0.5f, 5, 7))),
      crystal_(LoadModelFromMesh(Crystal().Upload())),
      limb_(LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 8))),
      characters_(std::make_unique<Characters>(content.rig, character_shader_,
                                               content.figures)),
      fx_(std::make_unique<Fx>(content.skills, cube_shader_, content.items)),
      sky_dome_(std::make_unique<Sky>()),
      weather_(std::make_unique<Weather>()),
      shadow_map_(std::make_unique<ShadowMap>()),
      world_(content.world),
      tower_look_(content.campus.tower_look()) {
  for (Model* model :
       {&cube_, &disc_, &spire_, &ball_, &rock_, &crystal_, &limb_}) {
    model->materials[0].shader = cube_shader_;
  }
  stone_at_ = GetShaderLocation(cube_shader_, "stone");
  for (const Shader& shader : {outline_.still, outline_.skinned}) {
    SetShaderValue(shader, GetShaderLocation(shader, "thickness"),
                   &kOutlineThickness, SHADER_UNIFORM_FLOAT);
  }
  Dress(content);
}

void Renderer::Reload(const Content& content) {
  characters_ = std::make_unique<Characters>(content.rig, character_shader_,
                                             content.figures);
  fx_ = std::make_unique<Fx>(content.skills, cube_shader_, content.items);
  monsters_.clear();
  world_ = content.world;
  tower_look_ = content.campus.tower_look();
  Dress(content);
}

void Renderer::Dress(const Content& content) {
  // Weapons have no bones, so they're drawn with the cube's shader.
  for (const auto& [id, item] : content.items.by_id) {
    characters_->Hold(id, item.look(), cube_shader_);
    characters_->Wear(id, item.look());
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    characters_->Learn(id, skill.look());
  }
  for (const auto& [id, skill] : content.skills.designs) {
    characters_->Learn(id, skill.look());
  }
  // Each kind builds its body, and two kinds with one body build it twice,
  // which takes moments for a few kinds. A tower is stones, and a spider
  // is balls and limbs of its own, and neither has one.
  for (const auto& [id, kind] : content.monsters.kinds) {
    const monsters::Look& look = kind.look();
    const auto body = content.monsters.bodies.find(look.body());
    if (look.tower() || body == content.monsters.bodies.end()) {
      continue;
    }
    auto looks = std::make_unique<Characters>(content.rig, body->second,
                                              look.height(), character_shader_);
    items::Weapon weapon;
    const auto held = content.items.by_id.find(look.holds());
    if (held != content.items.by_id.end()) {
      looks->Arm(held->first, held->second.look(), cube_shader_);
      weapon = held->second.weapon();
    }
    const auto swing = content.skills.by_id.find(look.swing());
    if (swing != content.skills.by_id.end()) {
      looks->SwingWith(swing->second, kind.fight(), weapon);
    }
    monsters_[id] = std::move(looks);
  }
}

// UnloadModel leaves the model's shader alone, as models can share one.
Renderer::~Renderer() {
  UnloadTerrain();
  UnloadModel(cube_);
  UnloadModel(disc_);
  UnloadModel(spire_);
  UnloadModel(ball_);
  UnloadModel(rock_);
  UnloadModel(crystal_);
  UnloadModel(limb_);
  UnloadShader(character_shader_);
  UnloadShader(outline_.still);
  UnloadShader(outline_.skinned);
  UnloadShader(cube_shader_);
}

void Renderer::set_terrain(const Terrain& terrain, int land) {
  UnloadTerrain();
  figures_.clear();
  leaving_.clear();
  terrain_ = terrain;
  land_ = land;
  const Look look = LookOf(land);
  atmosphere_ = look.atmosphere;
  weather_->set_land(terrain, land);
  const Vector4 ember = ColorNormalize(GetColor(BiomeOf(land).flakes().edge()));
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "ember"), &ember,
                   SHADER_UNIFORM_VEC3);
  }
  // The ground and the trees have no bones either.
  const world::Land own = LandOf(world_, land);
  chunks_ = LoadChunks(terrain, look, own, land, cube_shader_);
  sea_ = std::make_unique<Sea>(terrain, look);
  fish_ = std::make_unique<Fish>(terrain, BiomeOf(land).shoals(), cube_shader_);
  sky_dome_->Gather(terrain.seed());
  campfires_ = CampfireSpots(terrain, own.town());
  stones_ = CampfireCubes(campfires_);
}

void Renderer::set_figures(std::vector<Figure> figures) {
  std::map<uint64_t, const Figure*> now;
  for (const Figure& figure : figures) {
    now[Who(figure)] = &figure;
  }
  for (const Figure& figure : figures_) {
    const auto found = now.find(Who(figure));
    if (found == now.end() && !figure.monster && !figure.npc) {
      leaving_.push_back(figure);
      Scatter(figure);
    } else if (found != now.end() && figure.dissolve <= 0.0f &&
               found->second->dissolve > 0.0f) {
      Scatter(*found->second);
    }
  }
  figures_ = std::move(figures);
}

void Renderer::Scatter(const Figure& figure) {
  const float height =
      figure.monster && figure.height > 0.0f ? figure.height : 1.8f;
  if (figure.to != protocol::MOTION_DEAD) {
    weather_->Scatter(figure.position, 0.17f * height, height);
    return;
  }
  const Vector3 ahead = {std::sin(figure.yaw), 0.0f, std::cos(figure.yaw)};
  weather_->Scatter(
      Vector3Subtract(figure.position, Vector3Scale(ahead, 0.3f * height)),
      0.4f * height, 0.3f * height);
}

void Renderer::set_cel_shading(bool on) {
  if (on == cel_shading_) {
    return;
  }
  cel_shading_ = on;
  // A shader keeps a uniform's value until it's set again. With no bands,
  // which a uniform starts at, the light is smooth.
  const float bands = on ? kBands : 0.0f;
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "bands"), &bands,
                   SHADER_UNIFORM_FLOAT);
  }
}

void Renderer::Animate(float seconds) {
  fx_->Update(figures_, seconds);
  reactions_.Update(seconds);
  reactions_.Apply(figures_);
  fx_->Hold(figures_);
  spiders_.Update(figures_, seconds, terrain_ ? &*terrain_ : nullptr);
  for (Figure& figure : leaving_) {
    figure.dissolve += seconds / Animator::kCrumble;
  }
  std::erase_if(leaving_,
                [](const Figure& figure) { return figure.dissolve >= 1.0f; });
  clock_ += seconds;
  if (fish_ && terrain_) {
    fish_->Update(seconds, *terrain_, camera_.position, figures_);
  }
  // Without the time of day, it's always noon for what glows.
  protocol::Sky shown = sky_.value_or(protocol::Sky());
  if (!sky_ || !showing_.day_night) {
    shown.set_day(0.5f);
  }
  weather_->Update(seconds, shown, sky_.has_value() && showing_.weather,
                   camera_);
  shown_ = shown;
  const Look look = LookOf(land_);
  atmosphere_ =
      sky_ ? AtmosphereUnder(land_, *sky_, showing_) : look.atmosphere;
  atmosphere_.wetness = weather_->wetness();
  // A bolt lights up the sky, and everything under it, for a moment.
  const float flash = weather_->flash();
  for (int c = 0; c < 3; ++c) {
    atmosphere_.sky[c] += flash * 0.55f;
    atmosphere_.zenith[c] += flash * 0.4f;
    atmosphere_.ambient[c] += flash * 0.45f;
    atmosphere_.clouds[c] += flash * 0.6f;
  }
  if (adjust_) {
    adjust_(atmosphere_);
  }
}

void Renderer::UnloadTerrain() {
  UnloadChunks(chunks_);
  sea_.reset();
  fish_.reset();
}

void Renderer::DrawCounted(const Mesh& mesh, const Material& material,
                           const Matrix& transform) const {
  DrawMesh(mesh, material, transform);
  ++work_.draws;
  work_.triangles += mesh.triangleCount;
}

float Renderer::ShadowStrength(const Atmosphere& atmosphere) const {
  if (!shadows_ || !terrain_ || !shadow_map_->ready()) {
    return 0.0f;
  }
  const std::array<float, 3>& sun = atmosphere.sun;
  const float length =
      std::sqrt(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
  if (length <= 0.0f) {
    return 0.0f;
  }
  const float rise = std::clamp(
      (sun[1] / length - kShadowsFrom) / (kShadowsFull - kShadowsFrom), 0.0f,
      1.0f);
  return rise * rise * (3.0f - 2.0f * rise);
}

void Renderer::DrawShadowMap(const Atmosphere& atmosphere) const {
  ShadowMap& map = *shadow_map_;
  // From where the player looks, without the shakes, so that a blow doesn't
  // shake the shadows.
  map.Begin(camera_, atmosphere.sun);
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    ShadowMap::Cast(shader, true);
  }
  // The ground and the trees in the sun's view, however far they are from
  // the eye, as a hill out of sight can shade what's in it.
  for (const Chunk& chunk : chunks_) {
    if (InSight(chunk.box, camera_.position, map.light(),
                std::numeric_limits<float>::max())) {
      DrawMesh(chunk.model.meshes[0], chunk.model.materials[0],
               MatrixIdentity());
      ++work_.shadow_draws;
    }
  }
  for (const std::vector<Cube>* cubes : {&cubes_, &ground_, &stones_}) {
    for (const Cube& cube : *cubes) {
      if (map.Covers(cube.position, Vector3Length(cube.size))) {
        DrawCube(cube);
        ++work_.shadow_draws;
      }
    }
  }
  if (fish_ && fish_->triangles() > 0) {
    fish_->Draw();
    ++work_.shadow_draws;
  }
  // Posed as they're about to be drawn, by the same shaders, so that a
  // shadow swings its sword with its figure.
  for (const Figure& figure : figures_) {
    if (map.Covers(figure.position, kFigureReach)) {
      DrawFigure(figure, false);
      ++work_.shadow_draws;
    }
  }
  for (const Figure& figure : leaving_) {
    DrawFigure(figure, false);
  }
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    ShadowMap::Cast(shader, false);
  }
  map.End();
}

void Renderer::Draw() const {
  work_ = {};
  const Atmosphere atmosphere = Lifted(atmosphere_, clear_);
  // The shadow map first, into its own frame, which the world then reads.
  const float strength = ShadowStrength(atmosphere);
  if (strength > 0.0f) {
    DrawShadowMap(atmosphere);
  }
  Clear();
  SetAtmosphere(cube_shader_, atmosphere);
  SetAtmosphere(character_shader_, atmosphere);
  SetFog(outline_.still, atmosphere);
  SetFog(outline_.skinned, atmosphere);
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "eye"), &camera_.position,
                   SHADER_UNIFORM_VEC3);
    shadow_map_->Shade(shader, strength);
  }
  // A heavy blow nearby shakes the camera, and a skill of ours can take it
  // in closer, though never past where it looks.
  Camera3D camera = camera_;
  const Vector3 toward = Vector3Subtract(camera_.target, camera_.position);
  const float zoom = std::min(fx_->Zoom(), 0.6f * Vector3Length(toward));
  camera.position =
      Vector3Add(camera.position, Vector3Scale(Vector3Normalize(toward), zoom));
  const Vector3 shake = fx_->Shake(camera_.position);
  camera.position = Vector3Add(camera.position, shake);
  camera.target = Vector3Add(camera.target, shake);
  if (terrain_) {
    sky_dome_->Shade(cube_shader_, camera, atmosphere, clock_);
    sky_dome_->Shade(character_shader_, camera, atmosphere, clock_);
  }
  BeginMode3D(camera);
  // First, as it's behind everything.
  if (terrain_) {
    sky_dome_->Draw(camera, atmosphere, clock_);
  }
  // As BeginMode3D set them up, so we cull with what the GPU will use.
  const Matrix view_projection =
      MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
  for (const Chunk& chunk : chunks_) {
    if (InSight(chunk.box, camera_.position, view_projection,
                atmosphere.fog_far)) {
      DrawCounted(chunk.model.meshes[0], chunk.model.materials[0],
                  MatrixIdentity());
    }
  }
  // The earth where things meet the ground, over all of it, blended in and
  // writing no depth, so that marks that overlap both show.
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  for (const Chunk& chunk : chunks_) {
    if (chunk.marks && InSight(chunk.box, camera_.position, view_projection,
                               atmosphere.fog_far)) {
      DrawCounted(chunk.marks->meshes[0], chunk.marks->materials[0],
                  MatrixIdentity());
    }
  }
  rlDrawRenderBatchActive();
  rlEnableDepthMask();
  for (const Cube& cube : cubes_) {
    DrawCube(cube);
  }
  for (const Cube& cube : ground_) {
    DrawCube(cube);
  }
  for (const Cube& cube : stones_) {
    DrawCube(cube);
  }
  if (flag_) {
    DrawModelEx(spire_, {flag_->x, flag_->y + kPole.y / 2.0f, flag_->z},
                {0.0f, 1.0f, 0.0f}, 0.0f, kPole, kFlag);
  }
  for (const Figure& figure : figures_) {
    DrawFigure(figure);
  }
  for (const Figure& figure : leaving_) {
    DrawFigure(figure);
  }
  if (terrain_) {
    fx_->DrawSolid(*terrain_);
  }
  if (fish_ && fish_->triangles() > 0) {
    fish_->Draw();
    ++work_.draws;
    work_.triangles += fish_->triangles();
  }
  // The shadows are see-through, and lie on the ground, so they go after
  // what's solid, without hiding what's behind them from what comes next.
  if (terrain_) {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    const auto darkness = static_cast<unsigned char>(
        std::lerp(kShadowDarkness, kContactDarkness, strength));
    for (const std::vector<Figure>* figures : {&figures_, &leaving_}) {
      for (const Figure& figure : *figures) {
        DrawShadow(
            *terrain_, figure.position, kShadowRadius,
            static_cast<unsigned char>(darkness * (1.0f - figure.dissolve)));
      }
    }
    for (const auto& [monster, telegraph] : telegraphs_) {
      DrawTelegraph(*terrain_, telegraph);
    }
    // After all the shadows, so that none of them, such as a player's
    // beside the monster, darkens the ring.
    for (const Figure& figure : figures_) {
      if (Picked(figure, target_, target_player_)) {
        DrawRing(*terrain_, figure.position, kRingInner, kRingOuter, kRing);
      }
    }
    if (destination_) {
      DrawRing(*terrain_, *destination_, kRingInner * 0.6f, kRingOuter * 0.6f,
               kDestination);
    }
    if (flag_) {
      DrawRing(*terrain_, *flag_, kRingInner, kRingOuter, kFlag);
      DrawRing(*terrain_, *flag_, Duels::kFlagReach - 0.2f, Duels::kFlagReach,
               kFlagEdge);
    }
    // raylib batches these, and alpha is its blend already, so ending it
    // doesn't send them. They go now, while the depth mask's off, or a
    // telegraph's fill would fight the shape under it for each pixel.
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableDepthMask();
  }
  // Last, as we see the ground under it through the water.
  if (sea_) {
    sea_->Draw(camera_, atmosphere, cel_shading_ ? kBands : 0.0f, clock_);
    ++work_.draws;
    work_.triangles += sea_->triangles();
  }
  // Over the sea too, as the rain falls into it.
  weather_->Draw(camera, atmosphere);
  if (terrain_) {
    DrawCampfires(campfires_, *terrain_, camera, atmosphere, shown_,
                  weather_->wetness(), clock_);
  }
  // See-through, like the light, but lit as the figures are.
  fx_->DrawGhosts(*characters_);
  // The skills' light goes last, over everything it lights up.
  if (terrain_) {
    fx_->DrawLight(camera, *terrain_, atmosphere, *characters_);
  }
  EndMode3D();
}

Image Renderer::Overhead(int pixels) const {
  if (!terrain_) {
    return {};
  }
  const float half = terrain_->half_size();
  // Fog by how far a pixel is from the eye, which is the same for each
  // pixel of a view from straight above, and past where it starts.
  Atmosphere noon = LookOf(land_).atmosphere;
  noon.stars = 0.0f;
  noon.fog_near = 1e5f;
  noon.fog_far = 2e5f;
  noon.wetness = 0.0f;
  constexpr float kNoShade = 0.0f;
  // High above the highest peak, with north, the way of -z, at the top.
  const Camera3D above{.position = {0.0f, 400.0f, 0.0f},
                       .target = {0.0f, 0.0f, 0.0f},
                       .up = {0.0f, 0.0f, -1.0f},
                       .fovy = 2.0f * half,
                       .projection = CAMERA_ORTHOGRAPHIC};
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetAtmosphere(shader, noon);
    SetShaderValue(shader, GetShaderLocation(shader, "cloudShade"), &kNoShade,
                   SHADER_UNIFORM_FLOAT);
    shadow_map_->Shade(shader, 0.0f);
    SetShaderValue(shader, GetShaderLocation(shader, "eye"), &above.position,
                   SHADER_UNIFORM_VEC3);
  }
  RenderTexture2D target = LoadRenderTexture(pixels, pixels);
  BeginTextureMode(target);
  const Color deep = LookOf(land_).sea.deep;
  ClearBackground({deep.r, deep.g, deep.b, 255});
  BeginMode3D(above);
  for (const Chunk& chunk : chunks_) {
    DrawMesh(chunk.model.meshes[0], chunk.model.materials[0], MatrixIdentity());
  }
  for (const Cube& cube : cubes_) {
    DrawCube(cube);
  }
  EndMode3D();
  EndTextureMode();
  Image image = LoadImageFromTexture(target.texture);
  UnloadRenderTexture(target);
  // OpenGL's rows go from the bottom up.
  ImageFlipVertical(&image);
  return image;
}

void Renderer::BeginPreview(const Camera3D& camera) const {
  // Clear, so that the interface's own background shows round the figure.
  ClearBackground(
      ColorFromNormalized({kPreviewBackground[0], kPreviewBackground[1],
                           kPreviewBackground[2], 0.0f}));
  // Lit like the first land, the Meadows, wherever we are.
  Atmosphere preview = LookOf(0).atmosphere;
  preview.sky = kPreviewBackground;
  SetAtmosphere(cube_shader_, preview);
  SetAtmosphere(character_shader_, preview);
  SetFog(outline_.still, preview);
  SetFog(outline_.skinned, preview);
  // Nor under the land's clouds or in the sun's shadows, its body or what it
  // holds.
  constexpr float kNoShade = 0.0f;
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "cloudShade"), &kNoShade,
                   SHADER_UNIFORM_FLOAT);
    shadow_map_->Shade(shader, 0.0f);
  }
  BeginMode3D(camera);
}

void Renderer::DrawPreview(const Figure& figure, const Camera3D& camera) const {
  BeginPreview(camera);
  DrawFigure(figure);
  EndMode3D();
}

void Renderer::DrawPreview(uint32_t item, const Camera3D& camera) const {
  BeginPreview(camera);
  characters_->DrawItem(item);
  EndMode3D();
}

std::optional<Gait> Renderer::GaitOf(const Figure& figure) const {
  if (figure.monster) {
    const auto kind = monsters_.find(figure.kind);
    return kind != monsters_.end() ? kind->second->GaitOf(figure)
                                   : std::nullopt;
  }
  return characters_->GaitOf(figure);
}

void Renderer::DrawDrifting(const Model& model, const Cube& cube) const {
  // Each its own, from where it is.
  const uint32_t seed =
      Hash(static_cast<uint32_t>(std::lround(cube.position.x * 10.0f)),
           static_cast<int32_t>(std::lround(cube.position.z * 10.0f)), 7);
  const auto roll = [seed](int die, int round) {
    return static_cast<float>(Hash(seed, die, round) & 0xffff) / 65535.0f;
  };
  const float t = clock_;
  // It spins steadily about its length, one way or the other, and bobs.
  const float way = roll(1, 0) < 0.5f ? -1.0f : 1.0f;
  const float spin = way * (40.0f + 30.0f * roll(2, 0)) * t + cube.yaw;
  float rise = 0.3f + 0.1f * std::sin(1.1f * t + 6.2832f * roll(0, 0));
  // Now and then, at a moment of its own, it turns once end over end about
  // a level axis, and comes back upright, rising a little to have room.
  const float whiles = t * (0.1f + 0.06f * roll(3, 0)) + roll(4, 0);
  const int now = static_cast<int>(std::floor(whiles));
  float flip = 0.0f;
  Vector3 level{1.0f, 0.0f, 0.0f};
  if (roll(5, now) < 0.5f) {
    const float s = std::clamp((whiles - static_cast<float>(now) - 0.7f) / 0.3f,
                               0.0f, 1.0f);
    const float eased = s * s * (3.0f - 2.0f * s);
    flip = (roll(6, now) < 0.5f ? -360.0f : 360.0f) * eased;
    const float across = 6.2832f * roll(7, now);
    level = {std::cos(across), 0.0f, std::sin(across)};
    rise += 0.2f * std::sin(PI * eased);
  }
  // The spin first, about its own length, then the flip, about the level
  // axis in the world.
  const Quaternion turn = QuaternionMultiply(
      QuaternionFromAxisAngle(level, flip * DEG2RAD),
      QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, spin * DEG2RAD));
  Vector3 axis;
  float angle = 0.0f;
  QuaternionToAxisAngle(turn, &axis, &angle);
  DrawModelEx(model, {cube.position.x, cube.position.y + rise, cube.position.z},
              axis, angle * RAD2DEG, cube.size, cube.color);
}

void Renderer::DrawCube(const Cube& cube) const {
  const Model& model = cube.shape == Shape::kDisc      ? disc_
                       : cube.shape == Shape::kSpire   ? spire_
                       : cube.shape == Shape::kRock    ? rock_
                       : cube.shape == Shape::kCrystal ? crystal_
                                                       : cube_;
  if (cube.stone > 0.0f) {
    SetShaderValue(cube_shader_, stone_at_, &cube.stone, SHADER_UNIFORM_FLOAT);
  }
  Texture2D& diffuse = model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture;
  const Texture2D plain = diffuse;
  if (cube.texture.id != 0) {
    diffuse = cube.texture;
    SetShaderValue(cube_shader_, GetShaderLocation(cube_shader_, "tile"),
                   &cube.tile, SHADER_UNIFORM_FLOAT);
  }
  if (cube.drifts) {
    DrawDrifting(model, cube);
  } else {
    DrawModelEx(model, cube.position, {0.0f, 1.0f, 0.0f}, cube.yaw, cube.size,
                cube.color);
  }
  // Back to none, for the weapons and the rest the shader draws.
  if (cube.stone > 0.0f) {
    constexpr float kNone = 0.0f;
    SetShaderValue(cube_shader_, stone_at_, &kNone, SHADER_UNIFORM_FLOAT);
  }
  if (cube.texture.id != 0) {
    diffuse = plain;
    constexpr float kNone = 0.0f;
    SetShaderValue(cube_shader_, GetShaderLocation(cube_shader_, "tile"),
                   &kNone, SHADER_UNIFORM_FLOAT);
  }
}

void Renderer::DrawFigure(const Figure& figure, bool outlined) const {
  if (figure.dissolve <= 0.0f) {
    DrawPosed(figure, outlined);
    return;
  }
  if (figure.dissolve >= 1.0f) {
    return;
  }
  const auto crumble = [this](float dissolve) {
    for (const Shader& shader : {cube_shader_, character_shader_}) {
      SetShaderValue(shader, GetShaderLocation(shader, "dissolve"), &dissolve,
                     SHADER_UNIFORM_FLOAT);
    }
  };
  crumble(figure.dissolve);
  DrawPosed(figure, false);
  crumble(0.0f);
}

void Renderer::DrawPosed(const Figure& figure, bool outlined) const {
  if (figure.tower) {
    const Color stone = tower_look_.stone() != 0 ? GetColor(tower_look_.stone())
                                                 : LookOf(land_).rock;
    for (const Cube& cube : TowerCubes(figure, stone, tower_look_.cut())) {
      DrawCube(cube);
    }
    return;
  }
  if (figure.spider) {
    for (const SpiderPart& part : spiders_.Parts(figure)) {
      const Model& model = part.ball ? ball_ : limb_;
      model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = part.color;
      DrawMesh(model.meshes[0], model.materials[0], part.transform);
    }
    return;
  }
  const Characters* looks = characters_.get();
  if (figure.monster) {
    const auto kind = monsters_.find(figure.kind);
    looks = kind != monsters_.end() ? kind->second.get() : nullptr;
  }
  Color color = figure.color;
  if (!figure.monster && !figure.npc) {
    color = figure.features && figure.features->shirt
                ? ShirtColor(*figure.features->shirt)
                : PlayerColor(figure.id);
  }
  if (looks != nullptr && looks->size() > 0) {
    looks->Draw(figure, color, outlined && cel_shading_ ? &outline_ : nullptr);
    return;
  }
  const Vector3& at = figure.position;
  DrawModelEx(cube_, {at.x, at.y + 0.5f, at.z}, {0.0f, 1.0f, 0.0f}, 0.0f,
              {1.0f, 1.0f, 1.0f}, color);
}

void Renderer::Clear() const {
  const std::array<float, 3>& sky = atmosphere_.sky;
  ClearBackground(ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f}));
}

}  // namespace nanommo
