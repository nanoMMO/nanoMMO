#include "client/render/renderer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/rig.h"
#include "client/figures/strides.h"
#include "client/render/glsl.h"
#include "client/render/picking.h"
#include "client/render/reflections.h"
#include "client/render/rock_cut.h"
#include "client/render/scene.h"
#include "client/scenery/brooks.h"
#include "client/scenery/buildings.h"
#include "client/scenery/canyon_fires.h"
#include "client/scenery/canyons.h"
#include "client/scenery/castle/court_trees.h"
#include "client/scenery/doors.h"
#include "client/scenery/footbridge.h"
#include "client/scenery/fountain.h"
#include "client/scenery/gate.h"
#include "client/scenery/ground.h"
#include "client/scenery/landmarks.h"
#include "client/scenery/sky.h"
#include "client/scenery/stone_wall.h"
#include "client/scenery/towers.h"
#include "common/content/text.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"
#include "server/world/duels.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

// Seconds.
constexpr float kSplashing = 0.3f;

// Splash of the softest landing in water, as a share of the hardest.
constexpr float kSmallSplash = 0.3f;

constexpr std::array<float, 3> kPreviewBackground = {0.1f, 0.04f, 0.05f};

// Meters.
constexpr float kShadowRadius = 0.42f;
// Meters.
constexpr float kRingInner = 0.55f;
constexpr float kRingOuter = 0.68f;
constexpr Color kFlag = {255, 211, 77, 230};
constexpr Color kFlagEdge = {255, 211, 77, 110};
constexpr Vector3 kPole{0.12f, 2.4f, 0.12f};
// Impact of a monster's skill. Seconds, and the wave's width in meters.
constexpr float kImpactTime = 0.45f;
constexpr float kWave = 1.4f;
constexpr float kWindUp = 0.7f;
// Band width in meters. Disc opacity without and with a shadow map, of 255.
constexpr float kBand = 0.5f;
constexpr float kShadowDarkness = 82.0f;
constexpr float kContactDarkness = 34.0f;
// Sine of the sun's elevation over which shadows fade in, about 1 to 6 degrees.
constexpr float kShadowsFrom = 0.02f;
constexpr float kShadowsFull = 0.1f;
// Culling radius in meters, including held items.
constexpr float kFigureReach = 3.0f;
constexpr float kDropReach = 0.7f;
// Meters. The nearest drops alone cast shadows.
constexpr float kDropsFar = 45.0f;
constexpr float kDropShades = 9.0f;
constexpr float kFallReach = 12.0f;
// Meters to the player's chest below which the player is hidden.
constexpr float kOutOfYourHead = 1.1f;
// Meters. Props and figures beyond this have no reflection.
constexpr float kMirrored = 40.0f;
/// Meters. Draw distance of small castle details, in the view and in shadows.
constexpr float kCastleFine = 95.0f;
constexpr float kCastleShadesFine = 30.0f;
// Meters below the water level, which leaves room for wave troughs.
constexpr float kDip = 0.12f;
// Fog distance multiplier in the reflection.
constexpr float kMistier = 0.7f;

// Radians, of an animal that swims.
constexpr float kNoseUp = 0.2f;
// Depth in meters from which a mount swims, which keeps its head and its back
// out of the water.
constexpr float kMountSwims = 0.8f;

// Meters above the terrain from which a position counts as a floor.
constexpr float kOnTheGround = 0.01f;

// A pet's hop after its owner's take-off, in seconds and meters.
constexpr float kHopsAfter = 0.12f;
constexpr float kHopLasts = 0.42f;
constexpr float kHopHigh = 0.4f;

// Seconds. Particles gather first, then the figure fades in.
constexpr float kGathering = 0.35f;
constexpr float kForming = 1.1f;
// Meters from the camera's target.
constexpr float kNearBy = 40.0f;

// Seconds. A rider gets on once enough of the mount has formed.
constexpr float kMountForming = 0.9f;
constexpr float kGettingOnFrom = 0.3f;
constexpr float kGettingOn = 0.4f;
constexpr float kGettingOff = 0.35f;
// Seconds. A mount has formed by then.
constexpr float kMounted = 2.0f * (kGathering + kMountForming);
// Meters. Radius and height of a mount's petals, and how far a rider rises over
// the way to the saddle.
constexpr float kMountWide = 0.6f;
constexpr float kMountTall = 1.5f;
constexpr float kSwingOver = 0.25f;
// Meters. Radius and height of a pet's petals.
constexpr float kPetWide = 0.3f;
constexpr float kPetTall = 0.6f;
// Share of Leap::wings from which a leap is a flight, where a pet can't follow.
constexpr float kCarried = 0.3f;
// Minimum Loading::clear() before arrival particles show.
constexpr float kSeen = 0.3f;
// Fraction of the body's particles for a detached limb.
constexpr float kLimbFlakes = 0.25f;

constexpr float kHalfBody = 0.5f;
constexpr float kSaddle = 0.24f;

// Meters. Radius of a mount's back, which a rider's cloak rests on.
constexpr float kBarrel = 0.335f;
constexpr float kBarrelBelow = 0.07f;
// With wings, whose feathers the cloak lies on.
constexpr float kWingedBarrel = 0.8f;
constexpr float kWingedBelow = 0.02f;

// Draw distance of fine town details in meters.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
constexpr float kFineFar = 24.0f;
#else
constexpr float kFineFar = 46.0f;
#endif
// Of the rooms behind the windows. The panes are clear up close, and opaque
// where those that stand in for them take over.
constexpr float kRoomsFar = 0.8f * kFineFar;
constexpr float kClearTo = 0.35f * kFineFar;
constexpr float kPane = 0.3f;
constexpr float kFireReach = 15.0f;
constexpr float kTownFireReach = 6.5f;

PointLight FireLight(Vector3 fire, bool in_town) {
  const float shine = in_town ? 1.6f : 2.2f;
  return {.at = Vector3Add(fire, {0.0f, 0.7f, 0.0f}),
          .color = {shine, 0.42f * shine, 0.12f * shine},
          .reach = in_town ? kTownFireReach : kFireReach};
}

void DrawShadow(const Terrain& terrain, Vector3 at, float radius,
                unsigned char darkness) {
  constexpr int kSides = 16;
  auto corner = [&](float distance, int i, unsigned char alpha) {
    const float turn = 2.0f * PI * i / kSides;
    const float x = at.x + distance * std::cos(turn);
    const float z = at.z + distance * std::sin(turn);
    rlColor4ub(0, 0, 0, alpha);
    // Offset against z-fighting.
    rlVertex3f(x, terrain.HeightUnder(x, at.y, z) + 0.03f, z);
  };
  const float inner = 0.6f * radius;
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i < kSides; ++i) {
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

// `arc` in radians, centered on `yaw`.
void DrawRing(const Terrain& terrain, Vector3 at, float inner, float outer,
              Color color, float yaw = 0.0f, float arc = 2.0f * PI) {
  const int sides = std::max(32, static_cast<int>(outer * arc));
  // yaw is measured from +z toward +x, `turn` from +x toward +z.
  const float first = PI / 2.0f - yaw - arc / 2.0f;
  auto corner = [&](float distance, int i) {
    const float turn = first + arc * i / sides;
    const float x = at.x + distance * std::cos(turn);
    const float z = at.z + distance * std::sin(turn);
    rlColor4ub(color.r, color.g, color.b, color.a);
    rlVertex3f(x, terrain.HeightUnder(x, at.y, z) + 0.04f, z);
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

void DrawImpact(const Terrain& terrain, const Telegraph& telegraph, float t) {
  const monsters::Skill& skill = telegraph.skill;
  const Color color = ColorBrightness(GetColor(skill.color()), 0.3f);
  const Vector3 at{telegraph.at.x,
                   terrain.Height({.x = telegraph.at.x,
                                   .z = telegraph.at.z,
                                   .storey = telegraph.storey}),
                   telegraph.at.z};
  // Split into bands that follow the terrain.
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
  const float front = size * (1.0f - (1.0f - t) * (1.0f - t));
  const float left = 1.0f - t;
  slice(0.0f, front, 0.12f * left * left, telegraph.yaw, arc);
  slice(std::max(front - kWave, 0.0f), front, 0.75f * left, telegraph.yaw, arc);
}

Atmosphere Lifted(Atmosphere atmosphere, float clear) {
  constexpr float kNearest = 2.0f;
  atmosphere.fog_near *= clear;
  atmosphere.fog_far = kNearest + (atmosphere.fog_far - kNearest) * clear;
  return atmosphere;
}

// Culling still limits the view distance.
Atmosphere Unfogged(Atmosphere atmosphere) {
  atmosphere.fog_near = 1e6f;
  atmosphere.fog_far = 2e6f;
  atmosphere.haze = 0.0f;
  return atmosphere;
}

// For floating islands, which have their outlines against the sky.
Atmosphere AboveLand(Atmosphere atmosphere) {
  constexpr float kClearer = 3.2f;
  atmosphere.fog_near *= kClearer;
  atmosphere.fog_far *= kClearer;
  return atmosphere;
}

Vector3 LightFrom(const Atmosphere& atmosphere) {
  const std::array<float, 3> from =
      atmosphere.light_from.value_or(atmosphere.sun);
  return Vector3Normalize({from[0], from[1], from[2]});
}

void SetFog(Shader shader, const Atmosphere& atmosphere) {
  SetShaderValue(shader, GetShaderLocation(shader, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "fogNear"),
                 &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "fogFar"),
                 &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
}

void SetAtmosphere(Shader shader, const Atmosphere& atmosphere) {
  SetFog(shader, atmosphere);
  SetShaderValue(shader, GetShaderLocation(shader, "zenith"),
                 atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "raining"),
                 &atmosphere.raining, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "snowed"),
                 atmosphere.snowed.data(), SHADER_UNIFORM_VEC4);
  SetShaderValue(shader, GetShaderLocation(shader, "sun"),
                 atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  const Vector3 from = LightFrom(atmosphere);
  SetShaderValue(shader, GetShaderLocation(shader, "lightFrom"), &from,
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "sunlight"),
                 atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "ambient"),
                 atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "wetness"),
                 &atmosphere.wetness, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "skyTint"),
                 atmosphere.sky_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "groundTint"),
                 atmosphere.ground_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "bounce"),
                 atmosphere.bounce.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "haze"), &atmosphere.haze,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "hazeHeight"),
                 &atmosphere.haze_height, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "seaGlow"),
                 atmosphere.sea_glow.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "lamplight"),
                 &atmosphere.lamplight, SHADER_UNIFORM_FLOAT);
}

// Dims the light on figures inside a castle. Both parameters are in [0, 1].
Atmosphere Indoors(Atmosphere atmosphere, float indoors, float torchlit) {
  constexpr float kAmbient = 0.42f;
  constexpr float kSun = 0.15f;
  constexpr std::array<float, 3> kTorches{0.66f, 0.43f, 0.26f};
  for (size_t c = 0; c < atmosphere.ambient.size(); ++c) {
    atmosphere.ambient[c] *= std::lerp(1.0f, kAmbient, indoors);
    atmosphere.ambient[c] += indoors * torchlit * kTorches[c];
  }
  for (float& light : atmosphere.sunlight) {
    light *= std::lerp(1.0f, kSun, indoors);
  }
  return atmosphere;
}

// Whether the figure or a detached limb is partly dissolved.
bool Crumbles(const Figure& figure) {
  return figure.dissolve > 0.0f ||
         std::ranges::any_of(figure.loose, [](const Loose& loose) {
           return loose.dissolve > 0.0f && loose.dissolve < 1.0f;
         });
}

// Constant value for meshes without the tangent attribute. Drawing with the
// array enabled leaves it undefined.
void ResetExtras() {
  constexpr std::array<float, 4> kNone{};
  rlSetVertexAttributeDefault(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT,
                              kNone.data(), RL_SHADER_ATTRIB_VEC4, 4);
}

// Draws parts of a mesh again, with the state left by DrawMesh().
void DrawRanges(const Mesh& mesh, const Shader& shader,
                std::span<const std::pair<int, int>> ranges) {
  rlEnableShader(shader.id);
  rlActiveTextureSlot(0);
  rlEnableTexture(rlGetTextureIdDefault());
  rlEnableVertexArray(mesh.vaoId);
  for (const auto& [first, count] : ranges) {
    rlDrawVertexArray(3 * first, 3 * count);
  }
  rlDisableVertexArray();
  rlDisableTexture();
  rlDisableShader();
}

// Whether bark.vert reads the mesh's places on limbs or (0, 0). Their buffer
// ends with the bark, and WebGL draws nothing if a shader reads past an end.
void ReadPlaces(const Mesh& mesh, bool reads) {
  constexpr int kPlace = RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD;
  if (mesh.vboId[kPlace] == 0) {
    return;
  }
  rlEnableVertexArray(mesh.vaoId);
  if (reads) {
    rlEnableVertexAttribute(kPlace);
  } else {
    rlDisableVertexAttribute(kPlace);
  }
  rlDisableVertexArray();
}

// Disables blending in its scope, which allows early depth rejection.
class Solid {
 public:
  Solid() {
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
  }
  ~Solid() {
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
  }

  Solid(const Solid&) = delete;
  Solid& operator=(const Solid&) = delete;
};

// Whether draws in its scope write the alpha channel, a mask that marks grass
// for the outlines. Transparent draws keep it. The sea writes it, which removes
// outlines below water.
class Mask {
 public:
  explicit Mask(bool written) : written_(written) { Set(written_); }
  ~Mask() { Set(!written_); }

  Mask(const Mask&) = delete;
  Mask& operator=(const Mask&) = delete;

 private:
  static void Set(bool written) {
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, written);
  }

  bool written_;
};

// Runs from `from` up to `to` without those that are gone, as the first
// triangle and the count.
std::vector<std::pair<int, int>> Without(
    int from, int to, std::vector<std::pair<int, int>> gone) {
  std::ranges::sort(gone);
  std::vector<std::pair<int, int>> kept;
  for (const auto& [first, count] : gone) {
    if (first >= to) {
      break;
    }
    if (first > from) {
      kept.push_back({from, first - from});
    }
    from = std::max(from, first + count);
  }
  if (from < to) {
    kept.push_back({from, to - from});
  }
  return kept;
}

// `eye` as BehindWall() has it.
std::vector<std::pair<int, int>> HiddenFaces(const Chunk& chunk, Vector4 eye) {
  std::vector<std::pair<int, int>> hidden;
  for (const Chunk::WallFace& face : chunk.wall) {
    if (BehindWall(face.at, face.out, eye)) {
      hidden.push_back({face.first, face.count});
    }
  }
  return hidden;
}

std::vector<Ablaze> Ablazes(const std::vector<Figure>& figures) {
  constexpr float kPlayerTall = 1.8f;
  std::vector<Ablaze> ablaze;
  for (const Figure& figure : figures) {
    if (figure.burning && figure.dissolve < 1.0f) {
      ablaze.push_back(
          {.at = figure.position,
           .tall = figure.height > 0.0f ? figure.height : kPlayerTall,
           .by_lava = figure.charred > 0.0f});
    }
  }
  return ablaze;
}

float HopAfter(const Leap& leap) {
  const float t = std::clamp((leap.up - kHopsAfter) / kHopLasts, 0.0f, 1.0f);
  return leap.count > 0 ? 4.0f * kHopHigh * t * (1.0f - t) : 0.0f;
}

float SlopeUnder(const Figure& figure, const Terrain& terrain) {
  const float x = kHalfBody * std::sin(figure.yaw);
  const float z = kHalfBody * std::cos(figure.yaw);
  const Vector3& at = figure.position;
  if (!figure.leap.aloft &&
      at.y > terrain.HeightUnder(at.x, at.y, at.z) + kOnTheGround) {
    return 0.0f;
  }
  // Steeper than a walk, at the edge of a bridge or a floating island.
  constexpr float kSteepest = 1.1f;
  const float slope =
      std::atan2(terrain.HeightUnder(at.x + x, at.y, at.z + z) -
                     terrain.HeightUnder(at.x - x, at.y, at.z - z),
                 2.0f * kHalfBody);
  return std::abs(slope) < kSteepest ? slope : 0.0f;
}

float HeightOf(const Figure& figure) {
  return (figure.monster || figure.npc) && figure.height > 0.0f ? figure.height
                                                                : 1.8f;
}

float Eased(float t) { return t * t * (3.0f - 2.0f * t); }

// Color of the arrival and leaving particles.
Color ThemeOf(const Figure& figure) {
  return figure.monster || figure.npc ? figure.color
         : figure.features && figure.features->shirt
             ? ShirtColor(*figure.features->shirt)
             : PlayerColor(figure.id);
}

}  // namespace

