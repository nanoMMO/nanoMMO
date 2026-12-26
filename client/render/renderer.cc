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
#include "client/render/scene.h"
#include "client/scenery/chunks.h"
#include "client/scenery/far_land.h"
#include "client/scenery/gate.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky.h"
#include "client/scenery/towers.h"
#include "client/scenery/underwater.h"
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
// Meters to the player's chest below which the player is hidden.
constexpr float kOutOfYourHead = 1.1f;
// Meters. Props and figures beyond this have no reflection.
constexpr float kMirrored = 40.0f;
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

const LandScene& Dereferenced(const std::unique_ptr<LandScene>& scene) {
  return *scene;
}

// Whether something at a place is in the territory of a land. Without a land,
// it stands anywhere.
bool Stands(const LandScene* land, Vector3 at) {
  return land == nullptr || land->Has(at);
}

// Whether the figure or a detached limb is partly dissolved.
bool Crumbles(const Figure& figure) {
  return figure.dissolve > 0.0f ||
         std::ranges::any_of(figure.loose, [](const Loose& loose) {
           return loose.dissolve > 0.0f && loose.dissolve < 1.0f;
         });
}

// Those in the territory of a land.
std::vector<Ablaze> Ablazes(const std::vector<Figure>& figures,
                            const Territory& territory = {}) {
  constexpr float kPlayerTall = 1.8f;
  std::vector<Ablaze> ablaze;
  for (const Figure& figure : figures) {
    if (figure.burning && figure.dissolve < 1.0f &&
        territory.Has(figure.position.x, figure.position.z)) {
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
  std::vector<std::pair<Terrain, int>> lands;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    lands.emplace_back(scene->terrain(), scene->land());
  }
  for (std::size_t k = 0; k < lands.size(); ++k) {
    const auto& [terrain, land] = lands[k];
    if (k == 0) {
      set_terrain(terrain, land);
    } else {
      Add(Build(terrain, land));
    }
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
  scenes_.clear();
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
  const auto built = [this](std::string_view part) {
    if (progress_) {
      progress_(part);
    }
  };
  scenes_.clear();
  followed_ = nullptr;
  Empty();
  built("the last land");
  Add(Build(terrain, land));
  built("lights and movers");
}

std::unique_ptr<LandScene> Renderer::Build(const Terrain& terrain, int land,
                                           bool aloft) const {
  return std::make_unique<LandScene>(
      terrain, land,
      LandScene::Sources{.world = world_,
                         .clockwork = clockwork_,
                         .rig = rig_,
                         .bodies = monster_bodies_},
      cube_shader_, aloft, progress_);
}

void Renderer::Add(std::unique_ptr<LandScene> scene) {
  const LandScene& added = *scene;
  for (const Shader& shader : added.ShadowedShaders()) {
    shadow_map_->Shade(shader, 0.0f);
  }
  if (scenes_.empty()) {
    atmosphere_ = added.look().atmosphere;
    cloud_seed_ = added.terrain().seed();
    weather_->Clear();
  }
  scenes_.push_back(std::move(scene));
  ShareOut();
  FollowLand();
  if (gated_) {
    HangGates(added);
  }
}

void Renderer::Remove(int land) {
  if (followed_ != nullptr && followed_->land() == land) {
    followed_ = nullptr;
  }
  std::erase_if(scenes_, [land](const std::unique_ptr<LandScene>& scene) {
    return scene->land() == land;
  });
  ShareOut();
  FollowLand();
  if (gated_) {
    set_gates();
  }
}

void Renderer::ShareOut() {
  std::vector<Territory> tiles;
  std::vector<Sight> sights;
  std::vector<SkyIsland> islands;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    const Terrain& terrain = scene->terrain();
    tiles.push_back(SquareOf(terrain));
    scene->set_first_sight(static_cast<int>(sights.size()));
    std::ranges::copy(scene->sights(), std::back_inserter(sights));
    std::ranges::copy(terrain.shape().sky_islands, std::back_inserter(islands));
  }
  const std::vector<Territory> territories = Divide(tiles);
  for (std::size_t k = 0; k < scenes_.size(); ++k) {
    scenes_[k]->set_territory(territories[k], !islands.empty());
  }
  glow_map_->set_sights(sights);
  sky_dome_->Gather(cloud_seed_, std::move(islands));
}

void Renderer::FollowLand() {
  const LandScene* here = Here();
  if (here == nullptr || here == followed_) {
    return;
  }
  followed_ = here;
  weather_->set_land(here->terrain(), here->land());
  weather_->set_falls(here->plunges());
  weather_->set_spouts(here->spouts());
  limbs_.set_land(here->terrain());
}

LandScene* Renderer::SceneAt(float x, float z) const {
  const auto found = std::ranges::find_if(
      scenes_, [&](const std::unique_ptr<LandScene>& scene) {
        return scene->territory().Has(x, z);
      });
  if (found != scenes_.end()) {
    return found->get();
  }
  // Past all numbers that Territory has.
  return scenes_.empty() ? nullptr : scenes_.front().get();
}

const Terrain* Renderer::TerrainAt(float x, float z) const {
  const LandScene* scene = SceneAt(x, z);
  return scene != nullptr ? &scene->terrain() : nullptr;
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
  gated_ = false;
}

std::vector<Playing> Renderer::playing() const {
  std::vector<Playing> playing;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->Play(clock_, playing);
  }
  return playing;
}

