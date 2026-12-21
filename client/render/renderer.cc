#include "client/render/renderer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/render/picking.h"
#include "client/render/scene.h"
#include "client/scenery/buildings.h"
#include "client/scenery/sky.h"
#include "client/scenery/towers.h"
#include "common/content/text.h"
#include "common/terrain/noise.h"
#include "server/world/duels.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

constexpr float kRimmed = 1.0f;
// In seconds, how often a fall drops a ring onto its pool.
constexpr float kSplashing = 0.3f;

constexpr std::array<float, 3> kPreviewBackground = {0.1f, 0.04f, 0.05f};

// A shadow reaches out from a figure's middle about as far as its shoulders
// are wide, in metres, and it's black, at about a third of the way to opaque.
// With the sun's shadows on, it's lighter, where the figure touches the
// ground.
constexpr float kShadowRadius = 0.42f;
// The ring at the foot of a duel's flag, in metres.
constexpr float kRingInner = 0.55f;
constexpr float kRingOuter = 0.68f;
// A duel's flag, in gold, a pole a little taller than a player, and its
// furthest ring fainter, as it's there to be seen from inside.
constexpr Color kFlag = {255, 211, 77, 230};
constexpr Color kFlagEdge = {255, 211, 77, 110};
constexpr Vector3 kPole{0.12f, 2.4f, 0.12f};
// A monster's skill as it lands, in the skill's colour: a wave sweeping out
// over its shape for this many seconds, this many metres deep, and the
// glow of a monster winding one up at its brightest.
constexpr float kImpactTime = 0.45f;
constexpr float kWave = 1.4f;
constexpr float kWindUp = 0.7f;
// In metres, the widest band a shape is drawn in, which lies on the ground.
constexpr float kBand = 0.5f;
constexpr float kShadowDarkness = 82.0f;
constexpr float kContactDarkness = 34.0f;
// The sun's shadows come in as the sun rises, from its height, along the
// way to it, where 1 is overhead, and their strength from there to where
// they're full, from about 3° up to about 15°, which fades them smoothly as
// the sun sets. They're cast from no lower than 27° (ShadowSun), which keeps a
// low sun's shadows short and soft where it used to stretch them out.
constexpr float kShadowsFrom = 0.05f;
constexpr float kShadowsFull = 0.26f;
// In metres, how far a figure reaches out from where it stands, with what it
// holds, for the shadow map to take it in.
constexpr float kFigureReach = 3.0f;

// In metres, how far over the ground someone stands on it, and not on a floor.
constexpr float kOnTheGround = 0.01f;

constexpr float kHalfBody = 0.5f;
constexpr float kSaddle = 0.24f;

// How bright a gate's crystals shine by day, and how much more by night, and
// in metres, how far their light reaches, how far under them it is, and how
// far apart one gate's crystals can be.
constexpr float kCrystalShine = 1.1f;
constexpr float kCrystalNight = 2.0f;
constexpr float kCrystalReach = 9.0f;
constexpr float kCrystalsDown = 1.8f;
constexpr float kCrystalsApart = 8.0f;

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

// A monster's skill as it lands, `t` of the way from 0 to 1: a wave of its
// colour sweeping out over its shape, fading as it goes, over a faint wash.
void DrawImpact(const Terrain& terrain, const Telegraph& telegraph, float t) {
  const monsters::Skill& skill = telegraph.skill;
  const Color color = ColorBrightness(GetColor(skill.color()), 0.3f);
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
  const float front = size * (1.0f - (1.0f - t) * (1.0f - t));
  const float left = 1.0f - t;
  slice(0.0f, front, 0.12f * left * left, telegraph.yaw, arc);
  slice(std::max(front - kWave, 0.0f), front, 0.75f * left, telegraph.yaw, arc);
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
  SetShaderValue(shader, GetShaderLocation(shader, "skyTint"),
                 atmosphere.sky_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "groundTint"),
                 atmosphere.ground_tint.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "bounce"),
                 atmosphere.bounce.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "rim"),
                 atmosphere.rim.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "haze"), &atmosphere.haze,
                 SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "hazeHeight"),
                 &atmosphere.haze_height, SHADER_UNIFORM_FLOAT);
  SetShaderValue(shader, GetShaderLocation(shader, "seaGlow"),
                 atmosphere.sea_glow.data(), SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "lamplight"),
                 &atmosphere.lamplight, SHADER_UNIFORM_FLOAT);
}