Renderer::Renderer(const Content& content)
    : knots_(std::make_unique<Knots>()),
      cube_shader_(LoadGlslFiles("world.vert", "world.frag")),
      character_shader_(LoadGlslFiles("instanced.vert", "instanced.frag")),
      depth_shader_(LoadGlslFiles("instanced_depth.vert", "depth.frag")),
      submerged_shader_(LoadGlslFiles("submerged.vert", "submerged.frag")),
      cell_shaders_(LoadCellShaders()),
      bark_shader_(LoadGlslFiles("bark.vert", "bark.frag")),
      parting_shader_(LoadGlslFiles("bark.vert", "parting.frag")),
      cube_(LoadModelFromMesh(Block().Upload())),
      disc_(LoadModelFromMesh(Disc().Upload())),
      spire_(LoadModelFromMesh(Spire().Upload())),
      ball_(LoadModelFromMesh(GenMeshSphere(1.0f, 8, 10))),
      rock_(LoadModelFromMesh(GenMeshSphere(0.5f, 5, 7))),
      crystal_(LoadModelFromMesh(Crystal().Upload())),
      limb_(LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 8))),
      skull_(LoadModelFromMesh(SkullFaces().Upload())),
      taper_(LoadModelFromMesh(TaperFaces().Upload())),
      abdomen_(LoadModelFromMesh(AbdomenFaces().Upload())),
      characters_(std::make_unique<Characters>(content.rig, character_shader_,
                                               content.figures)),
      cloaks_(std::make_unique<Cloaks>(content.items)),
      fx_(std::make_unique<Fx>(content.skills, content.items,
                               content.rig.leaps().dust())),
      fireworks_(std::make_unique<Fireworks>(content.fireworks)),
      sky_dome_(std::make_unique<Sky>()),
      weather_(std::make_unique<Weather>()),
      shadow_map_(std::make_unique<ShadowMap>()),
      reflections_(std::make_unique<Reflections>()),
      glow_map_(std::make_unique<GlowMap>()),
      world_(content.world),
      clockwork_(content.automatons),
      monster_bodies_(content.monsters.bodies),
      rig_(content.rig),
      tower_look_(content.campus.tower_look()) {
  UseShaders();
  Dress(content);
}

std::array<Shader, 3> Renderer::LoadCellShaders() {
  return {LoadGlslFiles("cells_instanced.vert", "cells.frag"),
          LoadGlslFiles("cells.vert", "cells.frag"),
          LoadGlslFiles("slats.vert", "slats.frag")};
}

void Renderer::UseShaders() {
  for (Model* model : {&cube_, &disc_, &spire_, &rock_, &crystal_}) {
    model->materials[0].shader = cube_shader_;
  }
  ragged_at_ = GetShaderLocation(cube_shader_, "ragged");
  for (const Shader& shader :
       {cube_shader_, character_shader_, bark_shader_, parting_shader_}) {
    shadow_map_->Shade(shader, 0.0f);
    glow_map_->Shade(shader);
  }
}

void Renderer::Reload(const Content& content) {
  characters_ = std::make_unique<Characters>(content.rig, character_shader_,
                                             content.figures);
  cloaks_ = std::make_unique<Cloaks>(content.items);
  fx_ = std::make_unique<Fx>(content.skills, content.items,
                             content.rig.leaps().dust());
  fireworks_ = std::make_unique<Fireworks>(content.fireworks);
  monsters_.clear();
  limbs_.Forget();
  npc_looks_.clear();
  pet_looks_.clear();
  mount_looks_.clear();
  saddled_.clear();
  world_ = content.world;
  clockwork_ = content.automatons;
  monster_bodies_ = content.monsters.bodies;
  rig_ = content.rig;
  tower_look_ = content.campus.tower_look();
  Dress(content);
}

void Renderer::Reshade(const Content& content) {
  UnloadShader(cube_shader_);
  UnloadShader(character_shader_);
  UnloadShader(depth_shader_);
  UnloadShader(submerged_shader_);
  UnloadShader(bark_shader_);
  UnloadShader(parting_shader_);
  for (const Shader& shader : cell_shaders_) {
    UnloadShader(shader);
  }
  cell_shaders_ = LoadCellShaders();
  cube_shader_ = LoadGlslFiles("world.vert", "world.frag");
  character_shader_ = LoadGlslFiles("instanced.vert", "instanced.frag");
  depth_shader_ = LoadGlslFiles("instanced_depth.vert", "depth.frag");
  submerged_shader_ = LoadGlslFiles("submerged.vert", "submerged.frag");
  bark_shader_ = LoadGlslFiles("bark.vert", "bark.frag");
  parting_shader_ = LoadGlslFiles("bark.vert", "parting.frag");
  UseShaders();
  sky_dome_->Reshade();
  weather_->Reshade();
  glow_map_->Reshade();
  Reload(content);
  const bool gated = !knots_->all().empty();
  knots_ = std::make_unique<Knots>();
  if (terrain_) {
    set_terrain(*terrain_, land_);
  }
  if (gated) {
    set_gates();
  }
}

void Renderer::Dress(const Content& content) {
  for (const auto& [id, item] : content.items.by_id) {
    characters_->Hold(id, item.look());
    characters_->Wear(id, item.look(), item.equip().slot());
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    characters_->Learn(id, skill.look());
  }
  for (const auto& [id, skill] : content.skills.designs) {
    characters_->Learn(id, skill.look());
  }
  for (const auto& [id, emote] : content.emotes) {
    characters_->LearnEmote(emote);
  }
  // Built per kind, even for a shared body. Towers and spiders have none.
  for (const auto& [id, kind] : content.monsters.kinds) {
    const monsters::Look& look = kind.look();
    const auto body = content.monsters.bodies.find(look.body());
    if (look.tower() || body == content.monsters.bodies.end()) {
      continue;
    }
    const auto rig = content.monsters.rigs.find(body->second.rig());
    const rig::Rig& own =
        rig != content.monsters.rigs.end() ? rig->second : content.rig;
    auto looks = std::make_unique<Characters>(
        look.hunch() > 0.0f ? Hunched(own, look.hunch()) : own, body->second,
        look.height(), character_shader_);
    // m/s. The players' speed is the default.
    const monsters::Fight& fight = kind.fight();
    looks->MoveAt(fight.walk_speed() > 0.0f ? fight.walk_speed()
                                            : content.rig.walk().speed(),
                  fight.run_speed() > 0.0f ? fight.run_speed()
                                           : content.rig.run().speed());
    items::Weapon weapon;
    const auto held = content.items.by_id.find(look.holds());
    if (held != content.items.by_id.end()) {
      looks->Arm(held->first, held->second.look());
      weapon = held->second.weapon();
    }
    const auto swing = content.skills.by_id.find(look.swing());
    if (swing != content.skills.by_id.end()) {
      looks->SwingWith(swing->second, kind.fight(), weapon);
    }
    if (!body->second.pieces().empty()) {
      looks->Loosen(body->second);
      limbs_.Learn(id, LimbsOf(body->second, *looks),
                   body->second.falls_apart());
    }
    monsters_[id] = std::move(looks);
  }
  for (const auto& [id, kind] : content.npcs.kinds) {
    const npcs::Look& look = kind.look();
    if (auto looks = LooksOf(content, look.body(), look.height())) {
      looks->MoveAt(kWalkSpeed, kRunSpeed);
      npc_looks_[id] = std::move(looks);
    }
  }
  for (const auto& [id, item] : content.items.by_id) {
    const items::Pet& pet = item.look().pet();
    if (auto looks = LooksOf(content, pet.body(), pet.height(), true)) {
      looks->MoveAt(kWalkSpeed, kRunSpeed);
      pet_looks_[id] = std::move(looks);
    }
    const items::Mount& mount = item.mount();
    if (auto looks = LooksOf(content, mount.body(), mount.height())) {
      looks->MoveAt(mount.walk(), mount.run());
      mount_looks_[id] = std::move(looks);
    }
  }
  drop_models_ = std::make_unique<DropModels>(
      content.items, [this](uint32_t item) { return FacesOf(item); },
      cube_shader_);
}

std::unique_ptr<Characters> Renderer::LooksOf(const Content& content,
                                              const std::string& body,
                                              float height, bool heels) const {
  const auto found = content.monsters.bodies.find(body);
  if (found == content.monsters.bodies.end()) {
    return nullptr;
  }
  const auto rig = content.monsters.rigs.find(found->second.rig());
  const rig::Rig& own =
      rig != content.monsters.rigs.end() ? rig->second : content.rig;
  auto looks = std::make_unique<Characters>(
      heels ? KeepingUp(own, height, kWalkSpeed, kRunSpeed) : own,
      found->second, height, character_shader_);
  return looks->size() > 0 ? std::move(looks) : nullptr;
}

// UnloadModel() keeps the shader, since models can share it.
Renderer::~Renderer() {
  UnloadTerrain();
  UnloadModel(cube_);
  UnloadModel(disc_);
  UnloadModel(spire_);
  UnloadModel(ball_);
  UnloadModel(skull_);
  UnloadModel(taper_);
  UnloadModel(abdomen_);
  UnloadModel(rock_);
  UnloadModel(crystal_);
  UnloadModel(limb_);
  UnloadShader(character_shader_);
  UnloadShader(depth_shader_);
  UnloadShader(submerged_shader_);
  UnloadShader(cube_shader_);
  UnloadShader(bark_shader_);
  UnloadShader(parting_shader_);
  for (const Shader& shader : cell_shaders_) {
    UnloadShader(shader);
  }
}

void Renderer::set_terrain(const Terrain& terrain, int land) {
  set_terrain(terrain, land, LookOf(land));
}

void Renderer::set_terrain(const Terrain& terrain, int land, const Look& look) {
  const auto built = [this](std::string_view part) {
    if (progress_) {
      progress_(part);
    }
  };
  UnloadTerrain();
  Empty();
  terrain_ = terrain;
  if (terrain.sky() != nullptr) {
    terrain_->set_drift(
        std::vector<float>(terrain.sky()->islands().size(), 0.0f));
  }
  built("the last land");
  land_ = land;
  atmosphere_ = look.atmosphere;
  weather_->set_land(*terrain_, land);
  limbs_.set_land(*terrain_);
  const Vector4 ember = ColorNormalize(GetColor(BiomeOf(land).flakes().edge()));
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "ember"), &ember,
                   SHADER_UNIFORM_VEC3);
  }
  const world::Land local = LandOf(world_, land);
  const world::Land own = LandAt(local, terrain.middle());
  Survey survey(terrain, own, land);
  const std::vector<Brook> brooks = BrooksOf(terrain, survey);
  survey.Add(brooks);
  GroundPaint paint(terrain, look, BiomeOf(land), survey);
  if (own.has_canyons()) {
    paint.AddRock(terrain, own.canyons());
  }
  built("ground colors");
  if (!BiomeOf(land).plants().empty()) {
    undergrowth_ = std::make_unique<Undergrowth>(terrain, survey, BiomeOf(land),
                                                 own.town());
  }
  const std::span<const Planted> planted =
      undergrowth_ ? std::span(undergrowth_->plants())
                   : std::span<const Planted>();
  built("undergrowth");
  const std::vector<Placed> placed = PlaceBuildings(terrain, own.town());
  Townscape town = RaiseTown(terrain, placed, own.town());
  std::vector<HungDoor> doors;
  std::vector<StillLight> still;
  for (const Raised& piece : town.pieces) {
    std::ranges::copy(piece.parts.lights, std::back_inserter(still));
    std::ranges::copy(piece.parts.doors, std::back_inserter(doors));
  }
  const Lamplight lamplight(town.pieces, still);
  if (own.has_canyons()) {
    std::ranges::move(StrongholdFlags(terrain, own.canyons()),
                      std::back_inserter(town.movers));
  }
  doors_ = std::make_unique<Doors>(std::move(doors), lamplight, cube_shader_);
  CrossingScene crossing = RaiseCrossing(terrain, own);
  std::ranges::move(crossing.pieces, std::back_inserter(town.pieces));
  std::ranges::move(CourtTrees(local, terrain.middle(), look.trees),
                    std::back_inserter(town.pieces));
  flames_ = std::move(crossing.flames);
  if (own.has_canyons()) {
    std::ranges::move(
        FireFlames(FiresOf(terrain, own.canyons()), own.canyons().fires()),
        std::back_inserter(flames_));
  }
  flame_lights_ = FlameLights(flames_);
  built("buildings");
  Scenery scenery =
      LoadChunks(terrain, look, paint, own, land, BiomeOf(land), planted,
                 placed, town.pieces, brooks, lamplight, cube_shader_);
  chunks_ = std::move(scenery.chunks);
  trunks_ = std::move(scenery.trunks);
  built("chunks");
  std::vector<Mesh> meshes;
  meshes.reserve(chunks_.size());
  for (const Chunk& chunk : chunks_) {
    meshes.push_back(chunk.model.meshes[0]);
  }
  ground_map_ = std::make_unique<GroundMap>(terrain, meshes);
  window_lights_ = WindowLights(meshes);
  // Town windows are among the static lights already.
  std::erase_if(window_lights_, [&](const PointLight& light) {
    return lamplight.Touches({light.at, light.at});
  });
  FreeCopies(chunks_);
  built("ground map");
  panes_ = std::make_unique<Panes>(terrain, own);
  if (local.has_castle()) {
    castle_ = std::make_unique<Castle>(local.castle(), terrain.middle(), look);
    std::vector<Ray> spouts;
    spouts.reserve(castle_->spouts().size());
    for (const Spout& spout : castle_->spouts()) {
      spouts.push_back({spout.at, spout.way});
    }
    weather_->set_spouts(std::move(spouts));
    shadow_map_->Shade(castle_->shader(), 0.0f);
  }
  built("castle");
  sea_ = std::make_unique<Sea>(terrain, look);
  thrown_ = std::make_unique<Splashes>(look.sea, own.liquid().has_burn(),
                                       cube_shader_);
  blaze_ = std::make_unique<Blaze>(cube_shader_);
  shadow_map_->Shade(sea_->shader(), 0.0f);
  falls_ = std::make_unique<Falls>(terrain, look, brooks);
  shadow_map_->Shade(falls_->shader(), 0.0f);
  if (const FountainWater water = WaterOf(placed); !water.pools.empty()) {
    spills_ = std::make_unique<Spills>(water, look.sea);
  }
  fountains_.clear();
  for (const Placed& building : placed) {
    if (building.building.has_fountain()) {
      fountains_.push_back(
          building.frame.At(0.0f, building.building.fountain().rim(), 0.0f));
    }
  }
  weather_->set_falls(falls_->plunges());
  fall_light_.reset();
  if (look.sea.seam_glow > 0.0f) {
    const Vector4 seam = ColorNormalize(look.sea.seam);
    fall_light_ = {seam.x * 2.4f, seam.y * 2.4f, seam.z * 2.4f};
  }
  fish_ = std::make_unique<Fish>(terrain, BiomeOf(land).shoals(), cube_shader_);
  lilies_ = std::make_unique<Lilies>(terrain, own.lake(), look, cube_shader_);
  built("water");
  if (terrain_->sky() != nullptr) {
    sky_land_ = std::make_unique<SkyLand>(*terrain_->sky(), look, own,
                                          BiomeOf(land), cube_shader_);
    far_land_ = std::make_unique<FarLand>(
        terrain, Soil(terrain, paint, Paved(own), EarthOf(look)), chunks_,
        cube_shader_);
    for (Chunk& chunk : chunks_) {
      chunk.sketches = {};
    }
    low_clouds_ = std::make_unique<LowClouds>(terrain);
  }
  built("floating islands");
  sky_dome_->Gather(terrain.seed(), terrain.shape().sky_islands);
  if (const world::Turf& turf = BiomeOf(land).turf(); turf.cover() > 0.0f) {
    grass_ = std::make_unique<Grass>(terrain, paint, turf, own, land, brooks);
  }
  built("grass");
  if (!BiomeOf(land).flyers().empty()) {
    flocks_ = std::make_unique<Flocks>(terrain, survey, planted, BiomeOf(land),
                                       cube_shader_);
  }
  lanterns_ = RoadLanterns(terrain, own);
  std::ranges::copy(BridgeLanterns(terrain, own),
                    std::back_inserter(lanterns_));
  lighthouses_.clear();
  for (const world::Landmark& landmark : own.landmarks()) {
    if (landmark.has_lighthouse()) {
      lighthouses_.push_back(
          {.at = LampOf(terrain, landmark),
           .light = ColorOf(landmark.lighthouse().light(), 255)});
    }
  }
  campfires_ = CampfireSpots(terrain, own.town());
  stones_ = CampfireCubes(campfires_);
  bulks_ = BulksOf(terrain, placed);
  std::ranges::copy(WallBulks(terrain), std::back_inserter(bulks_));
  std::ranges::copy(crossing.bulks, std::back_inserter(bulks_));
  land_bulks_ = bulks_.size();
  std::vector<Sight> sights;
  town_lights_.clear();
  for (const StillLight& light : still) {
    if (light.walls_alone) {
      continue;
    }
    sights.push_back(lamplight.SightFrom(light.at, light.reach));
    constexpr float kGlow = 1.3f;
    const float glow = kGlow * light.strength;
    town_lights_.push_back({.at = light.at,
                            .color = {glow, 0.62f * glow, 0.28f * glow},
                            .reach = light.reach,
                            .painted = true,
                            .sight = static_cast<int>(sights.size())});
  }
  fires_.clear();
  for (const Vector3& fire : campfires_) {
    // Dimmer in a town, which has other lights. Benches block part of it.
    const bool in_town = lamplight.Touches({fire, fire});
    PointLight light = FireLight(fire, in_town);
    if (in_town) {
      sights.push_back(lamplight.SightFrom(Vector3Add(fire, {0.0f, 1.3f, 0.0f}),
                                           light.reach));
      light.sight = static_cast<int>(sights.size());
    }
    fires_.push_back(light);
  }
  glow_map_->set_sights(sights);
  chimneys_ = std::move(town.chimneys);
  movers_ = std::make_unique<Movers>(std::move(town.movers), cube_shader_);
  std::vector<Placed> machines = placed;
  if (own.has_castle()) {
    std::ranges::move(AutomatonsOf(own.castle()), std::back_inserter(machines));
  }
  automatons_ =
      std::make_unique<Automatons>(clockwork_, rig_, monster_bodies_, machines);
  built("lights and movers");
}