std::vector<Plunge> Renderer::plunges() const {
  std::vector<Plunge> plunges;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    std::ranges::copy(scene->plunges(), std::back_inserter(plunges));
  }
  return plunges;
}

std::vector<Vector3> Renderer::campfires() const {
  std::vector<Vector3> campfires;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    std::ranges::copy(scene->campfires(), std::back_inserter(campfires));
  }
  return campfires;
}

const std::vector<Bulk>& Renderer::bulks() const {
  static const std::vector<Bulk> kNone;
  const LandScene* here = Here();
  return here != nullptr ? here->bulks() : kNone;
}

int Renderer::inside() const {
  const LandScene* here = Here();
  return here != nullptr ? here->inside() : -1;
}

bool Renderer::has_hall() const {
  return std::ranges::any_of(scenes_, &LandScene::has_hall, Dereferenced);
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
        LandScene* land = SceneAt(figure.position.x, figure.position.z);
        if (land != nullptr && figure.swim == Swim::kNone) {
          land->Splash(figure.position, 0.6f * hard);
        }
      }
    }
  }
  if (!scenes_.empty() && clock_ - splashed_ >= kSplashing) {
    splashed_ = clock_;
    ++splashes_;
    for (const Plunge& plunge : plunges()) {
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
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->FollowSwimmers(figures);
  }
  Float(figures);
  wake_.Settle(clock_, camera_.position.x, camera_.position.z);
  for (Figure& figure : figures) {
    if (const LandScene* land = SceneAt(figure.position.x, figure.position.z)) {
      figure.position.y += land->LiftAt(figure.position);
      figure.slope = SlopeUnder(figure, land->terrain()) + figure.leap.tilt;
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

void Renderer::Float(std::vector<Figure>& figures) const {
  for (Figure& figure : figures) {
    const Vector3& at = figure.position;
    const LandScene* land = SceneAt(at.x, at.z);
    if (land != nullptr && figure.afloat > 0.0f) {
      const float share = figure.afloat * std::exp(1.5f * figure.elevation);
      const Vector3 wave = land->WaterAt(at.x, at.z, clock_);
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
    const Terrain* terrain = TerrainAt(telegraph.at.x, telegraph.at.z);
    const Vector3 middle = {telegraph.at.x + reach * std::sin(telegraph.yaw),
                            terrain != nullptr
                                ? terrain->Height({.x = telegraph.at.x,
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
  if (scenes_.empty()) {
    return;
  }
  cubes_.clear();
  knots_->Clear();
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    HangGates(*scene);
  }
  gated_ = true;
}

void Renderer::HangGates(const LandScene& scene) {
  std::ranges::move(GateCubes(scene.terrain(), scene.land()),
                    std::back_inserter(cubes_));
  knots_->Hang(scene.terrain(), scene.land());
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
    const Terrain* terrain = TerrainAt(at.x, at.z);
    if (terrain != nullptr &&
        terrain->Height(at.x, at.z) < Terrain::kSeaLevel + 0.3f) {
      wake_.Splash(at.x, at.z, std::min(0.2f * reach, 1.0f), clock_);
    } else {
      weather_->Scatter(at, 0.4f * reach, 0.5f);
    }
  }
  const LandScene* here = Here();
  spiders_.Update(figures_, seconds,
                  here != nullptr ? &here->terrain() : nullptr);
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
  constexpr float kFirst = 0.6f;
  constexpr float kApart = 0.26f;
  constexpr int kMost = 9;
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
  const auto depth = [this, &owner](Vector3 at) {
    const Terrain* terrain = TerrainAt(at.x, at.z);
    return terrain != nullptr
               ? terrain->Depth({.x = at.x, .z = at.z, .storey = owner.storey})
               : 0.0f;
  };
  return std::max(depth(owner.position),
                  depth(pet.item != 0 ? pet.figure.position : HeelOf(owner)));
}

void Renderer::Follow(Figure& pet, const Figure& owner, float seconds) const {
  Heel(pet, owner, seconds);
  const Vector3& at = owner.position;
  pet.position.y = at.y;
  const Terrain* ground = TerrainAt(at.x, at.z);
  const Terrain* own = TerrainAt(pet.position.x, pet.position.z);
  if (ground != nullptr &&
      (owner.riding || owner.elevation > 0.0f ||
       at.y <= ground->HeightUnder(at.x, at.y, at.z) + kOnTheGround)) {
    pet.position.y = own->HeightUnder(pet.position.x, at.y, pet.position.z);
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

std::vector<Passer> Renderer::Passers() const {
  std::vector<Passer> passers;
  for (const Figure& figure : figures_) {
    if (figure.to != protocol::MOTION_DEAD) {
      passers.push_back(
          {.at = figure.position,
           .opens = !figure.monster &&
                    (!figure.npc || figure.to == protocol::MOTION_WALK)});
    }
  }
  return passers;
}

void Renderer::AnimateScenery(float seconds) {
  cloaks_->Update(figures_, *characters_, saddles_, camera_,
                  {shown_.wind_x(), 0, shown_.wind_z()}, seconds);
  if (scenes_.empty()) {
    return;
  }
  const std::vector<Passer> passers = Passers();
  const std::vector<Foot> feet = Feet();
  const LandScene::Motion motion{.seconds = seconds,
                                 .wall_clock = wall_clock_.value_or(clock_),
                                 .wind = {shown_.wind_x(), shown_.wind_z()},
                                 .day = shown_.day(),
                                 .camera = camera_,
                                 .passers = passers,
                                 .feet = feet,
                                 .blighted = blighted_};
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->Animate(motion);
  }
}

float Renderer::DarknessIn(int land) const {
  return sky_ && showing_.day_night && BiomeOf(land).has_night()
             ? Darkness(shown_.day())
             : 0.0f;
}

void Renderer::UpdateAtmosphere(float seconds) {
  const LandScene* here = Here();
  const int land = here != nullptr ? here->land() : 0;
  const world::Biome& biome = BiomeOf(land);
  atmosphere_ =
      sky_ ? AtmosphereUnder(land, blend_.coming(), showing_, blend_.going())
           : LookOf(land).atmosphere;
  atmosphere_.wetness = weather_->wetness();
  // Wall clock, as for the server's days.
  atmosphere_.moon_phase =
      MoonPhase(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count());
  if (adjust_) {
    adjust_(atmosphere_);
  }
  const float dark = DarknessIn(land);
  Paint(atmosphere_, biome, dark);
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->AnimateFlocks(seconds, camera_.position, DarknessIn(scene->land()),
                         figures_);
  }
  if (!soft_light_) {
    atmosphere_.haze = 0.0f;
  }
  if (here != nullptr) {
    TakeAir(*here, atmosphere_);
  }
  const bool rainy = showing_.weather && !biome.has_winter() &&
                     (shown_.weather() == protocol::WEATHER_RAIN ||
                      shown_.weather() == protocol::WEATHER_STORM);
  atmosphere_.raining = rainy ? shown_.strength() : 0.0f;
  if (sky_ && showing_.day_night && biome.has_night() &&
      atmosphere_.moon <= 0.0f) {
    atmosphere_.rainbow =
        Rainbow(atmosphere_.wetness, atmosphere_.raining, atmosphere_.sun[1]);
  }
}

void Renderer::Animate(float seconds) {
  FollowLand();
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->Follow(camera_, follows_, seconds);
  }
  wires_.Update(seconds);
  AnimateFigures(seconds);
  MovePets(seconds);
  knots_->Update(seconds, camera_.target);
  tower_magic_.Update(figures_, seconds, [this](Vector3 at, Color color) {
    weather_->Scatter(at, 1.2f, 0.8f, color);
  });
  ComeAndGo(seconds);
  clock_ += seconds;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->FollowIndoors(camera_.target, seconds);
    scene->AnimateWater(seconds, clock_, camera_, figures_, wake_.ripples());
  }
  UpdateWeather(seconds);
  AnimateScenery(seconds);
  UpdateAtmosphere(seconds);
  Strike();
  fireworks_->Shine(camera_.target, atmosphere_);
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
  if (LandScene* here = Here()) {
    here->set_lit_pane(terminal, share);
  }
}

std::vector<Shader> Renderer::SharedShaders() const {
  std::vector<Shader> shaders = {cube_shader_, character_shader_};
  if (!scenes_.empty()) {
    shaders.push_back(bark_shader_);
  }
  if (std::ranges::any_of(scenes_, &LandScene::parts, Dereferenced)) {
    shaders.push_back(parting_shader_);
  }
  return shaders;
}

std::vector<Shader> Renderer::WorldShaders() const {
  std::vector<Shader> shaders = SharedShaders();
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    if (scene->castle() != nullptr) {
      shaders.push_back(scene->castle()->shader());
    }
  }
  return shaders;
}

void Renderer::set_hall(std::unique_ptr<Castle> hall, std::vector<Bulk> bulks) {
  LandScene* here = Here();
  if (here == nullptr) {
    return;
  }
  if (hall) {
    shadow_map_->Shade(hall->shader(), 0.0f);
  }
  here->set_hall(std::move(hall), std::move(bulks));
}

float Renderer::ShadowStrength(const Atmosphere& atmosphere) const {
  if (!shadows_ || scenes_.empty() || !shadow_map_->ready()) {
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

std::vector<LandScene*> Renderer::Nearest() const {
  std::vector<std::pair<float, LandScene*>> lands;
  lands.reserve(scenes_.size());
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    const Territory tile = SquareOf(scene->terrain());
    const Vector3& eye = camera_.position;
    lands.emplace_back(
        std::hypot(eye.x - std::clamp(eye.x, tile.west, tile.east),
                   eye.z - std::clamp(eye.z, tile.north, tile.south)),
        scene.get());
  }
  std::ranges::stable_sort(lands, {}, &std::pair<float, LandScene*>::first);
  std::vector<LandScene*> nearest;
  nearest.reserve(lands.size());
  std::ranges::copy(lands | std::views::values, std::back_inserter(nearest));
  return nearest;
}

void Renderer::TakeAir(const LandScene& land, Atmosphere& air) const {
  air.snowed = land.snowed();
  air.sea_glow =
      soft_light_ ? land.sea_glow() : std::array<float, 3>{0.0f, 0.0f, 0.0f};
}

RenderFrame Renderer::Over(const LandScene& land,
                           const RenderFrame& frame) const {
  RenderFrame over = frame;
  if (&land != Here() && !frame.underwater) {
    TakeAir(land, over.atmosphere);
    TakeAir(land, over.seen);
  }
  return over;
}

void Renderer::ShadeLand(Shader shader, const LandScene& land,
                         const Atmosphere& air) {
  land.ground_map().Shade(shader);
  SetShaderValue(shader, GetShaderLocation(shader, "snowed"), air.snowed.data(),
                 SHADER_UNIFORM_VEC4);
  SetShaderValue(shader, GetShaderLocation(shader, "seaGlow"),
                 air.sea_glow.data(), SHADER_UNIFORM_VEC3);
}

RenderFrame Renderer::Enter(const LandScene& land,
                            const RenderFrame& frame) const {
  RenderFrame over = Over(land, frame);
  if (entered_ == &land) {
    return over;
  }
  entered_ = &land;
  land.ground_map().Bind();
  for (const Shader& shader : SharedShaders()) {
    ShadeLand(shader, land, over.seen);
  }
  const Vector4 ember =
      ColorNormalize(GetColor(BiomeOf(land.land()).flakes().edge()));
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "ember"), &ember,
                   SHADER_UNIFORM_VEC3);
  }
  return over;
}

void Renderer::ForLands(
    const RenderFrame& frame,
    const std::function<void(LandScene&, const RenderFrame&)>& draw,
    Order order) const {
  std::vector<LandScene*> lands = Nearest();
  if (order == Order::kFarFirst) {
    std::ranges::reverse(lands);
  }
  for (LandScene* land : lands) {
    draw(*land, Enter(*land, frame));
  }
}

void Renderer::ForPlaces(
    const RenderFrame& frame,
    const std::function<void(const LandScene*, const RenderFrame&)>& draw)
    const {
  if (scenes_.empty()) {
    draw(nullptr, frame);
    return;
  }
  ForLands(frame, [&](const LandScene& land, const RenderFrame& over) {
    draw(&land, over);
  });
}

void Renderer::DrawShadowMap(const RenderFrame& frame) const {
  ShadowMap& map = *shadow_map_;
  const Atmosphere& air = frame.atmosphere;
  // The camera without shake, which keeps the shadows stable.
  map.Begin(camera_, air.light_from.value_or(air.sun));
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->DrawShadows(frame);
  }
  if (parts_.props) {
    work_.shadow_draws += DrawCubes(
        depth_shader_,
        [&map](Vector3 at, float reach) { return map.Covers(at, reach); });
    work_.shadow_draws +=
        drop_models_
            ->Draw(drops_,
                   [&](Vector3 at) {
                     return map.Covers(at, kDropReach) &&
                            Vector3Distance(at, camera_.target) < kDropShades;
                   })
            .draws;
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

bool Renderer::DrawReflections(const RenderFrame& frame) const {
  const Camera3D& camera = frame.camera;
  std::vector<const Sea*> seas;
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    if (scene->sea().mirrors()) {
      seas.push_back(&scene->sea());
    }
  }
  // The water is too far down for them from above.
  if (!reflections_on_ || !parts_.water || seas.empty() || frame.aloft > 0.5f ||
      camera.position.y <= Terrain::kSeaLevel) {
    return false;
  }
  LandScene::Mirror mirror{.camera = Mirrored(camera, Terrain::kSeaLevel),
                           .atmosphere = frame.atmosphere};
  mirror.atmosphere.fog_near *= kMistier;
  mirror.atmosphere.fog_far *= kMistier;
  const Vector3& under = mirror.camera.position;
  BeginMode3D(mirror.camera);
  const Matrix view_projection =
      MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
  // The water plane is the same for both cameras.
  std::erase_if(seas, [&](const Sea* sea) {
    return !sea->InView(under, view_projection, frame.atmosphere.fog_far);
  });
  if (seas.empty() || !reflections_->Begin()) {
    EndMode3D();
    return false;
  }
  const auto look = [this](const Vector3& eye, const Atmosphere& air) {
    for (const Shader& shader : WorldShaders()) {
      SetFog(shader, air);
      SetShaderValue(shader, GetShaderLocation(shader, "eye"), &eye,
                     SHADER_UNIFORM_VEC3);
    }
  };
  mirror.shows = [&](const BoundingBox& box, float farthest) {
    return InSight(box, under, view_projection, farthest) &&
           std::ranges::any_of(seas, [&](const Sea* sea) {
             return sea->Shows(box, camera.position);
           });
  };
  mirror.shows_near = [&](Vector3 at, float reach) {
    const Vector3 room{reach, reach, reach};
    return mirror.shows({Vector3Subtract(at, room), Vector3Add(at, room)},
                        kMirrored);
  };
  look(under, parts_.fog ? mirror.atmosphere : Unfogged(mirror.atmosphere));
  Clear();
  auto solid = std::make_optional<Unblended>();
  if (parts_.sky) {
    sky_dome_->Draw(mirror.camera, frame.atmosphere, clock_);
  }
  // The clipped projection would cut the sky dome.
  const Matrix whole = rlGetMatrixProjection();
  rlSetMatrixProjection(
      CutBelow(whole, rlGetMatrixModelview(), Terrain::kSeaLevel - kDip));
  ForLands(frame, [&](LandScene& land, const RenderFrame& over) {
    land.DrawMirrored(over, mirror);
  });
  solid.reset();
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    const auto shown = [&](Vector3 at, float reach) {
      return Stands(land, at) && mirror.shows_near(at, reach);
    };
    if (parts_.props) {
      work_.reflected_draws += DrawCubes(character_shader_, shown);
      work_.reflected_draws +=
          land->DrawAutomatons(character_shader_, mirror.shows_near).calls;
    }
    if (parts_.figures) {
      work_.reflected_draws +=
          DrawBodies(character_shader_, false, [&](const Figure& figure) {
            return shown(figure.position, kFigureReach);
          });
    }
  });
  if (parts_.effects) {
    fx_->DrawSolid(Billows::Pass::kReflection);
  }
  ForLands(
      frame,
      [&](LandScene& land, const RenderFrame& over) {
        land.DrawMirroredDetails(over, mirror, shown_, weather_->wetness());
      },
      Order::kFarFirst);
  if (parts_.effects) {
    fireworks_->Draw(frame.atmosphere);
  }
  reflections_->End();
  EndMode3D();
  look(camera_.position, frame.seen);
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
      const Terrain* terrain = TerrainAt(at.x, at.z);
      if (loose.dissolve < 1.0f && terrain != nullptr &&
          at.y - terrain->Height(at.x, at.z) < kLimbLies * figure.height) {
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

float Renderer::Aloft() const {
  const Vector3& eye = camera_.position;
  const Terrain* below = TerrainAt(eye.x, eye.z);
  if (below == nullptr ||
      std::ranges::none_of(scenes_, &LandScene::has_islands, Dereferenced)) {
    return 0.0f;
  }
  // Meters. The part of a hill above this counts as height, which keeps the fog
  // steady for a camera that flies over the land.
  constexpr float kHighGround = 10.0f;
  return AloftAt(eye.y - std::clamp(below->Height(eye.x, eye.z),
                                    Terrain::kSeaLevel, kHighGround));
}

float Renderer::LiftAt(Vector3 at) const {
  const LandScene* land = SceneAt(at.x, at.z);
  return land != nullptr ? land->LiftAt(at) : 0.0f;
}

void Renderer::set_drops(std::vector<LyingDrop> drops) {
  drops_ = std::move(drops);
  for (LyingDrop& drop : drops_) {
    drop.at.y += LiftAt(drop.at);
  }
}

std::vector<PointLight> Renderer::Lights(const Atmosphere& atmosphere) const {
  std::vector<PointLight> lights = lamps_;
  const LandScene* here = Here();
  if (!soft_light_ || here == nullptr) {
    return lights;
  }
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->Lights(atmosphere, camera_.target, clock_, lights);
  }
  std::ranges::copy(knots_->Lights(atmosphere.lamplight),
                    std::back_inserter(lights));
  for (const Knot& knot : tower_magic_.knots()) {
    lights.push_back(Knots::LightOf(knot, atmosphere.lamplight));
  }
  for (const Ablaze& body : Ablazes(figures_)) {
    const float flicker = 1.5f + 0.3f * std::sin(clock_ * 11.0f + body.at.x) *
                                     std::sin(clock_ * 3.7f + body.at.z);
    const Terrain& terrain = *TerrainAt(body.at.x, body.at.z);
    lights.push_back(
        {.at = {body.at.x,
                std::max(terrain.HeightUnder(body.at.x, body.at.y, body.at.z),
                         body.at.y) +
                    0.6f * body.tall,
                body.at.z},
         .color = {flicker, 0.48f * flicker, 0.16f * flicker},
         .reach = 6.0f});
  }
  weather_->Lights(camera_, atmosphere, lights);
  fireworks_->Lights(here->terrain(), lights);
  fx_->Lights(camera_, here->terrain(), lights);
  return lights;
}