// Where the glowing crystals of each gate light from, under the middle of
// them, and their colour, from 0 to 1.
std::vector<std::pair<Vector3, std::array<float, 3>>> CrystalLights(
    const std::vector<Cube>& cubes) {
  struct Gathered {
    Vector3 first;
    Vector3 sum;
    std::array<float, 3> color;
    int count;
  };
  std::vector<Gathered> gates;
  for (const Cube& cube : cubes) {
    if (cube.shape != Shape::kCrystal || cube.glow <= 0.0f) {
      continue;
    }
    const auto gate = std::ranges::find_if(gates, [&](const Gathered& g) {
      return Vector3Distance(g.first, cube.position) < kCrystalsApart;
    });
    const std::array<float, 3> color = {
        cube.color.r / 255.0f, cube.color.g / 255.0f, cube.color.b / 255.0f};
    if (gate == gates.end()) {
      gates.push_back({cube.position, cube.position, color, 1});
    } else {
      gate->sum = Vector3Add(gate->sum, cube.position);
      ++gate->count;
    }
  }
  std::vector<std::pair<Vector3, std::array<float, 3>>> lights;
  for (const Gathered& gate : gates) {
    const Vector3 middle =
        Vector3Scale(gate.sum, 1.0f / static_cast<float>(gate.count));
    lights.emplace_back(Vector3{middle.x, middle.y - kCrystalsDown, middle.z},
                        gate.color);
  }
  return lights;
}

// The figures on fire, alive or still falling, and how tall each stands.
std::vector<Ablaze> Ablazes(const std::vector<Figure>& figures) {
  constexpr float kPlayerTall = 1.8f;
  std::vector<Ablaze> ablaze;
  for (const Figure& figure : figures) {
    if (figure.burning && figure.dissolve < 1.0f) {
      ablaze.push_back(
          {.at = figure.position,
           .tall = figure.height > 0.0f ? figure.height : kPlayerTall});
    }
  }
  return ablaze;
}

// The point lights nearest the eye, as many as the shader takes.
void SetLights(Shader shader, std::vector<PointLight> lights, Vector3 eye) {
  const auto nearer = [eye](const PointLight& a, const PointLight& b) {
    return Vector3DistanceSqr(a.at, eye) < Vector3DistanceSqr(b.at, eye);
  };
  const int count = std::min(static_cast<int>(lights.size()), kPointLights);
  std::partial_sort(lights.begin(), lights.begin() + count, lights.end(),
                    nearer);
  std::array<Vector4, kPointLights> places{};
  std::array<Vector3, kPointLights> colors{};
  for (int i = 0; i < count; ++i) {
    const PointLight& light = lights[i];
    places[i] = {light.at.x, light.at.y, light.at.z, light.reach};
    colors[i] = {light.color[0], light.color[1], light.color[2]};
  }
  SetShaderValueV(shader, GetShaderLocation(shader, "lights"), places.data(),
                  SHADER_UNIFORM_VEC4, kPointLights);
  SetShaderValueV(shader, GetShaderLocation(shader, "lightColors"),
                  colors.data(), SHADER_UNIFORM_VEC3, kPointLights);
  SetShaderValue(shader, GetShaderLocation(shader, "lightCount"), &count,
                 SHADER_UNIFORM_INT);
}

float SlopeUnder(const Figure& figure, const Terrain& terrain) {
  const float x = kHalfBody * std::sin(figure.yaw);
  const float z = kHalfBody * std::cos(figure.yaw);
  const Vector3& at = figure.position;
  if (at.y > terrain.Height(at.x, at.z) + kOnTheGround) {
    return 0.0f;
  }
  return std::atan2(
      terrain.Height(at.x + x, at.z + z) - terrain.Height(at.x - x, at.z - z),
      2.0f * kHalfBody);
}

}  // namespace