void Renderer::Empty() {
  figures_.clear();
  leaving_.clear();
  arriving_.clear();
  saddled_.clear();
  swallowed_.clear();
  knots_->Clear();
  tower_magic_.Clear();
  fireworks_->Clear();
  new_land_ = true;
  wake_ = Wake{};
  blend_.Reset();
}

std::vector<Playing> Renderer::playing() const {
  std::vector<Playing> playing;
  if (automatons_) {
    playing = automatons_->playing();
  }
  for (const Vector3& fountain : fountains_) {
    playing.push_back({.name = "fountain", .at = fountain, .seconds = clock_});
  }
  return playing;
}

const std::vector<Plunge>& Renderer::plunges() const {
  static const std::vector<Plunge> kNone;
  return falls_ ? falls_->plunges() : kNone;
}

void Renderer::set_figures(std::vector<Figure> figures) {
  std::map<uint64_t, const Figure*> now;
  for (const Figure& figure : figures) {
    now[Who(figure)] = &figure;
  }
  for (const Figure& figure : figures_) {
    const auto found = now.find(Who(figure));
    if (found == now.end() && !figure.monster && !figure.npc &&
        figure.dissolve < 1.0f) {
      leaving_.push_back(figure);
      if (figure.dissolve <= 0.0f && !Swallow(figure)) {
        Scatter(figure);
      }
    } else if (found != now.end() && figure.dissolve <= 0.0f &&
               found->second->dissolve > 0.0f) {
      Scatter(*found->second);
    }
  }
  for (Figure& figure : figures) {
    Pull(figure);
  }
  Arrive(figures);
  for (const Figure& figure : figures) {
    if (!figure.tower) {
      wake_.Stir(Who(figure), figure.position.x, figure.position.z,
                 figure.swim == Swim::kUnder
                     ? 0.0f
                     : Terrain::kSeaLevel - figure.position.y,
                 clock_, figure.swim == Swim::kSurface);
      if (figure.leap.down <= 0.0f && figure.position.y < Terrain::kSeaLevel) {
        const float hard = std::lerp(kSmallSplash, 1.0f, figure.leap.impact);
        wake_.Splash(figure.position.x, figure.position.z, hard, clock_);
        if (thrown_ && figure.swim == Swim::kNone) {
          thrown_->Throw(figure.position, 0.6f * hard);
        }
      }
    }
  }
  if (falls_ && clock_ - splashed_ >= kSplashing) {
    splashed_ = clock_;
    ++splashes_;
    for (const Plunge& plunge : falls_->plunges()) {
      if (plunge.at.y > Terrain::kSeaLevel) {
        continue;
      }
      const float across =
          2.0f * std::fmod(0.618034f * static_cast<float>(splashes_), 1.0f) -
          1.0f;
      const Vector3 at =
          Vector3Add(plunge.at, Vector3Scale(plunge.across, 0.8f * across));
      wake_.Splash(at.x, at.z, 0.45f, clock_);
    }
  }
  if (thrown_) {
    thrown_->Follow(figures);
  }
  if (terrain_) {
    Float(*terrain_, figures);
  }
  wake_.Settle(clock_, camera_.position.x, camera_.position.z);
  if (terrain_) {
    for (Figure& figure : figures) {
      figure.position.y += LiftAt(figure.position);
      figure.slope = SlopeUnder(figure, *terrain_) + figure.leap.tilt;
    }
  }
  mounts_.clear();
  saddles_.clear();
  for (Figure& figure : figures) {
    Ride(figure);
  }
  Dismount();
  figures_ = std::move(figures);
}

void Renderer::Float(const Terrain& terrain,
                     std::vector<Figure>& figures) const {
  const Liquid sea = LookOf(land_).sea;
  for (Figure& figure : figures) {
    if (figure.afloat > 0.0f) {
      const float share = figure.afloat * std::exp(1.5f * figure.elevation);
      const Vector3& at = figure.position;
      const Vector3 wave = WaterAt(terrain, sea, at.x, at.z, clock_);
      figure.water = {wave.x, wave.y - wave.x * at.x - wave.z * at.z, wave.z};
      figure.position.y += share * wave.y;
    }
  }
}

uint32_t Renderer::MountOf(const Figure& rider) const {
  if (rider.to == protocol::MOTION_DEAD) {
    return 0;
  }
  const auto worn = std::ranges::find_if(rider.wearing, [this](uint32_t item) {
    return mount_looks_.contains(item);
  });
  return worn == rider.wearing.end() ? 0 : *worn;
}

void Renderer::Ride(Figure& rider) {
  const uint64_t who = Who(rider);
  const uint32_t item = MountOf(rider);
  auto saddled = saddled_.find(who);
  if (item == 0) {
    if (saddled == saddled_.end()) {
      return;
    }
    Saddled& last = saddled->second;
    const float off = (clock_ - last.left.value_or(clock_)) / kGettingOff;
    if (off < 1.0f && rider.to != protocol::MOTION_DEAD) {
      Figure under = last.mount;
      under.position = rider.position;
      under.yaw = rider.yaw;
      Seat(rider, last.item, under, 1.0f - Eased(off));
    }
    return;
  }
  if (saddled == saddled_.end() || saddled->second.item != item ||
      saddled->second.left) {
    // Riders who come into view are in the saddle already.
    const bool known = std::ranges::contains(figures_, who, Who);
    saddled = saddled_
                  .insert_or_assign(
                      who, Saddled{.item = item,
                                   .since = known ? clock_ : clock_ - kMounted})
                  .first;
    if (known && Vector3Distance(rider.position, camera_.target) < kNearBy) {
      weather_->Gather(rider.position, kMountWide, kMountTall, ThemeOf(rider));
    }
  }
  Saddled& own = saddled->second;
  own.seen = true;
  const float formed = clock_ - own.since - kGathering;
  if (formed <= 0.0f) {
    return;
  }
  // In the saddle until the mount is gone.
  rider.afloat = 0.0f;
  rider.position.y += std::max(rider.depth - kMountSwims, 0.0f);
  rider.slope =
      std::lerp(rider.slope, kNoseUp,
                std::clamp(1.6f * rider.depth / kMountSwims, 0.0f, 1.0f));
  own.mount = rider;
  own.mount.dissolve =
      std::max(rider.dissolve, 1.0f - std::min(formed / kMountForming, 1.0f));
  mounts_.emplace_back(item, own.mount);
  if (formed > kGettingOnFrom) {
    Seat(rider, item, own.mount,
         Eased(std::min((formed - kGettingOnFrom) / kGettingOn, 1.0f)));
  }
}

void Renderer::Seat(Figure& rider, uint32_t item, const Figure& mount,
                    float seated) {
  const Characters& looks = *mount_looks_.at(item);
  const Torso back = looks.TorsoOf(mount);
  if (seated >= 1.0f) {
    const float barrel = looks.winged() ? kWingedBarrel : kBarrel;
    const float below = looks.winged() ? kWingedBelow : kBarrelBelow;
    const Vector3 lower{0.0f, kBarrel - below - barrel, 0.0f};
    saddles_[Who(rider)] = {back.hips + lower, back.neck + lower, barrel};
  }
  const Vector3 seat = Vector3Lerp(back.hips, back.neck, 0.45f);
  rider.riding = true;
  rider.seated = seated;
  const Vector3 hips = characters_->TorsoOf(rider).hips;
  const Vector3 up{0.0f, kSaddle, 0.0f};
  rider.position = rider.position + Vector3Scale(seat - hips + up, seated);
  // Over its back.
  rider.position.y += kSwingOver * std::sin(PI * seated);
}

void Renderer::Dismount() {
  for (auto& [who, last] : saddled_) {
    if (!last.seen && !last.left) {
      last.left = clock_;
      if (last.mount.dissolve <= 0.0f) {
        weather_->Scatter(last.mount.position, kMountWide, kMountTall,
                          ThemeOf(last.mount));
      }
    }
    if (last.left) {
      Figure mount = last.mount;
      mount.dissolve += (clock_ - *last.left) / Animator::kCrumble;
      if (mount.dissolve < 1.0f) {
        mounts_.emplace_back(last.item, mount);
      }
    }
    last.seen = false;
  }
  std::erase_if(saddled_, [this](const auto& entry) {
    const std::optional<float>& left = entry.second.left;
    return left && clock_ - *left > Animator::kCrumble;
  });
}

void Renderer::set_telegraphs(std::map<uint32_t, Telegraph> telegraphs) {
  std::erase_if(impacts_, [this](const auto& impact) {
    return clock_ - impact.second > kImpactTime;
  });
  // A telegraph that is gone or restarted has landed, unless the monster died.
  for (const auto& [monster, telegraph] : telegraphs_) {
    const auto now = telegraphs.find(monster);
    const bool next =
        now != telegraphs.end() && now->second.left > telegraph.left;
    if ((now != telegraphs.end() && !next) ||
        telegraph.left > Telegraphs::kLate) {
      continue;
    }
    const auto alive = std::ranges::find_if(figures_, [&](const Figure& f) {
      return f.monster && f.id == monster && f.to != protocol::MOTION_DEAD;
    });
    if (alive == figures_.end()) {
      continue;
    }
    impacts_.emplace_back(telegraph, clock_);
    const monsters::Skill& skill = telegraph.skill;
    constexpr float kBeside = 2.0f;
    if (alive->phase > 0 && std::hypot(telegraph.at.x - camera_.target.x,
                                       telegraph.at.z - camera_.target.z) <
                                skill.size() + kBeside) {
      Jolt(0.5f);
    }
    const float reach =
        skill.shape() == monsters::CONE ? skill.size() / 2.0f : 0.0f;
    const Vector3 middle = {telegraph.at.x + reach * std::sin(telegraph.yaw),
                            terrain_
                                ? terrain_->Height({.x = telegraph.at.x,
                                                    .z = telegraph.at.z,
                                                    .storey = telegraph.storey})
                                : 0.0f,
                            telegraph.at.z + reach * std::cos(telegraph.yaw)};
    weather_->Scatter(middle, 0.45f * skill.size(), 0.6f,
                      GetColor(skill.color()));
  }
  telegraphs_ = std::move(telegraphs);
  for (Figure& figure : figures_) {
    if (const auto cast = telegraphs_.find(figure.id);
        figure.monster && cast != telegraphs_.end()) {
      figure.flash = std::max(figure.flash, kWindUp * cast->second.Filled());
    }
  }
}

void Renderer::Jolt(float strength) {
  if (strength >= jolt()) {
    jolt_ = std::clamp(strength, 0.0f, 1.0f);
    jolted_at_ = clock_;
  }
}

float Renderer::jolt() const {
  const float left = 1.0f - (clock_ - jolted_at_) / kJoltTime;
  return left > 0.0f ? jolt_ * left * left : 0.0f;
}

void Renderer::Arrive(std::vector<Figure>& figures) {
  if (!arrivals_ || figures.empty()) {
    return;
  }
  std::map<uint64_t, float> before;
  for (const Figure& figure : figures_) {
    before[Who(figure)] = figure.dissolve;
  }
  for (Figure& figure : figures) {
    const uint64_t who = Who(figure);
    const auto was = before.find(who);
    const bool alive = figure.dissolve <= 0.0f && !figure.npc;
    // Beyond kNearBy the figure walked into view.
    const bool came =
        was == before.end()
            ? !figure.monster &&
                  (figure.you ||
                   (!new_land_ &&
                    Vector3Distance(figure.position, camera_.target) < kNearBy))
            : was->second >= 1.0f && !arriving_.contains(who);
    if (alive && came) {
      arriving_[who] = 0.0f;
    }
    const auto forming = arriving_.find(who);
    if (forming == arriving_.end()) {
      continue;
    }
    // Wait until the loading screen has faded.
    if (forming->second == 0.0f && clear_ > kSeen) {
      weather_->Gather(figure.position, 0.17f * HeightOf(figure),
                       HeightOf(figure), ThemeOf(figure));
      forming->second = 1e-3f;
    }
    figure.dissolve = std::max(
        figure.dissolve,
        1.0f - Clamp((forming->second - kGathering) / kForming, 0.0f, 1.0f));
    if (forming->second >= kGathering + kForming) {
      arriving_.erase(forming);
    }
  }
  new_land_ = false;
}

void Renderer::Scatter(const Figure& figure) {
  const float height = HeightOf(figure);
  const Color theme = ThemeOf(figure);
  if (figure.to != protocol::MOTION_DEAD) {
    weather_->Scatter(figure.position, 0.17f * height, height, theme);
    return;
  }
  const Vector3 ahead = {std::sin(figure.yaw), 0.0f, std::cos(figure.yaw)};
  weather_->Scatter(
      Vector3Subtract(figure.position, Vector3Scale(ahead, 0.15f * height)),
      0.3f * height, 0.7f * height, theme);
}

void Renderer::set_gates() {
  if (terrain_) {
    cubes_ = GateCubes(*terrain_, land_);
    knots_->Hang(*terrain_, land_);
  }
}

void Renderer::set_swallowed(bool swallowed) {
  const auto you = std::ranges::find_if(figures_, &Figure::you);
  if (you == figures_.end() || swallowed_.contains(Who(*you)) == swallowed) {
    return;
  }
  if (swallowed) {
    Swallow(*you);
  } else {
    swallowed_.erase(Who(*you));
  }
}

bool Renderer::Swallow(const Figure& figure) {
  const Knot* knot =
      knots_->Swallow(figure.position, kPassageReach + kPassageLead);
  if (knot == nullptr) {
    return false;
  }
  swallowed_[Who(figure)] = {.knot = knot->at, .from = figure.position};
  const float height = HeightOf(figure);
  weather_->Gather(Vector3Subtract(knot->at, {0.0f, 0.5f * height, 0.0f}),
                   0.17f * height, height, ThemeOf(figure));
  return true;
}

void Renderer::Pull(Figure& figure) const {
  const auto into = swallowed_.find(Who(figure));
  if (into == swallowed_.end()) {
    return;
  }
  const auto& [knot, from, seconds] = into->second;
  const float drawn = Knots::Drawn(seconds);
  figure.position = Knots::Path(knot, from, drawn);
  figure.dissolve = std::max(figure.dissolve, drawn * drawn);
}

void Renderer::AnimateFigures(float seconds) {
  fx_->Update(figures_, seconds);
  fireworks_->Update(seconds);
  contacts_ = fx_->TakeContacts();
  reactions_.Update(seconds);
  reactions_.Apply(figures_);
  fx_->Hold(figures_);
  held_poses_.Apply(figures_, seconds);
  for (const auto& [at, reach] : fx_->TakeShocks()) {
    // Ripples on water, particles on land.
    if (terrain_ && terrain_->Height(at.x, at.z) < Terrain::kSeaLevel + 0.3f) {
      wake_.Splash(at.x, at.z, std::min(0.2f * reach, 1.0f), clock_);
    } else {
      weather_->Scatter(at, 0.4f * reach, 0.5f);
    }
  }
  spiders_.Update(figures_, seconds, terrain_ ? &*terrain_ : nullptr);
  limbs_.Update(
      figures_,
      [this](const Figure& figure, int bone) {
        return monsters_.at(figure.kind)->BoneAt(figure, bone);
      },
      seconds);
  for (const Limbs::Crumb& crumb : limbs_.crumbled()) {
    weather_->Scatter(crumb.at, crumb.reach, crumb.reach, crumb.color,
                      kLimbFlakes);
  }
}

uint32_t Renderer::PetWornBy(const Figure& owner) const {
  const auto worn = std::ranges::find_if(owner.wearing, [this](uint32_t item) {
    return pet_looks_.contains(item);
  });
  return worn == owner.wearing.end() ? 0 : *worn;
}

const Figure* Renderer::PetOf(uint32_t player) const {
  const auto found = pets_.find(Who(Figure{.id = player}));
  return found == pets_.end() || found->second.item == 0 ||
                 found->second.figure.dissolve >= 1.0f
             ? nullptr
             : &found->second.figure;
}