RenderFrame Renderer::StartFrame() const {
  RenderFrame frame{.steady = camera_,
                    .follows = follows_,
                    .aloft = Aloft(),
                    .heat = heat_,
                    .clock = clock_,
                    .grass = grass_detail_,
                    .parts = parts_,
                    .shading = {.surface = cube_shader_,
                                .bark = bark_shader_,
                                .parting = parting_shader_,
                                .instanced = character_shader_,
                                .instanced_depth = depth_shader_,
                                .cells = cell_shaders_[1],
                                .slats = cell_shaders_[2],
                                .shadows = shadow_map_.get(),
                                .glow = glow_map_.get(),
                                .sky = sky_dome_.get()},
                    .work = &work_};
  // Meters. Steps of the depth buffer at 200 m are 5 cm with the first and 1 cm
  // with the second.
  constexpr double kNearAloft = 0.25;
  // Past the sea's far edge.
  constexpr double kFarAloft = 13000.0;
  const auto aloft = static_cast<double>(frame.aloft);
  rlSetClipPlanes(std::lerp(RL_CULL_DISTANCE_NEAR, kNearAloft, aloft),
                  std::lerp(RL_CULL_DISTANCE_FAR, kFarAloft, aloft));
  const Vector3& eye = camera_.position;
  const LandScene* around = SceneAt(eye.x, eye.z);
  const float down =
      around != nullptr && parts_.water
          ? Submerged(around->terrain(), around->look().sea, eye, clock_)
          : 0.0f;
  frame.underwater = down > 0.0f;
  const Atmosphere air =
      AirAloft(StyledAir(Lifted(atmosphere_, clear_)), frame.aloft);
  frame.atmosphere =
      frame.underwater ? Underwater(air, around->look().sea, down) : air;
  frame.seen = parts_.fog ? frame.atmosphere : Unfogged(frame.atmosphere);
  frame.strength = ShadowStrength(frame.atmosphere);
  GatherEffects(frame.atmosphere);
  frame.camera = ShakenCamera();
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->Part(frame);
  }
  Gather();
  return frame;
}