Renderer::Renderer(const Content& content)
    : cube_shader_(LoadGlslFiles("world.vert", "world.frag")),
      character_shader_(LoadGlslFiles("world_skinned.vert", "world.frag")),
      cube_(LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f))),
      disc_(LoadModelFromMesh(Disc().Upload())),
      spire_(LoadModelFromMesh(Spire().Upload())),
      ball_(LoadModelFromMesh(GenMeshSphere(1.0f, 8, 10))),
      rock_(LoadModelFromMesh(GenMeshSphere(0.5f, 5, 7))),
      crystal_(LoadModelFromMesh(Crystal().Upload())),
      limb_(LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 8))),
      characters_(std::make_unique<Characters>(content.rig, character_shader_,
                                               content.figures)),
      cloaks_(std::make_unique<Cloaks>(content.items, cube_shader_)),
      fx_(std::make_unique<Fx>(content.skills, cube_shader_, content.items)),
      sky_dome_(std::make_unique<Sky>()),
      weather_(std::make_unique<Weather>()),
      shadow_map_(std::make_unique<ShadowMap>()),
      world_(content.world),
      tower_look_(content.campus.tower_look()) {
  UseShaders();
  Dress(content);
}

void Renderer::UseShaders() {
  for (Model* model :
       {&cube_, &disc_, &spire_, &ball_, &rock_, &crystal_, &limb_}) {
    model->materials[0].shader = cube_shader_;
  }
  stone_at_ = GetShaderLocation(cube_shader_, "stone");
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    shadow_map_->Shade(shader, 0.0f);
  }
}

void Renderer::Reload(const Content& content) {
  characters_ = std::make_unique<Characters>(content.rig, character_shader_,
                                             content.figures);
  cloaks_ = std::make_unique<Cloaks>(content.items, cube_shader_);
  fx_ = std::make_unique<Fx>(content.skills, cube_shader_, content.items);
  monsters_.clear();
  pet_looks_.clear();
  mount_looks_.clear();
  world_ = content.world;
  tower_look_ = content.campus.tower_look();
  Dress(content);
}

void Renderer::Reshade(const Content& content) {
  UnloadShader(cube_shader_);
  UnloadShader(character_shader_);
  cube_shader_ = LoadGlslFiles("world.vert", "world.frag");
  character_shader_ = LoadGlslFiles("world_skinned.vert", "world.frag");
  UseShaders();
  sky_dome_->Reshade();
  weather_->Reshade();
  Reload(content);
  if (terrain_) {
    set_terrain(*terrain_, land_);
  }
}