void Renderer::MovePets(float seconds) {
  std::map<uint64_t, Pet> pets;
  for (Figure& owner : figures_) {
    if (owner.monster) {
      continue;
    }
    const uint64_t who = Who(owner);
    const auto was = pets_.find(who);
    // Players who come into view have their pet with them already.
    const bool known = was != pets_.end();
    Pet pet = known ? std::move(was->second) : Pet{};
    const bool flies =
        owner.leap.aloft && (pet.item == 0 || owner.leap.wings > kCarried);
    const bool stays = !flies && PetWades(pet.item != 0, DepthBy(owner, pet));
    const uint32_t item = stays ? PetWornBy(owner) : 0;
    const auto petals = [this, &pet, &owner](bool gather) {
      if (Vector3Distance(pet.figure.position, camera_.target) >= kNearBy) {
        return;
      }
      if (gather) {
        weather_->Gather(pet.figure.position, kPetWide, kPetTall,
                         ThemeOf(owner));
      } else {
        weather_->Scatter(pet.figure.position, kPetWide, kPetTall,
                          ThemeOf(owner));
      }
    };
    if (pet.left && clock_ - *pet.left > Animator::kCrumble) {
      pet = Pet{};
    }
    if (pet.item == 0 && item != 0) {
      pet = {.item = item, .since = known ? clock_ : clock_ - kMounted};
      Follow(pet.figure, owner, 0.0f);
      if (known) {
        petals(true);
      }
    } else if (pet.item != item && !pet.left) {
      pet.left = clock_;
      if (pet.figure.dissolve < 1.0f) {
        petals(false);
      }
    }
    if (pet.left) {
      pet.figure.dissolve += seconds / Animator::kCrumble;
    } else if (pet.item != 0) {
      const float formed = clock_ - pet.since - kGathering;
      if (formed > 0.0f) {
        Follow(pet.figure, owner, seconds);
      }
      pet.figure.dissolve = std::max(
          owner.dissolve, 1.0f - Clamp(formed / kMountForming, 0.0f, 1.0f));
      SendHearts(pet);
    }
    if (pet.item != 0) {
      pet.turned = TurnToPet(owner, pet.figure, pet.turned, seconds);
      owner.yaw += pet.turned;
    }
    pets.emplace(who, std::move(pet));
  }
  pets_ = std::move(pets);
}

void Renderer::SendHearts(Pet& pet) {
  // Seconds from the first stroke.
  constexpr float kFirst = 0.7f;
  constexpr float kApart = 0.32f;
  constexpr int kMost = 6;
  if (!pet.figure.petted) {
    pet.hearts = 0;
    return;
  }
  if (pet.hearts >= kMost ||
      pet.figure.to_time < kFirst + kApart * static_cast<float>(pet.hearts)) {
    return;
  }
  ++pet.hearts;
  const float height = pet_looks_.at(pet.item)->height();
  weather_->Heart(
      Vector3Add(pet.figure.position, {0.0f, 1.05f * height, 0.0f}));
}

float Renderer::DepthBy(const Figure& owner, const Pet& pet) const {
  if (!terrain_) {
    return 0.0f;
  }
  const auto depth = [this, &owner](Vector3 at) {
    return terrain_->Depth({.x = at.x, .z = at.z, .storey = owner.storey});
  };
  return std::max(depth(owner.position),
                  depth(pet.item != 0 ? pet.figure.position : HeelOf(owner)));
}

void Renderer::Follow(Figure& pet, const Figure& owner, float seconds) const {
  Heel(pet, owner, seconds);
  pet.position.y = owner.position.y;
  if (terrain_ && (owner.riding || owner.elevation > 0.0f ||
                   owner.position.y <= terrain_->HeightUnder(owner.position.x,
                                                             owner.position.y,
                                                             owner.position.z) +
                                           kOnTheGround)) {
    pet.position.y =
        terrain_->HeightUnder(pet.position.x, owner.position.y, pet.position.z);
  }
  pet.position.y += HopAfter(owner.leap);
}

void Renderer::ComeAndGo(float seconds) {
  for (auto& [who, swallowed] : swallowed_) {
    swallowed.seconds += seconds;
  }
  std::erase_if(swallowed_, [](const auto& entry) {
    return entry.second.seconds > 10.0f * Knots::kSwallow;
  });
  for (Figure& figure : leaving_) {
    if (swallowed_.contains(Who(figure))) {
      Pull(figure);
    } else {
      figure.dissolve += seconds / Animator::kCrumble;
    }
  }
  for (auto& [who, age] : arriving_) {
    age += age > 0.0f ? seconds : 0.0f;
  }
  std::erase_if(arriving_, [](const auto& entry) {
    return entry.second > 2.0f * (kGathering + kForming);
  });
  std::erase_if(leaving_,
                [](const Figure& figure) { return figure.dissolve >= 1.0f; });
}

void Renderer::FollowIndoors(float seconds) {
  // Smoothed over about half a second.
  const std::optional<Vector2> storey = castle_->StoreyAt(camera_.target);
  const float inside = storey ? 1.0f : 0.0f;
  const float share = 1.0f - std::exp(-6.0f * seconds);
  if (storey) {
    storey_ = indoors_ < 0.05f ? *storey : Vector2Lerp(storey_, *storey, share);
  }
  indoors_ += (inside - indoors_) * share;
  torchlit_ += (castle_->Torchlit(camera_.target) - torchlit_) * share;
}

void Renderer::AnimateWater(float seconds) {
  if (thrown_ && terrain_) {
    const auto surface = [this, sea = LookOf(land_).sea](float x, float z) {
      return Terrain::kSeaLevel + WaterAt(*terrain_, sea, x, z, clock_).y;
    };
    thrown_->Update(seconds, surface);
    blaze_->Update(figures_, camera_, surface, seconds);
  }
  if (fish_ && terrain_) {
    fish_->Update(seconds, *terrain_, camera_.position, figures_);
  }
  if (lilies_ && terrain_) {
    lilies_->Update(seconds, clock_, *terrain_, camera_.position, figures_,
                    wake_.ripples());
  }
}

void Renderer::UpdateWeather(float seconds) {
  if (sky_) {
    blend_.Update(seconds, *sky_);
  }
  // Noon if the day and night cycle is off.
  protocol::Sky shown = sky_ ? blend_.falling() : protocol::Sky();
  if (!sky_ || !showing_.day_night) {
    shown.set_day(0.5f);
  }
  weather_->Update(seconds, shown, sky_.has_value() && showing_.weather,
                   camera_);
  shown_ = std::move(shown);
}

void Renderer::MoveDoors(float seconds) {
  std::vector<Passer> passers;
  for (const Figure& figure : figures_) {
    if (figure.to != protocol::MOTION_DEAD) {
      passers.push_back(
          {.at = figure.position,
           .opens = !figure.monster &&
                    (!figure.npc || figure.to == protocol::MOTION_WALK)});
    }
  }
  doors_->Update(passers, seconds);
}

void Renderer::AnimateScenery(float seconds) {
  if (doors_) {
    MoveDoors(seconds);
  }
  if (movers_) {
    movers_->Update(seconds, {shown_.wind_x(), shown_.wind_z()}, shown_.day());
  }
  if (automatons_) {
    automatons_->Update(wall_clock_.value_or(clock_), shown_.day(),
                        camera_.position);
  }
  cloaks_->Update(figures_, *characters_, saddles_, camera_,
                  {shown_.wind_x(), 0, shown_.wind_z()}, seconds);
  if (grass_) {
    grass_->Update(seconds, {shown_.wind_x(), shown_.wind_z()},
                   {camera_.target.x, camera_.target.z}, Feet());
  }
  if (terrain_) {
    blight_.Update(seconds, *terrain_, blighted_,
                   [this, &terrain = *terrain_](float x, float z) {
                     return GroundUnder(terrain, x, z);
                   });
  }
  if (undergrowth_) {
    undergrowth_->Update(seconds, {shown_.wind_x(), shown_.wind_z()});
  }
  if (sky_land_ && terrain_) {
    sky_land_->Update(seconds, {shown_.wind_x(), shown_.wind_z()},
                      {camera_.target.x, camera_.target.z}, Feet());
    terrain_->set_drift(sky_land_->Lifts());
  }
}

void Renderer::UpdateAtmosphere(float seconds) {
  const Look look = LookOf(land_);
  atmosphere_ =
      sky_ ? AtmosphereUnder(land_, blend_.coming(), showing_, blend_.going())
           : look.atmosphere;
  atmosphere_.wetness = weather_->wetness();
  // Wall clock, as for the server's days.
  atmosphere_.moon_phase =
      MoonPhase(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count());
  if (adjust_) {
    adjust_(atmosphere_);
  }
  const bool turns =
      sky_.has_value() && showing_.day_night && BiomeOf(land_).has_night();
  const float dark = turns ? Darkness(shown_.day()) : 0.0f;
  Paint(atmosphere_, BiomeOf(land_), dark);
  if (flocks_ && terrain_) {
    flocks_->Update(seconds, *terrain_, camera_.position, dark, figures_);
  }
  if (!soft_light_) {
    atmosphere_.haze = 0.0f;
  } else if (look.sea.emission > 0.0f) {
    constexpr float kSeaGlow = 0.5f;
    const float glow = kSeaGlow * look.sea.emission;
    atmosphere_.sea_glow = {
        glow * static_cast<float>(look.sea.shallow.r) / 255.0f,
        glow * static_cast<float>(look.sea.shallow.g) / 255.0f,
        glow * static_cast<float>(look.sea.shallow.b) / 255.0f};
  }
  const world::Biome& biome = BiomeOf(land_);
  if (biome.has_winter()) {
    const Color snow = GetColor(biome.winter().snow());
    atmosphere_.snowed = {static_cast<float>(snow.r) / 255.0f,
                          static_cast<float>(snow.g) / 255.0f,
                          static_cast<float>(snow.b) / 255.0f,
                          biome.winter().crowns()};
  }
  const bool rainy = showing_.weather && !biome.has_winter() &&
                     (shown_.weather() == protocol::WEATHER_RAIN ||
                      shown_.weather() == protocol::WEATHER_STORM);
  atmosphere_.raining = rainy ? shown_.strength() : 0.0f;
  if (turns && atmosphere_.moon <= 0.0f) {
    atmosphere_.rainbow =
        Rainbow(atmosphere_.wetness, atmosphere_.raining, atmosphere_.sun[1]);
  }
}

void Renderer::Animate(float seconds) {
  if (follows_) {
    fades_.Update(camera_, trunks_, seconds);
  } else {
    fades_.Clear();
  }
  if (follows_ && terrain_) {
    cut_.Update(camera_.target, camera_.position, *terrain_, seconds);
  } else {
    cut_.Clear();
  }
  FindCut();
  wires_.Update(seconds);
  AnimateFigures(seconds);
  MovePets(seconds);
  knots_->Update(seconds, camera_.target);
  tower_magic_.Update(figures_, seconds, [this](Vector3 at, Color color) {
    weather_->Scatter(at, 1.2f, 0.8f, color);
  });
  ComeAndGo(seconds);
  clock_ += seconds;
  if (castle_) {
    FollowIndoors(seconds);
  }
  AnimateWater(seconds);
  UpdateWeather(seconds);
  AnimateScenery(seconds);
  UpdateAtmosphere(seconds);
  Strike();
  fireworks_->Shine(camera_.target, atmosphere_);
}

Color Renderer::GroundUnder(const Terrain& terrain, float x, float z) const {
  constexpr float kApart = 0.5f;
  const Vector3 up = Vector3Normalize(
      {terrain.Height(x - kApart, z) - terrain.Height(x + kApart, z),
       2.0f * kApart,
       terrain.Height(x, z - kApart) - terrain.Height(x, z + kApart)});
  const Color bare = PatchyGroundColor(terrain, LookOf(land_),
                                       {x, terrain.Height(x, z), z}, up.y);
  const world::Turf& turf = BiomeOf(land_).turf();
  if (!grass_ || turf.tips().empty()) {
    return bare;
  }
  constexpr float kTurf = 0.7f;
  return ColorLerp(bare, GetColor(turf.tips(0)),
                   kTurf * grass_->meadow().At(x, z).cover);
}

void Renderer::Strike() {
  const float flash = weather_->flash();
  if (flash <= 0.0f) {
    return;
  }
  constexpr std::array<float, 3> kBolt = {1.0f, 1.15f, 1.45f};
  const Vector3 from = weather_->StruckFrom(camera_.target);
  atmosphere_.flash = flash;
  atmosphere_.strike = {from.x, from.y, from.z};
  constexpr float kDirect = 0.3f;
  for (int c = 0; c < 3; ++c) {
    atmosphere_.sunlight[c] += kDirect * flash * kBolt[c];
    atmosphere_.sky[c] += flash * 0.28f * kBolt[c];
    atmosphere_.zenith[c] += flash * 0.16f * kBolt[c];
    atmosphere_.ambient[c] += flash * 0.14f * kBolt[c];
    atmosphere_.clouds[c] += flash * 0.3f * kBolt[c];
  }
}

void Renderer::set_lit_pane(int terminal, float share) {
  if (panes_) {
    panes_->Light(terminal, share);
  }
}

std::vector<Shader> Renderer::WorldShaders() const {
  std::vector<Shader> shaders = {cube_shader_, character_shader_};
  if (castle_) {
    shaders.push_back(castle_->shader());
  }
  if (terrain_) {
    shaders.push_back(bark_shader_);
  }
  if (!parting_.empty() || !gone_.empty()) {
    shaders.push_back(parting_shader_);
  }
  return shaders;
}

void Renderer::set_hall(std::unique_ptr<Castle> hall, std::vector<Bulk> bulks) {
  if (!hall && !hall_) {
    return;
  }
  hall_ = hall != nullptr;
  castle_ = std::move(hall);
  if (castle_) {
    shadow_map_->Shade(castle_->shader(), 0.0f);
  }
  indoors_ = hall_ ? 1.0f : 0.0f;
  bulks_.resize(land_bulks_);
  std::ranges::move(bulks, std::back_inserter(bulks_));
}

void Renderer::UnloadTerrain() {
  blight_.Forget();
  panes_.reset();
  parting_.clear();
  gone_.clear();
  windowed_.clear();
  cut_.Clear();
  cuttable_.clear();
  cuttable_room_ = -1;
  doors_.reset();
  UnloadChunks(chunks_);
  trunks_.clear();
  fades_.Clear();
  castle_.reset();
  hall_ = false;
  weather_->set_spouts({});
  sea_.reset();
  thrown_.reset();
  blaze_.reset();
  falls_.reset();
  spills_.reset();
  fish_.reset();
  flocks_.reset();
  lilies_.reset();
  grass_.reset();
  undergrowth_.reset();
  sky_land_.reset();
  far_land_.reset();
  low_clouds_.reset();
  movers_.reset();
  automatons_.reset();
  fountains_.clear();
}

void Renderer::DrawStill(const Model& model) const {
  DrawMesh(model.meshes[0], model.materials[0], MatrixIdentity());
  ResetExtras();
}

void Renderer::Part(const Camera3D& camera) const {
  parting_.clear();
  gives_.reset();
  gone_.clear();
  thin_.clear();
  if (!follows_ || !parts_.land) {
    return;
  }
  CutRock(camera);
  for (const Cuttable& own : cuttable_) {
    if (cut_.Left(own.stand.part) < 1.0f) {
      gone_[own.model].emplace_back(own.stand.first, own.stand.count);
    }
  }
  gives_.emplace(camera);
  const std::vector<int> fading = fades_.fading();
  const auto part = [&](const Model& model,
                        const std::vector<Chunk::Stand>& stands) {
    std::vector<Chunk::Stand> giving;
    std::ranges::copy_if(stands, std::back_inserter(giving),
                         [&](const Chunk::Stand& stand) {
                           if (stand.room >= 0 && stand.room == cut_.room() &&
                               cut_.Left(stand.part) < 1.0f) {
                             return false;
                           }
                           return std::ranges::contains(fading, stand.trunk) ||
                                  gives_->Reaches(stand.box, stand.built);
                         });
    if (!giving.empty()) {
      parting_[&model] = std::move(giving);
    }
  };
  for (const Chunk& chunk : chunks_) {
    const bool fades = std::ranges::any_of(fading, [&](int trunk) {
      const Vector3& foot = trunks_[trunk].foot;
      return foot.x >= chunk.box.min.x && foot.x <= chunk.box.max.x &&
             foot.z >= chunk.box.min.z && foot.z <= chunk.box.max.z;
    });
    if (!fades && !gives_->Reaches(chunk.box, false)) {
      continue;
    }
    part(chunk.model, chunk.stands);
    if (chunk.trim) {
      part(*chunk.trim, chunk.trims);
    }
    for (const Chunk::Patch& patch : chunk.fine) {
      part(patch.model, patch.stands);
      if (!patch.rooms) {
        continue;
      }
      const Model& rooms = patch.rooms->model;
      part(rooms, patch.rooms->stands);
      // Panes are blended, not drawn in dots.
      if (const auto giving = parting_.find(&rooms); giving != parting_.end()) {
        std::erase_if(giving->second, [&](const Chunk::Stand& stand) {
          if (stand.first < patch.rooms->glass) {
            return false;
          }
          gone_[&rooms].emplace_back(stand.first, stand.count);
          return true;
        });
        if (giving->second.empty()) {
          parting_.erase(giving);
        }
      }
    }
  }
}