void Renderer::GatherEffects(const Atmosphere& atmosphere) const {
  const LandScene* here = Here();
  if (here == nullptr) {
    return;
  }
  GatherEffects(*fx_,
                {.terrain = here->terrain(),
                 .characters = *characters_,
                 .atmosphere = atmosphere,
                 .look = here->look(),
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
  std::vector<Shader> shaders = SharedShaders();
  shaders.push_back(sky_dome_->dome_shader());
  shaders.push_back(sky_dome_->cloud_shader());
  shaders.push_back(submerged_shader_);
  shaders.insert(shaders.end(), cell_shaders_.begin(), cell_shaders_.end());
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    std::ranges::copy(scene->Shaders(), std::back_inserter(shaders));
  }
  if (!knots_->all().empty() || !tower_magic_.knots().empty()) {
    shaders.push_back(knots_->shader());
  }
  return shaders;
}

void Renderer::ShadeFrame(const RenderFrame& frame) const {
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
  const LandScene* here = Here();
  if (here == nullptr) {
    return;
  }
  if (here->castle() != nullptr) {
    // Castle walls have baked light, figures don't.
    SetAtmosphere(character_shader_, here->Indoors(frame.seen));
  }
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    if (scene->castle() != nullptr) {
      ShadeLand(scene->castle()->shader(), *scene, Over(*scene, frame).seen);
    }
  }
  Enter(*here, frame);
  ShadeByClouds(frame, world);
}