void Renderer::Dress(const Content& content) {
  // Weapons have no bones, so they're drawn with the cube's shader.
  for (const auto& [id, item] : content.items.by_id) {
    characters_->Hold(id, item.look(), cube_shader_);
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
  // Each kind builds its body, and two kinds with one body build it twice,
  // which takes moments for a few kinds. A tower is stones, and a spider
  // is balls and limbs of its own, and neither has one.
  for (const auto& [id, kind] : content.monsters.kinds) {
    const monsters::Look& look = kind.look();
    const auto body = content.monsters.bodies.find(look.body());
    if (look.tower() || body == content.monsters.bodies.end()) {
      continue;
    }
    // On the rig its body names, or the players'.
    const auto rig = content.monsters.rigs.find(body->second.rig());
    auto looks = std::make_unique<Characters>(
        rig != content.monsters.rigs.end() ? rig->second : content.rig,
        body->second, look.height(), character_shader_);
    // The server moves it as fast as its kind says, or as a player.
    const monsters::Fight& fight = kind.fight();
    looks->MoveAt(fight.walk_speed() > 0.0f ? fight.walk_speed()
                                            : content.rig.walk().speed(),
                  fight.run_speed() > 0.0f ? fight.run_speed()
                                           : content.rig.run().speed());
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
  // A pet is a monster's body too, at its own height, and it walks and runs
  // as fast as the players it follows.
  for (const auto& [id, item] : content.items.by_id) {
    const items::Pet& pet = item.look().pet();
    if (auto looks = LooksOf(content, pet.body(), pet.height())) {
      looks->MoveAt(kWalkSpeed, kRunSpeed);
      pet_looks_[id] = std::move(looks);
    }
    const items::Mount& mount = item.mount();
    if (auto looks = LooksOf(content, mount.body(), mount.height())) {
      looks->MoveAt(mount.walk(), mount.run());
      mount_looks_[id] = std::move(looks);
    }
  }
}

std::unique_ptr<Characters> Renderer::LooksOf(const Content& content,
                                              const std::string& body,
                                              float height) const {
  const auto found = content.monsters.bodies.find(body);
  if (found == content.monsters.bodies.end()) {
    return nullptr;
  }
  const auto rig = content.monsters.rigs.find(found->second.rig());
  auto looks = std::make_unique<Characters>(
      rig != content.monsters.rigs.end() ? rig->second : content.rig,
      found->second, height, character_shader_);
  return looks->size() > 0 ? std::move(looks) : nullptr;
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
  UnloadShader(cube_shader_);
}

void Renderer::set_terrain(const Terrain& terrain, int land) {
  UnloadTerrain();
  figures_.clear();
  leaving_.clear();
  terrain_ = terrain;
  land_ = land;
  wake_ = Wake{};
  const Look look = LookOf(land);
  atmosphere_ = look.atmosphere;
  weather_->set_land(terrain, land);
  blend_.Reset();
  const Vector4 ember = ColorNormalize(GetColor(BiomeOf(land).flakes().edge()));
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetShaderValue(shader, GetShaderLocation(shader, "ember"), &ember,
                   SHADER_UNIFORM_VEC3);
  }
  // The ground and the trees have no bones either.
  const world::Land own = LandOf(world_, land);
  chunks_ = LoadChunks(terrain, look, own, land, cube_shader_);
  sea_ = std::make_unique<Sea>(terrain, look);
  falls_ = std::make_unique<Falls>(terrain, look);
  weather_->set_falls(falls_->plunges());
  fall_light_.reset();
  if (look.sea.seam_glow > 0.0f) {
    const Vector4 seam = ColorNormalize(look.sea.seam);
    fall_light_ = {seam.x * 2.4f, seam.y * 2.4f, seam.z * 2.4f};
  }
  fish_ = std::make_unique<Fish>(terrain, BiomeOf(land).shoals(), cube_shader_);
  sky_dome_->Gather(terrain.seed());
  campfires_ = CampfireSpots(terrain, own.town());
  stones_ = CampfireCubes(campfires_);
  const std::vector<Placed> placed = PlaceBuildings(terrain, own.town());
  tree_lights_ = TreeLights(placed);
  movers_ = std::make_unique<Movers>(BuildingMovers(placed, own.town()),
                                     cube_shader_);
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
      if (figure.dissolve <= 0.0f) {
        Scatter(figure);
      }
    } else if (found != now.end() && figure.dissolve <= 0.0f &&
               found->second->dissolve > 0.0f) {
      Scatter(*found->second);
    }
  }
  // Each stands on the ground or a floor, so the water at their feet is as
  // deep as that is under the sea.
  for (const Figure& figure : figures) {
    if (!figure.tower) {
      wake_.Stir(Who(figure), figure.position.x, figure.position.z,
                 Terrain::kSeaLevel - figure.position.y, clock_);
    }
  }
  // Each fall drops a ring onto its pool a few times a second, each somewhere
  // else across where its stream goes in.
  if (falls_ && clock_ - splashed_ >= kSplashing) {
    splashed_ = clock_;
    ++splashes_;
    for (const Plunge& plunge : falls_->plunges()) {
      const float across =
          2.0f * std::fmod(0.618034f * static_cast<float>(splashes_), 1.0f) -
          1.0f;
      const Vector3 at =
          Vector3Add(plunge.at, Vector3Scale(plunge.across, 0.8f * across));
      wake_.Splash(at.x, at.z, 0.8f, clock_);
    }
  }
  wake_.Settle(clock_, camera_.position.x, camera_.position.z);
  if (terrain_) {
    for (Figure& figure : figures) {
      figure.slope = SlopeUnder(figure, *terrain_);
    }
  }
  mounts_.clear();
  for (Figure& figure : figures) {
    Ride(figure);
  }
  figures_ = std::move(figures);
}

void Renderer::Ride(Figure& rider) {
  for (const uint32_t item : rider.wearing) {
    const auto mount = mount_looks_.find(item);
    if (mount == mount_looks_.end() || rider.to == protocol::MOTION_DEAD) {
      continue;
    }
    mounts_.emplace_back(item, rider);
    const Torso back = mount->second->TorsoOf(rider);
    const Vector3 seat = Vector3Lerp(back.hips, back.neck, 0.45f);
    rider.riding = true;
    const Vector3 hips = characters_->TorsoOf(rider).hips;
    rider.position = rider.position + seat - hips;
    rider.position.y += kSaddle;
    return;
  }
}