void Renderer::CutRock(const Camera3D& camera) const {
  // Meters from the camera.
  constexpr float kNear = 18.0f;
  if (!terrain_) {
    return;
  }
  const RockCut cut(*terrain_, camera.position, camera.target);
  if (!cut.cuts()) {
    return;
  }
  for (const Chunk& chunk : chunks_) {
    if (chunk.rocks.empty() ||
        Vector3Distance(camera.position,
                        Vector3Clamp(camera.position, chunk.box.min,
                                     chunk.box.max)) > kNear) {
      continue;
    }
    for (const Chunk::Stand& rock : chunk.rocks) {
      const Vector3 middle = Vector3Lerp(rock.box.min, rock.box.max, 0.5f);
      const int left =
          static_cast<int>(std::lround(kShares * cut.Left(middle.x, middle.z)));
      if (left == kShares) {
        continue;
      }
      gone_[&chunk.model].emplace_back(rock.first, rock.count);
      if (left > 0) {
        thin_[left][&chunk.model].emplace_back(rock.first, rock.count);
      }
    }
  }
}

void Renderer::FindCut() {
  if (cuttable_room_ == cut_.room()) {
    return;
  }
  cuttable_room_ = cut_.room();
  cuttable_.clear();
  if (cuttable_room_ < 0) {
    return;
  }
  const auto find = [&](const Model& model,
                        const std::vector<Chunk::Stand>& stands,
                        int glass = std::numeric_limits<int>::max()) {
    for (const Chunk::Stand& stand : stands) {
      if (stand.room == cuttable_room_) {
        cuttable_.push_back(
            {.model = &model, .stand = stand, .glass = stand.first >= glass});
      }
    }
  };
  for (const Chunk& chunk : chunks_) {
    find(chunk.model, chunk.stands);
    if (chunk.trim) {
      find(*chunk.trim, chunk.trims);
    }
    for (const Chunk::Patch& patch : chunk.fine) {
      find(patch.model, patch.stands);
      if (patch.rooms) {
        find(patch.rooms->model, patch.rooms->stands, patch.rooms->glass);
      }
    }
  }
}

bool Renderer::CutAway(Vector3 at) const {
  // Meters past the inner walls, and over the floor.
  constexpr float kReach = 0.9f;
  constexpr float kOver = 1.0f;
  if (!terrain_ || cut_.room() < 0 || cut_.Left(HousePart::kShell) > 0.5f) {
    return false;
  }
  const HouseRoom& room = terrain_->rooms()[cut_.room()];
  return at.y > room.level + kOver && room.Has(at.x, at.z, kReach);
}

bool Renderer::Cuts(const Model& model) const {
  return std::ranges::any_of(
      cuttable_, [&](const Cuttable& own) { return own.model == &model; });
}

std::vector<Renderer::Run> Renderer::Kept(const Model& model, int from, int to,
                                          std::vector<Run> hidden) const {
  const auto parting = parting_.find(&model);
  if (parting != parting_.end()) {
    for (const Chunk::Stand& stand : parting->second) {
      hidden.push_back({stand.first, stand.count});
    }
  }
  if (const auto gone = gone_.find(&model); gone != gone_.end()) {
    std::ranges::copy(gone->second, std::back_inserter(hidden));
  }
  return Without(from, to, std::move(hidden));
}

void Renderer::DrawWhole(const Model& model, int from,
                         const std::vector<Run>& hidden) const {
  DrawRuns(model, Kept(model, from, model.meshes[0].triangleCount, hidden));
}

void Renderer::DrawRuns(const Model& model, std::span<const Run> runs) const {
  if (runs.size() == 1 &&
      runs.front() == Run{0, model.meshes[0].triangleCount}) {
    DrawStill(model);
    return;
  }
  Mesh none = model.meshes[0];
  none.vertexCount = 0;
  DrawMesh(none, model.materials[0], MatrixIdentity());
  DrawRanges(none, cube_shader_, runs);
  ResetExtras();
}

void Renderer::DrawBark(
    std::span<const std::pair<float, const Chunk*>> standing) const {
  bool ready = false;
  for (const auto& [away, chunk] : standing) {
    const std::vector<std::pair<int, int>> kept =
        Kept(chunk->model, 0, chunk->bark);
    if (kept.empty()) {
      continue;
    }
    if (!ready) {
      // Sets the uniforms, which the chunks share.
      Material material = chunk->model.materials[0];
      material.shader = bark_shader_;
      Mesh none = chunk->model.meshes[0];
      none.vertexCount = 0;
      DrawMesh(none, material, MatrixIdentity());
      ready = true;
    }
    DrawRanges(chunk->model.meshes[0], bark_shader_, kept);
    work_.draws += static_cast<int>(kept.size());
  }
  ResetExtras();
}