void Renderer::CastLights(const RenderFrame& frame) const {
  std::vector<PointLight> lights;
  if (!frame.underwater) {
    lights = Lights(frame.atmosphere);
  }
  if (soft_light_) {
    for (const std::unique_ptr<LandScene>& scene : scenes_) {
      scene->CastleLights(frame.atmosphere, camera_.target, clock_, lights);
    }
  }
  glow_map_->Cast(camera_, lights);
}

void Renderer::ShadeByClouds(const RenderFrame& frame,
                             std::span<const Shader> shaders) const {
  sky_dome_->CastShade(frame.camera, frame.atmosphere, clock_);
  for (const Shader& shader : shaders) {
    sky_dome_->Shade(shader, frame.atmosphere);
  }
  // No cloud shadow under a roof.
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    const Castle* castle = scene->castle();
    if (castle == nullptr || scene->indoors() <= 0.5f) {
      continue;
    }
    constexpr float kNone = 0.0f;
    for (const Shader& shader : {character_shader_, castle->shader()}) {
      SetShaderValue(shader, GetShaderLocation(shader, "cloudShade"), &kNone,
                     SHADER_UNIFORM_FLOAT);
    }
  }
}

bool Renderer::HasCastle() const {
  return std::ranges::any_of(
      scenes_, [](const auto& scene) { return scene->castle() != nullptr; });
}