void Renderer::set_telegraphs(std::map<uint32_t, Telegraph> telegraphs) {
  std::erase_if(impacts_, [this](const auto& impact) {
    return clock_ - impact.second > kImpactTime;
  });
  // One that's gone at the end of its count, or that a new skill took the
  // place of, has landed, unless its monster died first.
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
    // A boss's special that lands near us shakes the frame.
    constexpr float kNear = 30.0f;
    if (alive->phase > 0 &&
        std::hypot(telegraph.at.x - camera_.target.x,
                   telegraph.at.z - camera_.target.z) < kNear) {
      Jolt(0.8f);
    }
    const monsters::Skill& skill = telegraph.skill;
    const float reach =
        skill.shape() == monsters::CONE ? skill.size() / 2.0f : 0.0f;
    const Vector3 middle = {
        telegraph.at.x + reach * std::sin(telegraph.yaw),
        terrain_ ? terrain_->Height(telegraph.at.x, telegraph.at.z) : 0.0f,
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
  // A new one takes over from what's left of the last, if it's harder.
  if (strength >= jolt()) {
    jolt_ = std::clamp(strength, 0.0f, 1.0f);
    jolted_at_ = clock_;
  }
}

float Renderer::jolt() const {
  const float left = 1.0f - (clock_ - jolted_at_) / kJoltTime;
  return left > 0.0f ? jolt_ * left * left : 0.0f;
}

void Renderer::Scatter(const Figure& figure) {
  const float height =
      figure.monster && figure.height > 0.0f ? figure.height : 1.8f;
  // In the colours of who they come from, as the figure is drawn.
  const Color theme = figure.monster || figure.npc ? figure.color
                      : figure.features && figure.features->shirt
                          ? ShirtColor(*figure.features->shirt)
                          : PlayerColor(figure.id);
  // A body falling is still about as tall as it stands, leaning back.
  if (figure.to != protocol::MOTION_DEAD) {
    weather_->Scatter(figure.position, 0.17f * height, height, theme);
    return;
  }
  const Vector3 ahead = {std::sin(figure.yaw), 0.0f, std::cos(figure.yaw)};
  weather_->Scatter(
      Vector3Subtract(figure.position, Vector3Scale(ahead, 0.15f * height)),
      0.3f * height, 0.7f * height, theme);
}

void Renderer::Animate(float seconds) {
  fx_->Update(figures_, seconds);
  reactions_.Update(seconds);
  reactions_.Apply(figures_);
  fx_->Hold(figures_);
  spiders_.Update(figures_, seconds, terrain_ ? &*terrain_ : nullptr);
  // Each pet follows who wears it, and goes once they leave or take it off.
  std::map<uint64_t, Pet> pets;
  for (const Figure& figure : figures_) {
    const auto worn = std::ranges::find_if(
        figure.wearing,
        [this](uint32_t item) { return pet_looks_.contains(item); });
    if (worn == figure.wearing.end()) {
      continue;
    }
    const auto was = pets_.find(Who(figure));
    Pet pet = was != pets_.end() && was->second.item == *worn
                  ? was->second
                  : Pet{.item = *worn};
    Heel(pet.figure, figure, seconds);
    // On the ground, as its owner is, or on the floor they stand on.
    pet.figure.position.y = figure.position.y;
    if (terrain_ &&
        (figure.riding ||
         figure.position.y <=
             terrain_->Height(figure.position.x, figure.position.z) +
                 kOnTheGround)) {
      pet.figure.position.y =
          terrain_->Height(pet.figure.position.x, pet.figure.position.z);
    }
    pets.emplace(Who(figure), std::move(pet));
  }
  pets_ = std::move(pets);
  for (Figure& figure : leaving_) {
    figure.dissolve += seconds / Animator::kCrumble;
  }
  std::erase_if(leaving_,
                [](const Figure& figure) { return figure.dissolve >= 1.0f; });
  clock_ += seconds;
  if (fish_ && terrain_) {
    fish_->Update(seconds, *terrain_, camera_.position, figures_);
  }
  // The weather eases from what it was into what was sent.
  if (sky_) {
    blend_.Update(seconds, *sky_);
  }
  // Without the time of day, it's always noon for what glows.
  protocol::Sky shown = sky_ ? blend_.falling() : protocol::Sky();
  if (!sky_ || !showing_.day_night) {
    shown.set_day(0.5f);
  }
  weather_->Update(seconds, shown, sky_.has_value() && showing_.weather,
                   camera_);
  shown_ = shown;
  if (movers_) {
    movers_->Update(seconds, {shown.wind_x(), shown.wind_z()});
  }
  cloaks_->Update(figures_, *characters_, camera_,
                  {shown.wind_x(), 0, shown.wind_z()}, seconds);
  const Look look = LookOf(land_);
  atmosphere_ =
      sky_ ? AtmosphereUnder(land_, blend_.coming(), showing_, blend_.going())
           : look.atmosphere;
  atmosphere_.wetness = weather_->wetness();
  // The moon's nights go by the wall clock, as the server's days do.
  atmosphere_.moon_phase =
      MoonPhase(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count());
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
  const bool turns =
      sky_.has_value() && showing_.day_night && BiomeOf(land_).has_night();
  Paint(atmosphere_, BiomeOf(land_), turns ? Darkness(shown.day()) : 0.0f);
  if (!soft_light_) {
    atmosphere_.haze = 0.0f;
  } else if (look.sea.emission > 0.0f) {
    // A glowing sea lights its shores in the colour of its shallows.
    constexpr float kSeaGlow = 0.5f;
    const float glow = kSeaGlow * look.sea.emission;
    atmosphere_.sea_glow = {
        glow * static_cast<float>(look.sea.shallow.r) / 255.0f,
        glow * static_cast<float>(look.sea.shallow.g) / 255.0f,
        glow * static_cast<float>(look.sea.shallow.b) / 255.0f};
  }
}

void Renderer::UnloadTerrain() {
  UnloadChunks(chunks_);
  sea_.reset();
  falls_.reset();
  fish_.reset();
  movers_.reset();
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
  if (movers_ && movers_->triangles() > 0) {
    movers_->Draw();
    ++work_.shadow_draws;
  }
  // Posed as they're about to be drawn, by the same shaders, so that a
  // shadow swings its sword with its figure.
  for (const Figure& figure : figures_) {
    if (map.Covers(figure.position, kFigureReach)) {
      DrawFigure(figure);
      ++work_.shadow_draws;
    }
  }
  for (const Figure& figure : leaving_) {
    DrawFigure(figure);
  }
  DrawPets();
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
  std::vector<PointLight> lights;
  if (soft_light_ && terrain_) {
    // The campfires flicker, each out of step with the others.
    constexpr std::array<float, 3> kFire = {1.0f, 0.5f, 0.18f};
    for (size_t i = 0; i < campfires_.size(); ++i) {
      const float flicker =
          2.2f +
          0.25f * std::sin(clock_ * 9.0f + static_cast<float>(i) * 2.1f) +
          0.15f * std::sin(clock_ * 23.0f + static_cast<float>(i));
      lights.push_back({.at = Vector3Add(campfires_[i], {0.0f, 0.7f, 0.0f}),
                        .color = {kFire[0] * flicker, kFire[1] * flicker,
                                  kFire[2] * flicker},
                        .reach = 8.0f});
    }
    // A Christmas tree's strings of lights cast a soft glow of their colours
    // round it as night falls.
    if (atmosphere.lamplight > 0.0f) {
      const float glow = 1.4f * atmosphere.lamplight;
      for (const Vector3& tree : tree_lights_) {
        lights.push_back({.at = tree,
                          .color = {glow, 0.8f * glow, 0.6f * glow},
                          .reach = 7.0f});
      }
    }
    // A gate's crystals light its platform and the ground round it in their
    // own colour, the sky's where the gate goes, more as night falls, with a
    // slow pulse. Crystals a few metres apart are one gate's, which shares a
    // light over its middle, so that a gate takes one of the shader's lights.
    for (const auto& [at, color] : CrystalLights(cubes_)) {
      const float shine =
          (kCrystalShine + kCrystalNight * atmosphere.lamplight) *
          (1.0f + 0.12f * std::sin(clock_ * 1.7f + at.x + at.z));
      lights.push_back(
          {.at = at,
           .color = {shine * color[0], shine * color[1], shine * color[2]},
           .reach = kCrystalReach});
    }
    // A figure on fire lights what's round it, flickering as a campfire does.
    for (const Ablaze& body : Ablazes(figures_)) {
      const float flicker = 1.5f + 0.3f * std::sin(clock_ * 11.0f + body.at.x) *
                                       std::sin(clock_ * 3.7f + body.at.z);
      lights.push_back(
          {.at = {body.at.x,
                  terrain_->Height(body.at.x, body.at.z) + 0.6f * body.tall,
                  body.at.z},
           .color = {flicker, 0.48f * flicker, 0.16f * flicker},
           .reach = 6.0f});
    }
    // A fall of lava or ooze lights the cliff and the ground round its pool.
    if (fall_light_ && falls_) {
      for (const Plunge& plunge : falls_->plunges()) {
        lights.push_back({.at = Vector3Add(plunge.at, {0.0f, 1.5f, 0.0f}),
                          .color = *fall_light_,
                          .reach = 12.0f});
      }
    }
    fx_->Lights(*terrain_, lights);
  }
  for (const Shader& shader : {cube_shader_, character_shader_}) {
    SetLights(shader, lights, camera_.position);
    SetShaderValue(shader, GetShaderLocation(shader, "clock"), &clock_,
                   SHADER_UNIFORM_FLOAT);
  }
  // The figures and monsters, whose shader is theirs alone, have a rim and a
  // shine, where the world's shader leaves them to the trees' faces.
  SetShaderValue(character_shader_,
                 GetShaderLocation(character_shader_, "rimmed"), &kRimmed,
                 SHADER_UNIFORM_FLOAT);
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
  DrawPets();
  if (terrain_) {
    fx_->DrawSolid(*terrain_);
  }
  if (fish_ && fish_->triangles() > 0) {
    fish_->Draw();
    ++work_.draws;
    work_.triangles += fish_->triangles();
  }
  if (movers_ && movers_->triangles() > 0) {
    movers_->Draw();
    ++work_.draws;
    work_.triangles += movers_->triangles();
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
    for (const auto& [telegraph, landed] : impacts_) {
      DrawImpact(*terrain_, telegraph, (clock_ - landed) / kImpactTime);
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
    sea_->Draw(camera_, atmosphere, clock_, heat_, wake_.ripples());
    ++work_.draws;
    work_.triangles += sea_->triangles();
  }
  // Over the sea, which hides where they go into it.
  if (falls_) {
    falls_->Draw(camera_, atmosphere, clock_);
    ++work_.draws;
    work_.triangles += falls_->triangles();
  }
  // Over the sea too, as the rain falls into it.
  weather_->Draw(camera, atmosphere);
  if (terrain_) {
    DrawCampfires(campfires_, *terrain_, camera, atmosphere, shown_,
                  weather_->wetness(), clock_);
    DrawAblaze(Ablazes(figures_), *terrain_, camera, clock_);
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
  const int emission = GetShaderLocation(cube_shader_, "emission");
  if (cube.glow > 0.0f) {
    SetShaderValue(cube_shader_, emission, &cube.glow, SHADER_UNIFORM_FLOAT);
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
  if (cube.glow > 0.0f) {
    constexpr float kNone = 0.0f;
    SetShaderValue(cube_shader_, emission, &kNone, SHADER_UNIFORM_FLOAT);
  }
  if (cube.texture.id != 0) {
    diffuse = plain;
    constexpr float kNone = 0.0f;
    SetShaderValue(cube_shader_, GetShaderLocation(cube_shader_, "tile"),
                   &kNone, SHADER_UNIFORM_FLOAT);
  }
}

void Renderer::DrawFigure(const Figure& figure) const {
  if (figure.dissolve <= 0.0f) {
    DrawPosed(figure);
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
  DrawPosed(figure);
  crumble(0.0f);
}

void Renderer::DrawPosed(const Figure& figure) const {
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
    looks->Draw(figure, color);
    cloaks_->Draw(figure, color);
    return;
  }
  const Vector3& at = figure.position;
  DrawModelEx(cube_, {at.x, at.y + 0.5f, at.z}, {0.0f, 1.0f, 0.0f}, 0.0f,
              {1.0f, 1.0f, 1.0f}, color);
}

void Renderer::DrawPets() const {
  for (const auto& [owner, pet] : pets_) {
    const auto looks = pet_looks_.find(pet.item);
    if (looks != pet_looks_.end() && looks->second->size() > 0) {
      looks->second->Draw(pet.figure, WHITE);
    }
  }
  for (const auto& [item, horse] : mounts_) {
    mount_looks_.at(item)->Draw(horse, WHITE);
  }
}

void Renderer::Clear() const {
  const std::array<float, 3>& sky = atmosphere_.sky;
  ClearBackground(ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f}));
}

}  // namespace nanommo