void Renderer::DrawParting(std::span<const Model* const> models) const {
  const std::vector<int> fading = fades_.fading();
  constexpr float kWhole = 1.0f;
  SetShaderValue(parting_shader_,
                 GetShaderLocation(parting_shader_, "trunkLeft"), &kWhole,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(parting_shader_, GetShaderLocation(parting_shader_, "cutLeft"),
                 &kWhole, SHADER_UNIFORM_FLOAT);
  const auto draw = [&](bool built, bool bark) {
    for (const Model* model : models) {
      std::vector<std::pair<int, int>> ranges;
      for (const Chunk::Stand& stand : parting_.at(model)) {
        if (stand.built != built || (stand.trunk >= 0) != bark ||
            std::ranges::contains(fading, stand.trunk)) {
          continue;
        }
        if (!ranges.empty() &&
            ranges.back().first + ranges.back().second == stand.first) {
          ranges.back().second += stand.count;
        } else {
          ranges.push_back({stand.first, stand.count});
        }
      }
      if (ranges.empty()) {
        continue;
      }
      Material material = model->materials[0];
      material.shader = parting_shader_;
      Mesh none = model->meshes[0];
      none.vertexCount = 0;
      DrawMesh(none, material, MatrixIdentity());
      ReadPlaces(none, bark);
      DrawRanges(none, parting_shader_, ranges);
      ReadPlaces(none, true);
      work_.draws += static_cast<int>(ranges.size());
    }
  };
  if (models.empty() || !gives_) {
    return;
  }
  for (const bool built : {false, true}) {
    gives_->Shade(parting_shader_, built);
    draw(built, false);
    draw(built, true);
  }
  ResetExtras();
}

void Renderer::DrawCut() const {
  if (gone_.empty() || !gives_) {
    return;
  }
  gives_->Shade(parting_shader_, true);
  constexpr float kWhole = 1.0f;
  SetShaderValue(parting_shader_,
                 GetShaderLocation(parting_shader_, "trunkLeft"), &kWhole,
                 SHADER_UNIFORM_FLOAT);
  const auto draw =
      [this](float left, const std::map<const Model*, std::vector<Run>>& runs) {
        SetShaderValue(parting_shader_,
                       GetShaderLocation(parting_shader_, "cutLeft"), &left,
                       SHADER_UNIFORM_FLOAT);
        for (const auto& [model, ranges] : runs) {
          Material material = model->materials[0];
          material.shader = parting_shader_;
          Mesh none = model->meshes[0];
          none.vertexCount = 0;
          DrawMesh(none, material, MatrixIdentity());
          DrawRanges(none, parting_shader_, ranges);
          work_.draws += static_cast<int>(ranges.size());
        }
      };
  for (int k = 0; k < kHouseParts; ++k) {
    const auto part = static_cast<HousePart>(k);
    const float left = cut_.Left(part);
    if (left <= 0.0f || left >= 1.0f) {
      continue;
    }
    std::map<const Model*, std::vector<Run>> runs;
    for (const Cuttable& own : cuttable_) {
      if (own.stand.part == part && !own.glass) {
        runs[own.model].emplace_back(own.stand.first, own.stand.count);
      }
    }
    draw(left, runs);
  }
  for (const auto& [left, runs] : thin_) {
    draw(static_cast<float>(left) / kShares, runs);
  }
  ResetExtras();
}

void Renderer::DrawGlass() const {
  if (windowed_.empty()) {
    return;
  }
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  for (const Chunk::Patch::Rooms* rooms : std::views::reverse(windowed_)) {
    const Model& model = rooms->model;
    const std::vector<Run> kept =
        Kept(model, rooms->glass, model.meshes[0].triangleCount);
    if (kept.empty()) {
      continue;
    }
    const float away = Vector3Distance(
        camera_.position,
        Vector3Clamp(camera_.position, rooms->box.min, rooms->box.max));
    const float dim =
        Clamp((away - kClearTo) / (kRoomsFar - kClearTo), 0.0f, 1.0f);
    Color& tint = model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color;
    tint.a = static_cast<unsigned char>(std::lround(
        255.0f * std::lerp(kPane, 1.0f, dim * dim * (3.0f - 2.0f * dim))));
    DrawRuns(model, kept);
    tint.a = 255;
    for (const auto& [first, count] : kept) {
      Count(1, count);
    }
  }
  EndBlendMode();
  rlEnableDepthMask();
}

void Renderer::DrawFaded() const {
  const std::vector<int> fading = fades_.fading();
  if (fading.empty() || !gives_) {
    return;
  }
  const auto draw = [&](const Shader& shader, int trunk) {
    for (const auto& [model, stands] : parting_) {
      std::vector<std::pair<int, int>> ranges;
      for (const Chunk::Stand& stand : stands) {
        if (stand.trunk == trunk) {
          ranges.push_back({stand.first, stand.count});
        }
      }
      if (ranges.empty()) {
        continue;
      }
      Material material = model->materials[0];
      material.shader = shader;
      Mesh none = model->meshes[0];
      none.vertexCount = 0;
      DrawMesh(none, material, MatrixIdentity());
      DrawRanges(none, shader, ranges);
      work_.draws += static_cast<int>(ranges.size());
    }
  };
  const bool layered = faded_depth_.Begin();
  if (layered) {
    for (const int trunk : fading) {
      draw(cube_shader_, trunk);
    }
    faded_depth_.End();
    faded_depth_.Shade(parting_shader_);
    rlDisableDepthMask();
    // The marks of what's behind fade with it, and its lines in finish.glsl.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
  }
  gives_->Shade(parting_shader_, false);
  for (const int trunk : fading) {
    const float left = layered ? fades_.Left(trunk) : 1.0f;
    SetShaderValue(parting_shader_,
                   GetShaderLocation(parting_shader_, "trunkLeft"), &left,
                   SHADER_UNIFORM_FLOAT);
    draw(parting_shader_, trunk);
  }
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableDepthMask();
  ResetExtras();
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
  // The camera without shake, which keeps the shadows stable.
  map.Begin(camera_, atmosphere.light_from.value_or(atmosphere.sun));
  const std::array<float, 3> toward =
      ShadowSun(atmosphere.light_from.value_or(atmosphere.sun));
  const Vector4 sun = {toward[0], toward[1], toward[2], 0.0f};
  // Hills outside the view can cast into it.
  for (const Chunk& chunk : chunks_) {
    if (parts_.land && InSight(chunk.box, camera_.position, map.light(),
                               std::numeric_limits<float>::max())) {
      DrawRuns(chunk.model, Without(0, chunk.model.meshes[0].triangleCount,
                                    HiddenFaces(chunk, sun)));
      ++work_.shadow_draws;
    }
  }
  if (sky_land_ && parts_.land) {
    // Those above the player shade the land by Sky::CastShade().
    for (int k = 0; k < std::ssize(sky_land_->islands()); ++k) {
      const SkyLand::Island& island = sky_land_->islands()[k];
      if (camera_.target.y > island.box.min.y &&
          InSight(island.box, camera_.position, map.light(),
                  std::numeric_limits<float>::max())) {
        DrawMesh(island.model.meshes[0], island.model.materials[0],
                 MatrixTranslate(0.0f, sky_land_->Lift(k), 0.0f));
        ++work_.shadow_draws;
      }
    }
    ResetExtras();
  }
  if (castle_ && parts_.land) {
    // Skips glass and flames.
    const int casting = GetShaderLocation(castle_->shader(), "casting");
    constexpr float kOn = 1.0f;
    constexpr float kOff = 0.0f;
    SetShaderValue(castle_->shader(), casting, &kOn, SHADER_UNIFORM_FLOAT);
    castle_->Draw(
        camera_.target, kCastleShadesFine,
        [&](const BoundingBox& box) {
          return InSight(box, camera_.position, map.light(),
                         std::numeric_limits<float>::max());
        },
        [this](const Mesh& mesh, const Material& material) {
          DrawMesh(mesh, material, MatrixIdentity());
          ++work_.shadow_draws;
        });
    SetShaderValue(castle_->shader(), casting, &kOff, SHADER_UNIFORM_FLOAT);
  }
  if (parts_.land && !blight_.empty()) {
    work_.shadow_draws += blight_.Draw(cell_shaders_[1], [&](const auto& box) {
      return InSight(box, camera_.position, map.light(),
                     std::numeric_limits<float>::max());
    }) > 0;
  }
  if (parts_.props) {
    work_.shadow_draws += DrawCubes(
        depth_shader_,
        [&map](Vector3 at, float reach) { return map.Covers(at, reach); });
  }
  if (parts_.water && fish_ && fish_->triangles() > 0) {
    fish_->Draw();
    ++work_.shadow_draws;
  }
  if (parts_.water && lilies_ && lilies_->triangles() > 0) {
    lilies_->Draw();
    ++work_.shadow_draws;
  }
  if (parts_.land && doors_ && doors_->triangles() > 0) {
    doors_->Draw();
    ++work_.shadow_draws;
  }
  if (parts_.props && movers_ && movers_->triangles() > 0) {
    movers_->Draw();
    ++work_.shadow_draws;
  }
  if (parts_.props) {
    work_.shadow_draws +=
        drop_models_
            ->Draw(drops_,
                   [&](Vector3 at) {
                     return map.Covers(at, kDropReach) &&
                            Vector3Distance(at, camera_.target) < kDropShades;
                   })
            .draws;
    if (automatons_) {
      work_.shadow_draws += automatons_
                                ->Draw(depth_shader_,
                                       [&](Vector3 at, float reach) {
                                         return map.Covers(at, reach);
                                       })
                                .calls;
    }
  }
  if (parts_.effects) {
    fx_->DrawSolid(Billows::Pass::kShadow);
  }
  if (parts_.figures) {
    work_.shadow_draws +=
        DrawBodies(depth_shader_, true, [&](const Figure& figure) {
          return map.Covers(figure.position, kFigureReach);
        });
  }
  map.End();
}

bool Renderer::DrawReflections(const Camera3D& camera,
                               const Atmosphere& atmosphere) const {
  // The water is too far down for them from above.
  if (!reflections_on_ || !parts_.water || !terrain_ || !sea_ ||
      Aloft() > 0.5f || !sea_->mirrors() ||
      camera.position.y <= Terrain::kSeaLevel) {
    return false;
  }
  Atmosphere mistier = atmosphere;
  mistier.fog_near *= kMistier;
  mistier.fog_far *= kMistier;
  const Camera3D under = Mirrored(camera, Terrain::kSeaLevel);
  BeginMode3D(under);
  const Matrix view_projection =
      MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
  // The water plane is the same for both cameras.
  if (!sea_->InView(under.position, view_projection, atmosphere.fog_far) ||
      !reflections_->Begin()) {
    EndMode3D();
    return false;
  }
  const auto mirror = [this](const Vector3& eye, const Atmosphere& air) {
    for (const Shader& shader : WorldShaders()) {
      SetFog(shader, air);
      SetShaderValue(shader, GetShaderLocation(shader, "eye"), &eye,
                     SHADER_UNIFORM_VEC3);
    }
  };
  const auto shown = [&](const BoundingBox& box, float farthest) {
    return InSight(box, under.position, view_projection, farthest) &&
           sea_->Shows(box, camera.position);
  };
  const auto close = [&](Vector3 at, float reach) {
    const Vector3 room{reach, reach, reach};
    return shown({Vector3Subtract(at, room), Vector3Add(at, room)}, kMirrored);
  };
  mirror(under.position, parts_.fog ? mistier : Unfogged(mistier));
  Clear();
  auto solid = std::make_optional<Solid>();
  if (parts_.sky) {
    sky_dome_->Draw(under, atmosphere, clock_);
  }
  // The clipped projection would cut the sky dome.
  const Matrix whole = rlGetMatrixProjection();
  rlSetMatrixProjection(
      CutBelow(whole, rlGetMatrixModelview(), Terrain::kSeaLevel - kDip));
  for (const Chunk& chunk : chunks_) {
    if (parts_.land && shown(chunk.box, mistier.fog_far)) {
      DrawStill(chunk.model);
      ++work_.reflected_draws;
      if (chunk.trim) {
        DrawStill(*chunk.trim);
        ++work_.reflected_draws;
      }
    }
  }
  if (castle_ && parts_.land) {
    castle_->Draw(
        under.position, 0.0f,
        [&](const BoundingBox& box) { return shown(box, mistier.fog_far); },
        [this](const Mesh& mesh, const Material& material) {
          DrawMesh(mesh, material, MatrixIdentity());
          ++work_.reflected_draws;
        });
  }
  solid.reset();
  if (parts_.props) {
    work_.reflected_draws += DrawCubes(character_shader_, close);
    if (automatons_) {
      work_.reflected_draws +=
          automatons_->Draw(character_shader_, close).calls;
    }
  }
  if (parts_.figures) {
    work_.reflected_draws +=
        DrawBodies(character_shader_, false, [&](const Figure& figure) {
          return close(figure.position, kFigureReach);
        });
  }
  if (parts_.effects) {
    fx_->DrawSolid(Billows::Pass::kReflection);
  }
  if (parts_.land && doors_ && doors_->triangles() > 0) {
    doors_->Draw();
    ++work_.reflected_draws;
  }
  if (parts_.props && movers_ && movers_->triangles() > 0) {
    movers_->Draw();
    ++work_.reflected_draws;
  }
  if (falls_ && std::ranges::any_of(falls_->plunges(), [&](const Plunge& in) {
        return close(in.at, kFallReach);
      })) {
    falls_->Draw(under, mistier, clock_);
    ++work_.reflected_draws;
  }
  if (parts_.effects &&
      std::ranges::any_of(campfires_, [&](const Vector3& fire) {
        return close(fire, kFigureReach);
      })) {
    DrawCampfires(campfires_, *terrain_, under, mistier, shown_,
                  weather_->wetness(), clock_);
  }
  if (parts_.effects) {
    fireworks_->Draw(atmosphere);
  }
  reflections_->End();
  EndMode3D();
  mirror(camera_.position, parts_.fog ? atmosphere : Unfogged(atmosphere));
  return true;
}

std::vector<Foot> Renderer::Feet() const {
  // Meters. Larger around monsters, for visibility.
  constexpr float kPlayer = 0.55f;
  constexpr float kNest = 0.7f;
  constexpr float kPicked = 1.5f;
  constexpr float kLoot = 1.0f;
  // Weights. 1 lays the grass flat.
  constexpr float kLean = 0.3f;
  constexpr float kUnderLoot = 0.7f;
  constexpr float kBlown = 0.5f;
  std::vector<Foot> feet;
  for (const Figure& figure : figures_) {
    const Vector2 at{figure.position.x, figure.position.z};
    if (figure.dissolve >= 1.0f || figure.lift > 0.5f || figure.leap.aloft) {
      continue;
    }
    if (Picked(figure, target_, target_player_)) {
      feet.push_back({.at = at, .radius = kPicked, .weight = kLean});
    } else if (figure.monster) {
      feet.push_back(
          {.at = at, .radius = kNest + 0.3f * figure.height, .weight = kLean});
    } else {
      feet.push_back({.at = at, .radius = kPlayer, .weight = kLean});
    }
  }
  for (const auto& [item, mount] : mounts_) {
    if (mount.leap.aloft) {
      continue;
    }
    const Vector2 ahead{std::sin(mount.yaw), std::cos(mount.yaw)};
    for (const float along : {-0.7f, 0.0f, 0.7f}) {
      feet.push_back({.at = {mount.position.x + along * ahead.x,
                             mount.position.z + along * ahead.y},
                      .radius = 0.55f,
                      .weight = kLean});
    }
  }
  for (const auto& [owner, pet] : pets_) {
    if (pet.item == 0 || pet.figure.dissolve >= 1.0f) {
      continue;
    }
    feet.push_back({.at = {pet.figure.position.x, pet.figure.position.z},
                    .radius = 0.3f,
                    .weight = 0.5f * kLean});
  }
  for (const LyingDrop& drop : drops_) {
    if (drop.lies) {
      feet.push_back({.at = {drop.at.x, drop.at.z},
                      .radius = kLoot,
                      .weight = kUnderLoot});
    }
  }
  // Detached limbs, once landed. Fractions of the monster's height.
  constexpr float kLimbNest = 0.3f;
  constexpr float kLimbLies = 0.2f;
  for (const Figure& figure : figures_) {
    for (const Loose& loose : figure.loose) {
      const Vector3& at = loose.where.at;
      if (loose.dissolve < 1.0f && terrain_ &&
          at.y - terrain_->Height(at.x, at.z) < kLimbLies * figure.height) {
        feet.push_back({.at = {at.x, at.z},
                        .radius = kLimbNest * figure.height,
                        .weight = kUnderLoot});
      }
    }
  }
  // The impact ring is drawn on the ground, below the blades.
  for (const auto& [telegraph, landed] : impacts_) {
    const bool cone = telegraph.skill.shape() == monsters::CONE;
    const float out = cone ? 0.55f * telegraph.skill.size() : 0.0f;
    feet.push_back({.at = {telegraph.at.x + out * std::sin(telegraph.yaw),
                           telegraph.at.z + out * std::cos(telegraph.yaw)},
                    .radius = telegraph.skill.size() - out,
                    .weight = kBlown});
  }
  if (flag_) {
    const Vector2 at{flag_->x, flag_->z};
    feet.push_back({.at = at, .radius = 1.0f, .weight = 1.0f});
    feet.push_back({.at = at,
                    .radius = Duels::kFlagReach + 0.3f,
                    .weight = 1.0f,
                    .inner = Duels::kFlagReach - 0.5f});
  }
  fx_->Press(feet);
  return feet;
}

void Renderer::DrawGrass(Grass& grass, const Blight& blight,
                         const Frame& frame) const {
  const Shader shader = grass.shader();
  SetAtmosphere(shader, frame.seen);
  glow_map_->Shade(shader);
  ground_map_->Shade(shader);
  sky_dome_->Shade(shader, frame.atmosphere);
  shadow_map_->Shade(shader, frame.strength);
  blight.Shade(shader);
  grass.Draw(frame.camera, frame.view_projection, frame.atmosphere,
             grass_detail_);
  Count(grass.draws(), grass.triangles());
}

void Renderer::DrawPlants(Undergrowth& undergrowth, const Grass* grass,
                          const Blight& blight, const Frame& frame) const {
  const Shader shader = undergrowth.shader();
  SetAtmosphere(shader, frame.seen);
  glow_map_->Shade(shader);
  ground_map_->Shade(shader);
  sky_dome_->Shade(shader, frame.atmosphere);
  shadow_map_->Shade(shader, frame.strength);
  undergrowth.Draw(frame.camera, frame.view_projection, frame.atmosphere,
                   grass != nullptr ? &grass->tread() : nullptr, blight,
                   grass_detail_);
  Count(undergrowth.draws(), undergrowth.triangles());
}

float Renderer::Aloft() const {
  if (!far_land_ || !terrain_) {
    return 0.0f;
  }
  // Meters. The part of a hill above this counts as height, which keeps the fog
  // steady for a camera that flies over the land.
  constexpr float kHighGround = 10.0f;
  const Vector3& eye = camera_.position;
  return AloftAt(eye.y - std::clamp(terrain_->Height(eye.x, eye.z),
                                    Terrain::kSeaLevel, kHighGround));
}

std::vector<std::pair<float, const Chunk*>> Renderer::DrawFarLand(
    const Frame& frame) const {
  // Meters.
  constexpr float kDetailFar = 125.0f;
  const auto away = [&](const BoundingBox& box) {
    return Vector3Distance(camera_.position,
                           Vector3Clamp(camera_.position, box.min, box.max));
  };
  std::vector<bool> coarse(chunks_.size());
  if (frame.aloft > 0.0f) {
    for (const FarLand::Sector& sector : far_land_->sectors()) {
      if (away(sector.box) < kDetailFar) {
        continue;
      }
      for (const int nth : sector.chunks) {
        coarse[nth] = true;
      }
      if (InView(frame, sector.box)) {
        for (const Model& model : sector.models) {
          DrawCounted(model.meshes[0], model.materials[0], MatrixIdentity());
        }
      }
    }
    ResetExtras();
  }
  std::vector<std::pair<float, const Chunk*>> standing;
  for (std::size_t i = 0; i < chunks_.size(); ++i) {
    const Chunk& chunk = chunks_[i];
    if (!coarse[i] && InView(frame, chunk.box)) {
      standing.emplace_back(away(chunk.box), &chunk);
    }
  }
  std::ranges::stable_sort(standing, {},
                           &std::pair<float, const Chunk*>::first);
  return standing;
}

float Renderer::LiftAt(Vector3 at) const {
  return sky_land_ ? sky_land_->Carry(at) : 0.0f;
}

void Renderer::set_drops(std::vector<LyingDrop> drops) {
  drops_ = std::move(drops);
  for (LyingDrop& drop : drops_) {
    drop.at.y += LiftAt(drop.at);
  }
}

void Renderer::DrawIslands(const Frame& frame) const {
  const Atmosphere above = AboveLand(frame.seen);
  const std::array<Shader, 2> shaders = {bark_shader_, cube_shader_};
  for (const Shader& shader : shaders) {
    SetFog(shader, above);
  }
  std::vector<std::pair<float, int>> nearest;
  for (int k = 0; k < std::ssize(sky_land_->islands()); ++k) {
    const BoundingBox& box = sky_land_->islands()[k].box;
    if (InSight(box, camera_.position, frame.view_projection, above.fog_far)) {
      nearest.emplace_back(
          Vector3Distance(camera_.position,
                          Vector3Clamp(camera_.position, box.min, box.max)),
          k);
    }
  }
  std::ranges::sort(nearest);
  for (const auto& [away, k] : nearest) {
    const SkyLand::Island& island = sky_land_->islands()[k];
    const Mesh& mesh = island.model.meshes[0];
    const std::array<std::pair<int, int>, 2> parts = {
        {{0, island.bark}, {island.bark, island.triangles - island.bark}}};
    for (std::size_t part = 0; part < parts.size(); ++part) {
      if (parts[part].second == 0) {
        continue;
      }
      Material material = island.model.materials[0];
      material.shader = shaders[part];
      Mesh none = mesh;
      none.vertexCount = 0;
      DrawMesh(none, material, MatrixTranslate(0.0f, sky_land_->Lift(k), 0.0f));
      DrawRanges(mesh, material.shader, {&parts[part], 1});
      ++work_.draws;
      work_.triangles += parts[part].second;
    }
  }
  ResetExtras();
  for (const Shader& shader : shaders) {
    SetFog(shader, frame.seen);
  }
}

std::vector<PointLight> Renderer::Lights(const Atmosphere& atmosphere) const {
  std::vector<PointLight> lights = lamps_;
  if (!soft_light_ || !terrain_) {
    return lights;
  }
  for (std::size_t i = 0; i < fires_.size(); ++i) {
    const float flicker =
        (1.0f + 0.11f * std::sin(clock_ * 9.0f + static_cast<float>(i) * 2.1f) +
         0.07f * std::sin(clock_ * 23.0f + static_cast<float>(i)));
    for (float& channel : lights.emplace_back(fires_[i]).color) {
      channel *= flicker;
    }
  }
  if (atmosphere.lamplight > 0.0f) {
    for (PointLight light : town_lights_) {
      for (float& channel : light.color) {
        channel *= atmosphere.lamplight;
      }
      lights.push_back(light);
    }
    for (std::size_t i = 0; i < flame_lights_.size(); ++i) {
      const float flicker =
          atmosphere.lamplight *
          (1.0f +
           0.03f * std::sin(clock_ * 3.0f + 2.4f * static_cast<float>(i)));
      for (float& channel : lights.emplace_back(flame_lights_[i]).color) {
        channel *= flicker;
      }
    }
    const float flame = 1.7f * atmosphere.lamplight;
    for (const Lantern& lantern : lanterns_) {
      lights.push_back({.at = lantern.flame,
                        .color = {flame, 0.6f * flame, 0.24f * flame},
                        .reach = 11.0f});
    }
  }
  if (undergrowth_) {
    constexpr std::size_t kPlantLights = 48;
    for (const PlantLight& light :
         NearestLights(undergrowth_->lights(), camera_.target, kPlantLights)) {
      const Vector4 color = ColorNormalize(light.color);
      const float shine = 0.55f * light.glow *
                          (1.0f + 0.1f * std::sin(clock_ * 7.0f + light.at.x) +
                           0.06f * std::sin(clock_ * 17.0f + light.at.z));
      lights.push_back(
          {.at = light.at,
           .color = {shine * color.x, shine * color.y, shine * color.z},
           .reach = light.reach});
    }
  }
  if (atmosphere.lamplight > 0.0f) {
    for (PointLight light : window_lights_) {
      for (float& channel : light.color) {
        channel *= 0.42f * atmosphere.lamplight;
      }
      lights.push_back(light);
    }
  }
  std::ranges::copy(knots_->Lights(atmosphere.lamplight),
                    std::back_inserter(lights));
  for (const Knot& knot : tower_magic_.knots()) {
    lights.push_back(Knots::LightOf(knot, atmosphere.lamplight));
  }
  for (const Ablaze& body : Ablazes(figures_)) {
    const float flicker = 1.5f + 0.3f * std::sin(clock_ * 11.0f + body.at.x) *
                                     std::sin(clock_ * 3.7f + body.at.z);
    lights.push_back(
        {.at = {body.at.x,
                std::max(terrain_->HeightUnder(body.at.x, body.at.y, body.at.z),
                         body.at.y) +
                    0.6f * body.tall,
                body.at.z},
         .color = {flicker, 0.48f * flicker, 0.16f * flicker},
         .reach = 6.0f});
  }
  if (fall_light_ && falls_) {
    for (const Plunge& plunge : falls_->plunges()) {
      lights.push_back({.at = Vector3Add(plunge.at, {0.0f, 1.5f, 0.0f}),
                        .color = *fall_light_,
                        .reach = 12.0f});
    }
  }
  weather_->Lights(camera_, atmosphere, lights);
  fireworks_->Lights(*terrain_, lights);
  fx_->Lights(camera_, *terrain_, lights);
  return lights;
}

Renderer::Frame Renderer::StartFrame() const {
  Frame frame;
  frame.aloft = Aloft();
  // Meters. Steps of the depth buffer at 200 m are 5 cm with the first and 1 cm
  // with the second.
  constexpr double kNearAloft = 0.25;
  // Past the sea's far edge.
  constexpr double kFarAloft = 13000.0;
  const auto aloft = static_cast<double>(frame.aloft);
  rlSetClipPlanes(std::lerp(RL_CULL_DISTANCE_NEAR, kNearAloft, aloft),
                  std::lerp(RL_CULL_DISTANCE_FAR, kFarAloft, aloft));
  const Liquid sea = LookOf(land_).sea;
  const float down = terrain_ && sea_ && parts_.water
                         ? Submerged(*terrain_, sea, camera_.position, clock_)
                         : 0.0f;
  frame.underwater = down > 0.0f;
  const Atmosphere air =
      AirAloft(StyledAir(Lifted(atmosphere_, clear_)), frame.aloft);
  frame.atmosphere = frame.underwater ? Underwater(air, sea, down) : air;
  frame.seen = parts_.fog ? frame.atmosphere : Unfogged(frame.atmosphere);
  frame.strength = ShadowStrength(frame.atmosphere);
  GatherEffects(frame.atmosphere);
  frame.camera = ShakenCamera();
  Part(frame.camera);
  Gather();
  return frame;
}

void Renderer::GatherEffects(const Atmosphere& atmosphere) const {
  if (!terrain_) {
    return;
  }
  GatherEffects(*fx_,
                {.terrain = *terrain_,
                 .characters = *characters_,
                 .atmosphere = atmosphere,
                 .look = LookOf(land_),
                 .wind = {shown_.wind_x(), shown_.wind_z()}},
                camera_);
  fireworks_->Gather(camera_);
}

void Renderer::GatherEffects(Fx& fx, const Fx::Scene& scene,
                             const Camera3D& camera) {
  fx.Gather(scene, camera);
  for (const Shader& shader : fx.shaders()) {
    SetAtmosphere(shader, scene.atmosphere);
    SetShaderValue(shader, GetShaderLocation(shader, "eye"), &camera.position,
                   SHADER_UNIFORM_VEC3);
  }
  fx.set_light(scene.atmosphere);
}

Camera3D Renderer::ShakenCamera() const {
  Camera3D camera = camera_;
  const Vector3 toward = Vector3Subtract(camera_.target, camera_.position);
  const float zoom = std::min(fx_->Zoom(), 0.6f * Vector3Length(toward));
  camera.position =
      Vector3Add(camera.position, Vector3Scale(Vector3Normalize(toward), zoom));
  const Vector3 shake = Vector3Scale(fx_->Shake(), heavy_blows_);
  camera.position = Vector3Add(camera.position, shake);
  camera.target = Vector3Add(camera.target, shake);
  return camera;
}

std::vector<Shader> Renderer::FrameShaders() const {
  std::vector<Shader> shaders = WorldShaders();
  shaders.push_back(sky_dome_->dome_shader());
  shaders.push_back(sky_dome_->cloud_shader());
  if (grass_) {
    shaders.push_back(grass_->shader());
  }
  if (undergrowth_) {
    shaders.push_back(undergrowth_->shader());
  }
  if (sky_land_ && sky_land_->grass() != nullptr) {
    shaders.push_back(sky_land_->grass()->shader());
  }
  if (sky_land_ && sky_land_->undergrowth() != nullptr) {
    shaders.push_back(sky_land_->undergrowth()->shader());
  }
  if (low_clouds_) {
    shaders.push_back(low_clouds_->shader());
  }
  if (sea_) {
    shaders.push_back(sea_->shader());
    shaders.push_back(submerged_shader_);
  }
  if (falls_) {
    shaders.push_back(falls_->shader());
  }
  shaders.insert(shaders.end(), cell_shaders_.begin(), cell_shaders_.end());
  if (spills_) {
    shaders.push_back(spills_->shader());
  }
  if (!knots_->all().empty() || !tower_magic_.knots().empty()) {
    shaders.push_back(knots_->shader());
  }
  return shaders;
}

void Renderer::ShadeFrame(const Frame& frame) const {
  const std::vector<Shader> world = WorldShaders();
  for (const Shader& shader : world) {
    SetAtmosphere(shader, frame.seen);
  }
  for (const Shader& shader : cell_shaders_) {
    SetAtmosphere(shader, frame.seen);
    SetShaderValue(shader, GetShaderLocation(shader, "eye"), &camera_.position,
                   SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "clock"), &clock_,
                   SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "hairline"), &hairline_,
                   SHADER_UNIFORM_VEC3);
  }
  for (const Shader& shader : FrameShaders()) {
    wires_.Shade(shader, GetRenderHeight());
    ShadeStyle(shader, frame.atmosphere, camera_, clock_);
  }
  CastLights(frame);
  const float below = frame.underwater ? LightUnder(frame.atmosphere) : 0.0f;
  for (const Shader& shader : world) {
    glow_map_->Shade(shader);
    if (ground_map_) {
      ground_map_->Shade(shader);
    }
    SetShaderValue(shader, GetShaderLocation(shader, "clock"), &clock_,
                   SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "underwater"), &below,
                   SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "eye"), &camera_.position,
                   SHADER_UNIFORM_VEC3);
    shadow_map_->Shade(shader, frame.strength);
  }
  const float wind = std::hypot(shown_.wind_x(), shown_.wind_z());
  const Vector2 swing = {1.7f * std::fmod(clock_, 3600.0f),
                         0.35f + 0.1f * std::min(wind, 6.0f)};
  for (const Shader& shader : {cube_shader_, parting_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "swing"), &swing,
                   SHADER_UNIFORM_VEC2);
  }
  if (castle_) {
    // Castle walls have baked light, figures don't.
    SetAtmosphere(character_shader_, Indoors(frame.seen, indoors_, torchlit_));
  }
  if (terrain_) {
    ShadeByClouds(frame, world);
  }
}