void Renderer::DrawProps(const RenderFrame& frame) const {
  if (HasCastle()) {
    SetAtmosphere(character_shader_, frame.seen);
    entered_ = nullptr;
  }
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    DrawCubes(character_shader_, [&](Vector3 at, float reach) {
      return Stands(land, at) && frame.InView(at, reach);
    });
  });
  const auto magic_in_view = [&](const BoundingBox& box) {
    return frame.InView(box);
  };
  const int knots = knots_->Draw(camera_, frame.seen, follows_, magic_in_view) +
                    knots_->Draw(tower_magic_.knots(), camera_, frame.seen,
                                 false, magic_in_view);
  frame.Count(knots, knots * knots_->triangles());
  ForLands(frame, [&](const LandScene& land, const RenderFrame&) {
    const Instances::Drawn figures =
        land.DrawAutomatons(character_shader_, [&](Vector3 at, float reach) {
          return frame.InView(at, reach) && !land.CutAway(at);
        });
    frame.Count(figures.calls, figures.triangles);
  });
  if (flag_) {
    if (const LandScene* land = SceneAt(flag_->x, flag_->z)) {
      Enter(*land, frame);
    }
    DrawModelEx(spire_, {flag_->x, flag_->y + kPole.y / 2.0f, flag_->z},
                {0.0f, 1.0f, 0.0f}, 0.0f, kPole, kFlag);
  }
}

void Renderer::DrawFigures(const RenderFrame& frame) const {
  // Hide the player if the camera is inside the head.
  const bool head_shown =
      Vector3Distance(camera_.target, camera_.position) > kOutOfYourHead;
  const bool castled = HasCastle();
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame& over) {
    if (castled) {
      SetAtmosphere(character_shader_, land->castle() != nullptr
                                           ? land->Indoors(over.seen)
                                           : over.seen);
    }
    work_.draws +=
        DrawBodies(character_shader_, false, [&](const Figure& figure) {
          if ((figure.you && !head_shown) || !Stands(land, figure.position)) {
            return false;
          }
          return figure.tower ||
                 frame.InView(figure.position,
                              std::max(kFigureReach, 1.5f * figure.height));
        });
  });
}

void Renderer::DrawDrops(const RenderFrame& frame) const {
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    const auto shown = [&](Vector3 at) {
      return Stands(land, at) &&
             Vector3Distance(at, camera_.position) < kDropsFar &&
             frame.InView(at, kDropReach);
    };
    for (const DropModels::Work& work :
         {drop_models_->Draw(drops_, shown),
          drop_models_->DrawGlints(drops_, frame.camera, shown)}) {
      frame.Count(work.draws, work.triangles);
    }
  });
}

void Renderer::DrawGroundMarks(const RenderFrame& frame) const {
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  if (parts_.figures) {
    const auto darkness = static_cast<unsigned char>(
        std::lerp(kShadowDarkness, kContactDarkness, frame.strength));
    for (const std::vector<Figure>* figures : {&figures_, &leaving_}) {
      for (const Figure& figure : *figures) {
        const Vector3& at = figure.position;
        DrawShadow(
            *TerrainAt(at.x, at.z), at, kShadowRadius,
            static_cast<unsigned char>(darkness * (1.0f - figure.dissolve)));
      }
    }
  }
  if (parts_.effects) {
    for (const auto& [telegraph, landed] : impacts_) {
      DrawImpact(*TerrainAt(telegraph.at.x, telegraph.at.z), telegraph,
                 (clock_ - landed) / kImpactTime);
    }
  }
  if (flag_ && parts_.props) {
    const Terrain& terrain = *TerrainAt(flag_->x, flag_->z);
    DrawRing(terrain, *flag_, kRingInner, kRingOuter, kFlag);
    DrawRing(terrain, *flag_, Duels::kFlagReach - 0.2f, Duels::kFlagReach,
             kFlagEdge);
  }
  // Flush the batch before the depth mask changes.
  rlDrawRenderBatchActive();
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    scene->DrawBlightFog(frame);
  }
  EndBlendMode();
  rlEnableDepthMask();
}