void Renderer::CastLights(const Frame& frame) const {
  std::vector<PointLight> lights;
  if (!frame.underwater) {
    lights = Lights(frame.atmosphere);
  }
  if (castle_ && soft_light_) {
    castle_->Lights(camera_.target, indoors_, storey_,
                    frame.atmosphere.lamplight, clock_, lights);
  }
  glow_map_->Cast(camera_, lights);
  if (ground_map_) {
    ground_map_->Bind();
  }
}

void Renderer::ShadeByClouds(const Frame& frame,
                             std::span<const Shader> shaders) const {
  sky_dome_->CastShade(frame.camera, frame.atmosphere, clock_);
  for (const Shader& shader : shaders) {
    sky_dome_->Shade(shader, frame.atmosphere);
  }
  // No cloud shadow under a roof.
  if (castle_ && indoors_ > 0.5f) {
    constexpr float kNone = 0.0f;
    for (const Shader& shader : {character_shader_, castle_->shader()}) {
      SetShaderValue(shader, GetShaderLocation(shader, "cloudShade"), &kNone,
                     SHADER_UNIFORM_FLOAT);
    }
  }
}

bool Renderer::InView(const Frame& frame, const BoundingBox& box) const {
  return InSight(box, camera_.position, frame.view_projection,
                 frame.atmosphere.fog_far);
}

bool Renderer::InView(const Frame& frame, Vector3 at, float reach) {
  const Vector3 room{reach, reach, reach};
  return InSight({Vector3Subtract(at, room), Vector3Add(at, room)},
                 frame.camera.position, frame.view_projection,
                 std::numeric_limits<float>::max());
}

void Renderer::Count(int draws, int triangles) const {
  work_.draws += draws;
  work_.triangles += triangles;
}

void Renderer::DrawVegetation(const Frame& frame) const {
  if (!parts_.grass) {
    return;
  }
  if (grass_) {
    DrawGrass(*grass_, blight_, frame);
  }
  if (undergrowth_) {
    DrawPlants(*undergrowth_, grass_.get(), blight_, frame);
  }
  if (sky_land_) {
    // The patches of the land don't reach the islands over them.
    const Blight none;
    if (Grass* grass = sky_land_->grass()) {
      DrawGrass(*grass, none, frame);
    }
    if (Undergrowth* undergrowth = sky_land_->undergrowth()) {
      DrawPlants(*undergrowth, sky_land_->grass(), none, frame);
    }
  }
}

void Renderer::DrawLand(const Frame& frame) const {
  if (sky_land_ && parts_.land) {
    DrawIslands(frame);
  }
  const std::vector<const Model*> giving = DrawChunks(frame);
  if (parts_.land) {
    if (castle_) {
      castle_->Draw(
          camera_.position, kCastleFine,
          [&](const BoundingBox& box) { return InView(frame, box); },
          [this](const Mesh& mesh, const Material& material) {
            DrawCounted(mesh, material, MatrixIdentity());
          });
    }
    const auto shown = [&](const BoundingBox& box) {
      return InView(frame, box);
    };
    if (!blight_.empty()) {
      const int triangles = blight_.Draw(cell_shaders_[1], shown);
      Count(triangles > 0 ? 1 : 0, triangles);
    }
    if (panes_) {
      work_.draws += panes_->Draw(cell_shaders_[1], clock_, shown);
    }
  }
  if (low_clouds_ && parts_.sky) {
    low_clouds_->Draw(frame.camera, frame.seen, clock_, frame.aloft);
  }
  // Last, since `discard` turns off early depth tests.
  DrawParting(giving);
  DrawCut();
}

std::vector<const Model*> Renderer::DrawChunks(const Frame& frame) const {
  const std::vector<std::pair<float, const Chunk*>> standing =
      parts_.land ? DrawFarLand(frame)
                  : std::vector<std::pair<float, const Chunk*>>();
  std::vector<const Model*> giving;
  windowed_.clear();
  DrawBark(standing);
  const auto still = [&](const Model& model, int from = 0,
                         const std::vector<Run>& hidden = {}) {
    DrawWhole(model, from, hidden);
    if (parting_.contains(&model)) {
      giving.push_back(&model);
    }
    Count(1, model.meshes[0].triangleCount);
    for (const auto& [first, count] : hidden) {
      work_.triangles -= count;
    }
  };
  for (const auto& [away, chunk] : standing) {
    std::vector<Run> panes;
    for (const Chunk::Patch& patch : chunk->fine) {
      const bool cut = Cuts(patch.model);
      if (InSight(patch.box, camera_.position, frame.view_projection,
                  cut ? frame.atmosphere.fog_far : kFineFar)) {
        still(patch.model);
      }
      if (patch.rooms &&
          InSight(patch.rooms->box, camera_.position, frame.view_projection,
                  cut ? frame.atmosphere.fog_far : kRoomsFar)) {
        windowed_.push_back(&*patch.rooms);
        panes.push_back(patch.panes);
      }
    }
    for (const Chunk::Sign& sign : chunk->signs) {
      const bool cut = sign.room >= 0 && sign.room == cut_.room() &&
                       cut_.Left(HousePart::kShell) < 0.5f;
      if (!cut && InView(frame, sign.box) &&
          !Hides(sign.box, camera_.position, camera_.target)) {
        still(sign.model);
      }
    }
    if (chunk->trim) {
      still(*chunk->trim, 0, panes);
    }
    still(chunk->model, chunk->bark,
          HiddenFaces(*chunk, {camera_.position.x, camera_.position.y,
                               camera_.position.z, 1.0f}));
  }
  DrawRooms(giving);
  if (doors_ && parts_.land && doors_->triangles() > 0) {
    doors_->Draw();
    Count(1, doors_->triangles());
  }
  return giving;
}

void Renderer::DrawRooms(std::vector<const Model*>& giving) const {
  // After the walls, which hide most of them.
  for (const Chunk::Patch::Rooms* rooms : windowed_) {
    const Model& model = rooms->model;
    DrawRuns(model, Kept(model, 0, rooms->glass));
    if (parting_.contains(&model)) {
      giving.push_back(&model);
    }
    Count(1, rooms->glass);
  }
}

void Renderer::DrawMarks(const Frame& frame) const {
  rlDisableDepthMask();
  const auto fray = [this](float share) {
    SetShaderValue(cube_shader_, ragged_at_, &share, SHADER_UNIFORM_FLOAT);
  };
  fray(1.0f);
  for (const Chunk& chunk : chunks_) {
    if (parts_.land && chunk.marks && InView(frame, chunk.box)) {
      DrawCounted(chunk.marks->meshes[0], chunk.marks->materials[0],
                  MatrixIdentity());
    }
  }
  fray(0.0f);
  rlDrawRenderBatchActive();
  rlEnableDepthMask();
}

void Renderer::DrawProps(const Frame& frame) const {
  if (castle_) {
    SetAtmosphere(character_shader_, frame.seen);
  }
  const auto in_view = [&](Vector3 at, float reach) {
    return InView(frame, at, reach);
  };
  const auto magic_in_view = [&](const BoundingBox& box) {
    return InView(frame, box);
  };
  DrawCubes(character_shader_, in_view);
  const int knots = knots_->Draw(camera_, frame.seen, follows_, magic_in_view) +
                    knots_->Draw(tower_magic_.knots(), camera_, frame.seen,
                                 false, magic_in_view);
  Count(knots, knots * knots_->triangles());
  if (automatons_) {
    const Instances::Drawn figures =
        automatons_->Draw(character_shader_, [&](Vector3 at, float reach) {
          return in_view(at, reach) && !CutAway(at);
        });
    Count(figures.calls, figures.triangles);
  }
  if (flag_) {
    DrawModelEx(spire_, {flag_->x, flag_->y + kPole.y / 2.0f, flag_->z},
                {0.0f, 1.0f, 0.0f}, 0.0f, kPole, kFlag);
  }
}

void Renderer::DrawFigures(const Frame& frame) const {
  if (castle_) {
    SetAtmosphere(character_shader_, Indoors(frame.seen, indoors_, torchlit_));
  }
  // Hide the player if the camera is inside the head.
  const bool shown =
      Vector3Distance(camera_.target, camera_.position) > kOutOfYourHead;
  work_.draws +=
      DrawBodies(character_shader_, false, [&](const Figure& figure) {
        if (figure.you && !shown) {
          return false;
        }
        return figure.tower ||
               InView(frame, figure.position,
                      std::max(kFigureReach, 1.5f * figure.height));
      });
}

void Renderer::DrawDrops(const Frame& frame) const {
  const auto shown = [&](Vector3 at) {
    return Vector3Distance(at, camera_.position) < kDropsFar &&
           InView(frame, at, kDropReach);
  };
  for (const DropModels::Work& work :
       {drop_models_->Draw(drops_, shown),
        drop_models_->DrawGlints(drops_, frame.camera, shown)}) {
    Count(work.draws, work.triangles);
  }
}

void Renderer::DrawLiveMeshes() const {
  const auto draw = [this](bool part, const auto& mesh) {
    if (part && mesh && mesh->triangles() > 0) {
      mesh->Draw();
      Count(1, mesh->triangles());
    }
  };
  draw(parts_.water, fish_);
  draw(parts_.water, thrown_);
  draw(parts_.effects, blaze_);
  draw(parts_.props, flocks_);
  draw(parts_.water, lilies_);
  draw(parts_.props, movers_);
}

void Renderer::DrawGroundMarks(const Frame& frame,
                               const Terrain& terrain) const {
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  if (parts_.figures) {
    const auto darkness = static_cast<unsigned char>(
        std::lerp(kShadowDarkness, kContactDarkness, frame.strength));
    for (const std::vector<Figure>* figures : {&figures_, &leaving_}) {
      for (const Figure& figure : *figures) {
        DrawShadow(
            terrain, figure.position, kShadowRadius,
            static_cast<unsigned char>(darkness * (1.0f - figure.dissolve)));
      }
    }
  }
  if (parts_.effects) {
    for (const auto& [telegraph, landed] : impacts_) {
      DrawImpact(terrain, telegraph, (clock_ - landed) / kImpactTime);
    }
  }
  if (flag_ && parts_.props) {
    DrawRing(terrain, *flag_, kRingInner, kRingOuter, kFlag);
    DrawRing(terrain, *flag_, Duels::kFlagReach - 0.2f, Duels::kFlagReach,
             kFlagEdge);
  }
  // Flush the batch before the depth mask changes.
  rlDrawRenderBatchActive();
  if (parts_.land) {
    work_.draws += blight_.DrawFog(
        cell_shaders_[2],
        [&](const BoundingBox& box) { return InView(frame, box); });
  }
  EndBlendMode();
  rlEnableDepthMask();
}

void Renderer::DrawSea(const Frame& frame) const {
  if (sea_ && parts_.water) {
    const Mask mask(true);
    glow_map_->Shade(sea_->shader());
    shadow_map_->Shade(sea_->shader(), frame.strength);
    sea_->Draw(camera_, frame.seen, clock_, heat_, wake_.ripples(),
               frame.reflected ? reflections_->texture() : 0, frame.underwater);
    Count(1, sea_->triangles());
  }
  if (frame.underwater) {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    DrawShafts(frame.camera, frame.atmosphere, clock_);
    EndBlendMode();
    rlEnableDepthMask();
  } else if (sea_ && parts_.water && parts_.figures) {
    DrawSubmerged(frame);
  }
}

void Renderer::DrawLighthouses(const Frame& frame) const {
  if (!parts_.effects) {
    return;
  }
  for (const Lamp& lamp : lighthouses_) {
    const float away = Vector3Distance(lamp.at, camera_.position);
    const float strength =
        frame.atmosphere.lamplight *
        std::clamp(1.2f - away / (1.6f * frame.atmosphere.fog_far), 0.0f, 1.0f);
    if (strength > 0.0f) {
      constexpr float kRound = 0.35f;
      DrawBeams(lamp.at, kRound * clock_, lamp.light, strength,
                camera_.position);
      ++work_.draws;
    }
  }
}

void Renderer::DrawFallingWater(const Frame& frame) const {
  if (!parts_.water) {
    return;
  }
  if (falls_) {
    shadow_map_->Shade(falls_->shader(), frame.strength);
    falls_->Draw(camera_, frame.seen, clock_);
    if (sky_land_) {
      work_.draws += falls_->DrawSky(camera_, AboveLand(frame.seen), clock_,
                                     sky_land_->Lifts());
    }
    Count(1, falls_->triangles());
  }
  if (spills_) {
    const Mask mask(true);
    glow_map_->Shade(spills_->shader());
    spills_->Draw(camera_, frame.seen, clock_);
    Count(1, spills_->triangles());
  }
}

void Renderer::DrawWeather(const Frame& frame) const {
  if (!parts_.weather || frame.underwater) {
    return;
  }
  weather_->Draw(frame.camera, frame.atmosphere,
                 kStyle.inks * frame.atmosphere.inked > 0.5f
                     ? RainStrokes::kCarved
                     : RainStrokes::kFlat);
}

void Renderer::DrawEffects(const Frame& frame) const {
  if (!parts_.effects) {
    return;
  }
  if (!frame.underwater) {
    fireworks_->Draw(frame.atmosphere);
    Count(1, fireworks_->triangles());
  }
  if (terrain_) {
    DrawCampfires(campfires_, *terrain_, frame.camera, frame.atmosphere, shown_,
                  weather_->wetness(), clock_);
    DrawFlames(flames_, frame.camera, frame.atmosphere, clock_);
    std::vector<Chimney> smoking = chimneys_;
    std::erase_if(smoking, [this](const Chimney& chimney) {
      return CutAway(chimney.at);
    });
    DrawChimneys(smoking, frame.camera, frame.atmosphere, shown_, clock_);
    DrawAblaze(Ablazes(figures_), *terrain_, frame.camera, clock_);
  }
  fx_->DrawGhosts(*characters_, character_shader_);
  if (terrain_) {
    fx_->DrawLight(frame.atmosphere);
    // The alpha of a distortion is its kind, read by combine.frag.
    const Mask mask(true);
    fx_->DrawBends(heat_);
    work_.triangles += fx_->triangles();
  }
}

void Renderer::DrawOpaque(const Frame& frame) const {
  {
    const Solid solid;
    if (terrain_ && parts_.sky && !frame.underwater) {
      sky_dome_->Draw(frame.camera, frame.atmosphere, clock_);
    }
    DrawVegetation(frame);
    DrawLand(frame);
  }
  DrawMarks(frame);
  if (parts_.props) {
    DrawProps(frame);
  }
  if (parts_.figures) {
    DrawFigures(frame);
  }
  if (parts_.props) {
    DrawDrops(frame);
  }
  if (terrain_ && parts_.effects) {
    fx_->DrawSolid();
  }
  const Solid solid;
  DrawLiveMeshes();
}

void Renderer::DrawTransparent(const Frame& frame) const {
  const Mask mask(false);
  if (terrain_) {
    DrawGroundMarks(frame, *terrain_);
  }
  DrawSea(frame);
  DrawLighthouses(frame);
  // After the sea, which covers their lower ends.
  DrawFallingWater(frame);
  DrawGlass();
  {
    const Mask faded(true);
    DrawFaded();
  }
  DrawWeather(frame);
  DrawEffects(frame);
}

void Renderer::Draw() const {
  work_ = {};
  const Tally before = DrawnSoFar();
  Frame frame = StartFrame();
  if (frame.strength > 0.0f) {
    DrawShadowMap(frame.atmosphere);
  }
  // Flush raylib's batch for correct counts.
  rlDrawRenderBatchActive();
  work_.shadows = DrawnSoFar() - before;
  if (frame.underwater) {
    const std::array<float, 3>& deep = frame.atmosphere.sky;
    ClearBackground(ColorFromNormalized({deep[0], deep[1], deep[2], 1.0f}));
  } else {
    Clear();
  }
  ShadeFrame(frame);
  rlDrawRenderBatchActive();
  const Tally unmirrored = DrawnSoFar();
  frame.reflected = DrawReflections(frame.camera, frame.atmosphere);
  rlDrawRenderBatchActive();
  work_.mirror = DrawnSoFar() - unmirrored;
  BeginMode3D(frame.camera);
  // The matrices of BeginMode3D().
  frame.view_projection =
      MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
  DrawOpaque(frame);
  DrawTransparent(frame);
  EndMode3D();
  work_.world = DrawnSoFar() - before - work_.shadows - work_.mirror;
}

void Renderer::LightAlone() const {
  constexpr float kNone = 0.0f;
  constexpr Vector3 kNowhere{0.0f, 0.0f, 0.0f};
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    for (const char* name : {"cloudShade", "landHalf"}) {
      SetShaderValue(shader, GetShaderLocation(shader, name), &kNone,
                     SHADER_UNIFORM_FLOAT);
    }
    SetShaderValue(shader, GetShaderLocation(shader, "glowPlace"), &kNowhere,
                   SHADER_UNIFORM_VEC3);
    shadow_map_->Shade(shader, 0.0f);
  }
}

void Renderer::BeginPreview(const Camera3D& camera, bool lit) const {
  // Alpha 0, for the UI's background to show.
  ClearBackground(
      ColorFromNormalized({kPreviewBackground[0], kPreviewBackground[1],
                           kPreviewBackground[2], 0.0f}));
  Atmosphere preview = LookOf(0).atmosphere;
  preview.sky = kPreviewBackground;
  if (!lit) {
    preview = {.sky = kPreviewBackground,
               .fog_near = preview.fog_near,
               .fog_far = preview.fog_far,
               .sun = preview.sun,
               .ambient = {1.0f, 1.0f, 1.0f}};
  }
  SetAtmosphere(cube_shader_, preview);
  SetAtmosphere(character_shader_, preview);
  LightAlone();
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    ShadeStyle(shader, preview, camera, clock_);
  }
  BeginMode3D(camera);
}

void Renderer::DrawPreview(const Figure& figure, const Camera3D& camera) const {
  BeginPreview(camera);
  DrawFigure(figure);
  EndMode3D();
}

void Renderer::DrawPreview(const std::vector<Figure>& figures, Fx& fx,
                           const Terrain& ground,
                           const Camera3D& camera) const {
  const Look look = LookOf(0);
  GatherEffects(fx,
                {.terrain = ground,
                 .characters = *characters_,
                 .atmosphere = look.atmosphere,
                 .look = look},
                camera);
  BeginPreview(camera);
  for (const Figure& figure : figures) {
    DrawFigure(figure);
  }
  fx.DrawSolid();
  DrawAblaze(Ablazes(figures), ground, camera, clock_);
  fx.DrawGhosts(*characters_, character_shader_);
  fx.DrawLight(look.atmosphere);
  EndMode3D();
}

void Renderer::DrawUnlit(const Figure& figure, const Camera3D& camera,
                         bool on_head) const {
  BeginPreview(camera, false);
  if (on_head) {
    Figure bare = figure;
    bare.body = true;
    bare.wearing.clear();
    if (bare.features) {
      bare.features->hair = -1;
    }
    rlDrawRenderBatchActive();
    rlColorMask(false, false, false, false);
    // Slightly smaller, which avoids z-fighting with the equipment.
    rlPushMatrix();
    rlTranslatef(0.0f, -0.01f, 0.0f);
    rlScalef(0.99f, 0.985f, 0.99f);
    DrawFigure(bare);
    rlPopMatrix();
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, true);
  }
  DrawFigure(figure);
  EndMode3D();
}

void Renderer::DrawUnlit(uint32_t item, const Camera3D& camera) const {
  BeginPreview(camera, false);
  const auto pet = pet_looks_.find(item);
  if (pet != pet_looks_.end()) {
    pet->second->Draw(Figure{}, WHITE);
  } else if (const auto mount = mount_looks_.find(item);
             mount != mount_looks_.end()) {
    mount->second->Draw(Figure{}, WHITE);
  } else {
    characters_->DrawItem(item);
  }
  EndMode3D();
}

const Characters* Renderer::LooksFor(const Figure& figure) const {
  if (figure.monster) {
    const auto kind = monsters_.find(figure.kind);
    return kind != monsters_.end() ? kind->second.get() : nullptr;
  }
  if (figure.npc) {
    const auto kind = npc_looks_.find(figure.kind);
    if (kind != npc_looks_.end()) {
      return kind->second.get();
    }
  }
  return characters_.get();
}

std::optional<Gait> Renderer::GaitOf(const Figure& figure) const {
  const Characters* looks = LooksFor(figure);
  return looks != nullptr ? looks->GaitOf(figure) : std::nullopt;
}

Characters::ItemFaces Renderer::FacesOf(uint32_t item) const {
  for (const auto* looks : {&pet_looks_, &mount_looks_}) {
    if (const auto body = looks->find(item); body != looks->end()) {
      return {.faces = body->second->BodyFaces()};
    }
  }
  return characters_->FacesOf(item);
}

const Model& Renderer::ModelOf(const Cube& cube) const {
  return cube.shape == Shape::kDisc      ? disc_
         : cube.shape == Shape::kSpire   ? spire_
         : cube.shape == Shape::kRock    ? rock_
         : cube.shape == Shape::kCrystal ? crystal_
                                         : cube_;
}

Matrix Renderer::PlaceOf(const Cube& cube) const {
  const Vector3& at = cube.position;
  const Matrix size = MatrixScale(cube.size.x, cube.size.y, cube.size.z);
  if (!cube.drifts) {
    return size * MatrixRotateY(cube.yaw * DEG2RAD) *
           MatrixTranslate(at.x, at.y, at.z);
  }
  const uint32_t seed =
      Hash(static_cast<uint32_t>(std::lround(cube.position.x * 10.0f)),
           static_cast<int32_t>(std::lround(cube.position.z * 10.0f)), 7);
  const auto roll = [seed](int die, int round) {
    return static_cast<float>(Hash(seed, die, round) & 0xffff) / 65535.0f;
  };
  const float t = clock_;
  const float way = roll(1, 0) < 0.5f ? -1.0f : 1.0f;
  const float spin = way * (40.0f + 30.0f * roll(2, 0)) * t + cube.yaw;
  float rise = 0.3f + 0.1f * std::sin(1.1f * t + 6.2832f * roll(0, 0));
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
  const Quaternion turn = QuaternionMultiply(
      QuaternionFromAxisAngle(level, flip * DEG2RAD),
      QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, spin * DEG2RAD));
  return size * QuaternionToMatrix(turn) *
         MatrixTranslate(at.x, at.y + rise, at.z);
}

void Renderer::DrawTextured(const Cube& cube) const {
  const Model& model = ModelOf(cube);
  Material& material = model.materials[0];
  material.maps[MATERIAL_MAP_DIFFUSE].color = cube.color;
  Texture2D& diffuse = material.maps[MATERIAL_MAP_DIFFUSE].texture;
  const Texture2D plain = std::exchange(diffuse, cube.texture);
  const auto set = [this](const char* name, float value) {
    SetShaderValue(cube_shader_, GetShaderLocation(cube_shader_, name), &value,
                   SHADER_UNIFORM_FLOAT);
  };
  set("tile", cube.tile);
  set("stone", cube.stone);
  set("emission", cube.glow);
  DrawMesh(model.meshes[0], material, PlaceOf(cube));
  for (const char* name : {"tile", "stone", "emission"}) {
    set(name, 0.0f);
  }
  diffuse = plain;
}

void Renderer::DrawFigure(const Figure& figure) const {
  if (figure.dissolve >= 1.0f) {
    return;
  }
  alone_.Clear();
  AddFigure(figure, alone_);
  alone_.Send();
  alone_.Draw(character_shader_);
}

void Renderer::AddCube(const Cube& cube, float dissolve,
                       Instances& into) const {
  into.Add(ModelOf(cube).meshes[0], PlaceOf(cube),
           {.color = cube.color,
            .emission = cube.glow,
            .dissolve = dissolve,
            .stone = cube.stone});
}

void Renderer::AddFigure(const Figure& figure, Instances& into,
                         Instances* cells) const {
  if (figure.tower) {
    const Color stone = tower_look_.stone() != 0 ? GetColor(tower_look_.stone())
                                                 : LookOf(land_).rock;
    for (const Cube& cube : TowerCubes(figure, stone, tower_look_.cut())) {
      AddCube(cube, figure.dissolve, into);
    }
    return;
  }
  if (figure.spider) {
    const std::vector<SpiderPart> parts = spiders_.Parts(figure);
    for (const SpiderPart& part : parts) {
      into.Add(MeshOf(part), part.transform,
               {.color = part.color,
                .emission = part.glow,
                .dissolve = figure.dissolve});
    }
    if (figure.corrupted && cells != nullptr) {
      AddSpiderCells(figure, parts, *cells);
    }
    return;
  }
  const Characters* looks = LooksFor(figure);
  const Color color = ColorOf(figure);
  if (looks != nullptr && looks->size() > 0) {
    looks->Draw(figure, color, into, cells);
    if (parts_.cloaks) {
      cloaks_->Draw(figure, color, into);
    }
    return;
  }
  const Vector3& at = figure.position;
  AddCube({.position = {at.x, at.y + 0.5f, at.z},
           .size = {1.0f, 1.0f, 1.0f},
           .color = color},
          figure.dissolve, into);
}

const Mesh& Renderer::MeshOf(const SpiderPart& part) const {
  switch (part.shape) {
    case SpiderPart::Shape::kLimb:
      return limb_.meshes[0];
    case SpiderPart::Shape::kSkull:
      return skull_.meshes[0];
    case SpiderPart::Shape::kTaper:
      return taper_.meshes[0];
    case SpiderPart::Shape::kAbdomen:
      return abdomen_.meshes[0];
    case SpiderPart::Shape::kBall:
      break;
  }
  return ball_.meshes[0];
}

void Renderer::AddSpiderCells(const Figure& figure,
                              std::span<const SpiderPart> parts,
                              Instances& into) const {
  std::vector<RigidPart> rigid;
  rigid.reserve(parts.size());
  for (const SpiderPart& part : parts) {
    rigid.push_back({.mesh = &MeshOf(part),
                     .transform = part.transform,
                     .color = part.color});
  }
  constexpr uint32_t kVariants = 3;
  constexpr float kAcross = 2.0f;
  const uint32_t variant = figure.id % kVariants;
  std::unique_ptr<PartCells>& cells = spider_cells_[{figure.kind, variant}];
  if (cells == nullptr) {
    cells = std::make_unique<PartCells>(rigid, figure.position,
                                        kAcross * figure.height, variant + 1);
  }
  cells->Add(rigid, CellLook(figure.id, figure.dissolve, WHITE), into);
}

void Renderer::Gather() const {
  cubes_drawn_.Clear();
  cubes_added_.clear();
  textured_.clear();
  for (const std::vector<Cube>* cubes : {&cubes_, &stones_}) {
    for (const Cube& cube : *cubes) {
      if (cube.texture.id != 0) {
        textured_.push_back(&cube);
        continue;
      }
      cubes_drawn_.Group();
      cubes_added_.push_back(&cube);
      AddCube(cube, 0.0f, cubes_drawn_);
    }
  }
  cubes_drawn_.Send();

  bodies_drawn_.Clear();
  cells_drawn_.Clear();
  bodies_.clear();
  const auto gather = [this](const Figure& figure, bool pet, const auto& add) {
    if (figure.dissolve >= 1.0f) {
      return;
    }
    const bool crumbles = Crumbles(figure);
    bodies_drawn_.Group();
    cells_drawn_.Group();
    bodies_.push_back({.figure = &figure, .pet = pet, .casts = !crumbles});
    add(figure);
    if (!crumbles) {
      return;
    }
    const float tall = HeightOf(figure);
    Figure whole = figure;
    whole.dissolve = 0.0f;
    for (Loose& loose : whole.loose) {
      if (loose.dissolve < 1.0f) {
        loose.where.at.y -= tall * loose.dissolve;
        loose.dissolve = 0.0f;
      }
    }
    bodies_drawn_.Group();
    cells_drawn_.Group();
    bodies_.push_back({.figure = &figure, .pet = pet, .seen = false});
    const float lowered = 1.2f * tall * figure.dissolve;
    bodies_drawn_.set_lowered(lowered);
    cells_drawn_.set_lowered(lowered);
    add(whole);
    bodies_drawn_.set_lowered(0.0f);
    cells_drawn_.set_lowered(0.0f);
  };
  if (!parts_.figures) {
    return;
  }
  for (const std::vector<Figure>* figures : {&figures_, &leaving_}) {
    for (const Figure& figure : *figures) {
      gather(figure, false, [this](const Figure& posed) {
        AddFigure(posed, bodies_drawn_, &cells_drawn_);
      });
    }
  }
  const auto add_pet = [&](const Characters& looks, const Figure& figure) {
    gather(figure, true, [&](const Figure& posed) {
      looks.Draw(posed, WHITE, bodies_drawn_);
    });
  };
  for (const auto& [owner, pet] : pets_) {
    const auto looks = pet_looks_.find(pet.item);
    if (looks != pet_looks_.end() && looks->second->size() > 0) {
      add_pet(*looks->second, pet.figure);
    }
  }
  for (const auto& [item, horse] : mounts_) {
    add_pet(*mount_looks_.at(item), horse);
  }
  bodies_drawn_.Send();
  cells_drawn_.Send();
}

int Renderer::DrawCubes(
    Shader shader,
    const std::function<bool(Vector3 at, float reach)>& shown) const {
  int drawn = 0;
  const auto counts = [&](const Cube& cube) {
    const bool counted = shown(cube.position, Vector3Length(cube.size));
    drawn += counted ? 1 : 0;
    return counted;
  };
  cubes_drawn_.Draw(shader,
                    [&](int group) { return counts(*cubes_added_[group]); });
  for (const Cube* cube : textured_) {
    if (counts(*cube)) {
      DrawTextured(*cube);
    }
  }
  return drawn;
}

int Renderer::DrawBodies(
    Shader shader, bool shadows,
    const std::function<bool(const Figure&)>& shown) const {
  const auto in_pass = [&](int group) {
    const Body& body = bodies_[group];
    return (shadows ? body.casts : body.seen) && shown(*body.figure);
  };
  int drawn = 0;
  cells_drawn_.Draw(cell_shaders_[0], in_pass);
  bodies_drawn_.Draw(shader, [&](int group) {
    const bool counted = in_pass(group);
    drawn += counted && !bodies_[group].pet ? 1 : 0;
    return counted;
  });
  return drawn;
}

void Renderer::DrawSubmerged(const Frame& frame) const {
  if (std::ranges::none_of(figures_, [](const Figure& figure) {
        return figure.swim != Swim::kNone;
      })) {
    return;
  }
  const Liquid sea = LookOf(land_).sea;
  const Vector4 deep = ColorNormalize(sea.deep);
  const auto set = [this](const char* name, const void* value, int type) {
    SetShaderValue(submerged_shader_,
                   GetShaderLocation(submerged_shader_, name), value, type);
  };
  set("eye", &frame.camera.position, SHADER_UNIFORM_VEC3);
  set("seconds", &clock_, SHADER_UNIFORM_FLOAT);
  set("height", &sea.height, SHADER_UNIFORM_FLOAT);
  set("deep", &deep, SHADER_UNIFORM_VEC4);
  set("sunlight", frame.atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  set("ambient", frame.atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  rlSetBlendFactors(RL_ONE, RL_ONE, RL_MIN);
  BeginBlendMode(BLEND_CUSTOM);
  bodies_drawn_.Draw(
      submerged_shader_,
      [&](int group) {
        const Body& body = bodies_[group];
        const Figure& figure = *body.figure;
        return body.seen && figure.swim != Swim::kNone &&
               InView(frame, figure.position,
                      std::max(kFigureReach, 1.5f * figure.height));
      },
      Instances::Blending::kCallers);
  EndBlendMode();
  rlEnableDepthMask();
}

void Renderer::Clear() const {
  const std::array<float, 3>& sky = atmosphere_.sky;
  ClearBackground(ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f}));
}

}  // namespace nanommo