void Renderer::DrawSea(const RenderFrame& frame) const {
  if (parts_.water) {
    ForLands(
        frame,
        [this](const LandScene& land, const RenderFrame& over) {
          land.DrawSea(over, wake_.ripples());
        },
        Order::kFarFirst);
  }
  if (frame.underwater) {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    DrawShafts(frame.camera, frame.atmosphere, clock_);
    EndBlendMode();
    rlEnableDepthMask();
  } else if (parts_.water && parts_.figures) {
    for (const std::unique_ptr<LandScene>& scene : scenes_) {
      DrawSubmerged(*scene, frame);
    }
  }
}

void Renderer::DrawWeather(const RenderFrame& frame) const {
  if (!parts_.weather || frame.underwater) {
    return;
  }
  weather_->Draw(frame.camera, frame.atmosphere,
                 kStyle.inks * frame.atmosphere.inked > 0.5f
                     ? RainStrokes::kCarved
                     : RainStrokes::kFlat);
}

void Renderer::DrawEffects(const RenderFrame& frame) const {
  if (!parts_.effects) {
    return;
  }
  if (!frame.underwater) {
    fireworks_->Draw(frame.atmosphere);
    frame.Count(1, fireworks_->triangles());
  }
  ForLands(
      frame,
      [this](const LandScene& land, const RenderFrame& over) {
        land.DrawFires(over, shown_, weather_->wetness());
        DrawAblaze(Ablazes(figures_, land.territory()), land.terrain(),
                   over.camera, clock_);
      },
      Order::kFarFirst);
  const LandScene* here = Here();
  if (here != nullptr) {
    Enter(*here, frame);
  }
  fx_->DrawGhosts(*characters_, character_shader_);
  if (here != nullptr) {
    fx_->DrawLight(frame.atmosphere);
    // The alpha of a distortion is its kind, read by combine.frag.
    const AlphaMask mask(true);
    fx_->DrawBends(heat_);
    work_.triangles += fx_->triangles();
  }
}

void Renderer::DrawOpaque(const RenderFrame& frame) const {
  const auto each = [&](void (LandScene::*draw)(const RenderFrame&)) {
    ForLands(frame, [draw](LandScene& land, const RenderFrame& over) {
      (land.*draw)(over);
    });
  };
  {
    const Unblended solid;
    if (!scenes_.empty() && parts_.sky && !frame.underwater) {
      sky_dome_->Draw(frame.camera, frame.atmosphere, clock_);
    }
    each(&LandScene::DrawVegetation);
    each(&LandScene::DrawLand);
    each(&LandScene::DrawParted);
  }
  each(&LandScene::DrawMarks);
  if (parts_.props) {
    DrawProps(frame);
  }
  if (parts_.figures) {
    DrawFigures(frame);
  }
  if (parts_.props) {
    DrawDrops(frame);
  }
  if (!scenes_.empty() && parts_.effects) {
    fx_->DrawSolid();
  }
  const Unblended solid;
  each(&LandScene::DrawLiveMeshes);
}

void Renderer::DrawTransparent(const RenderFrame& frame) const {
  const AlphaMask mask(false);
  if (scenes_.empty()) {
    DrawWeather(frame);
    DrawEffects(frame);
    return;
  }
  const auto each =
      [&](const std::function<void(LandScene&, const RenderFrame&)>& draw) {
        ForLands(frame, draw, Order::kFarFirst);
      };
  DrawGroundMarks(frame);
  DrawSea(frame);
  each(&LandScene::DrawLighthouses);
  // After the sea, which covers their lower ends.
  each(&LandScene::DrawFallingWater);
  each(&LandScene::DrawGlass);
  each([this](LandScene& land, const RenderFrame& over) {
    land.DrawFaded(over, faded_depth_);
  });
  DrawWeather(frame);
  DrawEffects(frame);
}

void Renderer::Draw() const {
  work_ = {};
  const Tally before = DrawnSoFar();
  entered_ = nullptr;
  RenderFrame frame = StartFrame();
  if (frame.strength > 0.0f) {
    DrawShadowMap(frame);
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
  frame.reflection = DrawReflections(frame) ? reflections_->texture() : 0;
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
    const LandScene* land = SceneAt(figure.position.x, figure.position.z);
    const Color stone = tower_look_.stone() != 0 ? GetColor(tower_look_.stone())
                        : land != nullptr        ? land->look().rock
                                                 : LookOf(0).rock;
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
  std::vector<const std::vector<Cube>*> added = {&cubes_};
  for (const std::unique_ptr<LandScene>& scene : scenes_) {
    added.push_back(&scene->stones());
  }
  for (const std::vector<Cube>* cubes : added) {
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

void Renderer::DrawSubmerged(const LandScene& land,
                             const RenderFrame& frame) const {
  const auto swims = [&land](const Figure& figure) {
    return figure.swim != Swim::kNone && land.Has(figure.position);
  };
  if (std::ranges::none_of(figures_, swims)) {
    return;
  }
  const Liquid& sea = land.look().sea;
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
        return body.seen && swims(figure) &&
               frame.InView(figure.position,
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
