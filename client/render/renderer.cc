#include "client/render/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/figures.h"
#include "client/figures/rig.h"
#include "client/figures/strides.h"
#include "client/figures/summons.h"
#include "client/render/dry_run.h"
#include "client/render/picking.h"
#include "client/render/reflections.h"
#include "client/render/targets.h"
#include "client/scenery/blaze.h"
#include "client/scenery/chunks.h"
#include "client/scenery/far_land.h"
#include "client/scenery/foliage.h"
#include "client/scenery/gate.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky.h"
#include "client/scenery/towers.h"
#include "client/scenery/underwater.h"
#include "client/scenery/weather.h"
#include "common/content/continent.h"
#include "common/content/text.h"
#include "common/terrain/lands.h"
#include "common/terrain/place.h"
#include "common/terrain/tiles.h"
#include "server/world/duels.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

// Splash of the softest landing in water, as a share of the hardest.
constexpr float kSmallSplash = 0.3f;

// Meters of water at the claws of a mount that skims it, for the wake.
constexpr float kClawsDip = 0.1f;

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
// Of the disc in a room of a castle, which is lit by torches.
constexpr float kRoomDarkness = 125.0f;
constexpr float kRoomShadowRadius = 0.62f;
constexpr float kOverCarpets = 0.05f;
// Sine of the sun's elevation over which shadows fade in, about 1 to 6 degrees.
constexpr float kShadowsFrom = 0.02f;
constexpr float kShadowsFull = 0.1f;
// Culling radius in meters, including held items.
constexpr float kFigureReach = 3.0f;
constexpr float kDropReach = 0.7f;
// Meters. The nearest drops alone cast shadows.
constexpr float kDropsFar = 45.0f;
constexpr float kDropShades = 9.0f;
constexpr float kScrollShades = 20.0f;
// In meters, how far down a swimmer shows a third as well as at the surface,
// and where they begin to sink out of sight and are gone.
struct Clarity {
  float third;
  Vector2 sinks;
};
constexpr Clarity kWaterClarity = {.third = 2.6f, .sinks = {7.0f, 9.0f}};
// Lava and ooze.
constexpr Clarity kThickClarity = {.third = 0.4f, .sinks = {0.3f, 0.8f}};
// Meters to the player's chest below which the player is hidden.
constexpr float kOutOfYourHead = 1.1f;
// Meters. Props and figures beyond this have no reflection.
constexpr float kMirrored = 40.0f;
// Meters below the water level, which leaves room for wave troughs.
constexpr float kDip = 0.12f;
// Fog distance multiplier in the reflection.
constexpr float kMistier = 0.7f;

// Meters above the terrain from which a position counts as a floor.
constexpr float kOnTheGround = 0.01f;

// Fraction of the body's particles for a detached limb.
constexpr float kLimbFlakes = 0.25f;

constexpr float kHalfBody = 0.5f;

// A disc that is drawn out by `thrown` on the side away from the light. `over`
// is how far it is over the ground, against z-fighting.
void DrawShadow(const Terrain& terrain, Vector3 at, float radius,
                unsigned char darkness, Vector2 thrown = {},
                float over = 0.03f) {
  constexpr int kSides = 16;
  using Ring = std::array<Vector3, kSides + 1>;
  const auto on_ground = [&](float x, float z) {
    return Vector3{x, terrain.HeightUnder(x, at.y, z) + over, z};
  };
  const Vector2 away = Vector2Normalize(thrown);
  const auto ring = [&](float distance) {
    Ring corners;
    for (int i = 0; i < kSides; ++i) {
      const float turn = 2.0f * PI * i / kSides;
      const Vector2 way{std::cos(turn), std::sin(turn)};
      const float share =
          std::max(Vector2DotProduct(way, away), 0.0f) * distance / radius;
      corners[i] = on_ground(at.x + distance * way.x + share * thrown.x,
                             at.z + distance * way.y + share * thrown.y);
    }
    corners[kSides] = corners[0];
    return corners;
  };
  const Vector3 middle = on_ground(at.x, at.z);
  const Ring inner = ring(0.6f * radius);
  const Ring outer = ring(radius);
  const auto corner = [](Vector3 place, unsigned char alpha) {
    rlColor4ub(0, 0, 0, alpha);
    rlVertex3f(place.x, place.y, place.z);
  };
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i < kSides; ++i) {
    corner(middle, darkness);
    corner(inner[i + 1], darkness);
    corner(inner[i], darkness);
    corner(inner[i], darkness);
    corner(inner[i + 1], darkness);
    corner(outer[i + 1], 0);
    corner(inner[i], darkness);
    corner(outer[i + 1], 0);
    corner(outer[i], 0);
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

// Whether something at a place is in the territory of a land. Without a land,
// it stands anywhere.
bool Stands(const LandScene* land, Vector3 at) {
  return land == nullptr || land->Has(at);
}

bool IsBy(const Terrain& tile, Vector3 at, float reach) {
  const LocalPlace local = tile.Local(at.x, at.z);
  return std::max(std::abs(local.x), std::abs(local.z)) <=
         tile.half_size() + reach;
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

float Eased(float t) { return t * t * (3.0f - 2.0f * t); }

}  // namespace

Renderer::Renderer(const Content& content)
    : knots_(std::make_unique<Knots>()),
      force_fields_(std::make_unique<ForceFields>()),
      characters_(std::make_unique<Characters>(
          content.rig, programs_.instanced.shader(), content.figures)),
      cloaks_(std::make_unique<Cloaks>(content.items)),
      fx_(std::make_unique<Fx>(content.skills, content.items,
                               content.rig.leaps().dust())),
      fireworks_(std::make_unique<Fireworks>(content.fireworks)),
      shows_(content.fireworks),
      fires_(std::make_unique<Fires>()),
      sky_dome_(std::make_unique<Sky>()),
      weather_(std::make_unique<Weather>()),
      shadow_map_(std::make_unique<ShadowMap>()),
      reflections_(std::make_unique<Reflections>()),
      glow_map_(std::make_unique<GlowMap>()),
      content_(content) {
  FitSpots();
  UsePrograms();
  Dress();
}

void Renderer::UsePrograms() {
  cubes_drawn_.set_surface(programs_.surface);
  for (const Program* program : {&programs_.surface, &programs_.instanced,
                                 &programs_.bark, &programs_.parting}) {
    shadow_map_->Shade(*program, 0.0f);
    glow_map_->Shade(*program);
  }
}

void Renderer::Reload(const Content& content) {
  characters_ = std::make_unique<Characters>(
      content.rig, programs_.instanced.shader(), content.figures);
  cloaks_ = std::make_unique<Cloaks>(content.items);
  fx_ = std::make_unique<Fx>(content.skills, content.items,
                             content.rig.leaps().dust());
  FitSpots();
  fireworks_ = std::make_unique<Fireworks>(content.fireworks);
  shows_ = FireworkShows(content.fireworks);
  monsters_.clear();
  limbs_.Forget();
  npc_looks_.clear();
  pets_.Forget();
  mounts_.Forget();
  content_ = content;
  Dress();
}

void Renderer::Reshade(const Content& content) {
  programs_.Reload();
  UsePrograms();
  sky_dome_->Reshade();
  weather_->Reshade();
  fires_ = std::make_unique<Fires>();
  glow_map_->Reshade();
  Reload(content);
  const bool gated = !knots_->all().empty();
  knots_ = std::make_unique<Knots>();
  force_fields_ = std::make_unique<ForceFields>();
  std::vector<std::pair<Terrain, int>> lands;
  for (const LandScene& scene : lands_.all()) {
    lands.emplace_back(scene.terrain(), scene.land());
  }
  weather_->set_lands({});
  lands_.Clear();
  land_programs_.Clear();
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

void Renderer::Dress() {
  for (const auto& [id, item] : content_.items.by_id) {
    characters_->Hold(id, item.look());
    characters_->Wear(id, item.look(), item.equip().slot());
  }
  for (const auto& [id, skill] : content_.skills.by_id) {
    characters_->Learn(id, skill.look());
  }
  for (const auto& [id, skill] : content_.skills.designs) {
    characters_->Learn(id, skill.look());
  }
  characters_->LearnMade(content_.skills.made);
  for (const auto& [id, emote] : content_.emotes) {
    characters_->LearnEmote(emote);
  }
  // Towers and spiders have no body.
  for (const auto& [id, kind] : content_.monsters.kinds) {
    if (kind.look().tower()) {
      limbs_.LearnTower(id,
                        StonePartsOf(TowerStones(WHITE, TowerRock(nullptr))),
                        StumpShapes());
    } else if (content_.monsters.bodies.contains(kind.look().body())) {
      monsters_.Add(id, [this, id = id] { return MonsterLooks(id); });
    }
  }
  for (const auto& [id, kind] : content_.npcs.kinds) {
    if (content_.monsters.bodies.contains(kind.look().body())) {
      npc_looks_.Add(id, [this, look = kind.look()] {
        const monsters::Body& body = content_.monsters.bodies.at(look.body());
        return LooksOf(
            look.girth() > 0.0f ? Fattened(body, look.girth()) : body,
            look.height(), kWalkSpeed, kRunSpeed);
      });
    }
  }
  for (const auto& [id, item] : content_.items.by_id) {
    const items::Pet& pet = item.look().pet();
    if (content_.monsters.bodies.contains(pet.body())) {
      pets_.Learn(id, [this, pet] {
        return LooksOf(content_.monsters.bodies.at(pet.body()), pet.height(),
                       kWalkSpeed, kRunSpeed, true);
      });
    }
    const items::Mount& mount = item.mount();
    if (content_.monsters.bodies.contains(mount.body())) {
      mounts_.Learn(id, [this, mount] {
        return LooksOf(Tacked(content_.monsters.bodies.at(mount.body()), mount),
                       mount.height(), mount.walk(), mount.run());
      });
    }
  }
  drop_models_ = std::make_unique<DropModels>(
      content_.items, [this](uint32_t item) { return FacesOf(item); },
      programs_.surface);
  scrolls_ = std::make_unique<QuestScrolls>(programs_.surface);
}

const rig::Rig& Renderer::RigOf(const monsters::Body& body) const {
  const auto rig = content_.monsters.rigs.find(body.rig());
  return rig != content_.monsters.rigs.end() ? rig->second : content_.rig;
}

std::unique_ptr<Characters> Renderer::MonsterLooks(uint32_t id) {
  const monsters::Kind& kind = content_.monsters.kinds.at(id);
  const monsters::Look& look = kind.look();
  const monsters::Body& body = content_.monsters.bodies.at(look.body());
  const rig::Rig& own = RigOf(body);
  auto looks = std::make_unique<Characters>(
      look.hunch() > 0.0f ? Hunched(own, look.hunch()) : own, body,
      look.height(), programs_.instanced.shader());
  // m/s. The players' speed is the default.
  const monsters::Fight& fight = kind.fight();
  looks->MoveAt(fight.walk_speed() > 0.0f ? fight.walk_speed()
                                          : content_.rig.walk().speed(),
                fight.run_speed() > 0.0f ? fight.run_speed()
                                         : content_.rig.run().speed());
  items::Weapon weapon;
  const auto held = content_.items.by_id.find(look.holds());
  if (held != content_.items.by_id.end()) {
    looks->Arm(held->first, held->second.look());
    weapon = held->second.weapon();
  }
  const auto swing = content_.skills.by_id.find(look.swing());
  if (swing != content_.skills.by_id.end()) {
    looks->SwingWith(swing->second, fight, weapon);
  }
  if (!body.pieces().empty()) {
    looks->Loosen(body);
    limbs_.Learn(id, LimbsOf(body, *looks), body.falls_apart());
  }
  return looks;
}

std::unique_ptr<Characters> Renderer::LooksOf(const monsters::Body& body,
                                              float height, float walk,
                                              float run, bool heels) const {
  const rig::Rig& rig = RigOf(body);
  auto looks = std::make_unique<Characters>(
      heels ? KeepingUp(rig, height, kWalkSpeed, kRunSpeed) : rig, body, height,
      programs_.instanced.shader());
  if (looks->size() == 0) {
    return nullptr;
  }
  looks->MoveAt(walk, run);
  return looks;
}

Renderer::~Renderer() { lands_.Clear(); }

void Renderer::set_terrain(const Terrain& terrain, int land) {
  const auto built = [this](std::string_view part) {
    if (progress_) {
      progress_(part);
    }
  };
  // It reads the terrains of the lands.
  weather_->set_lands({});
  lands_.Clear();
  Empty();
  built("the last land");
  Add(Build(terrain, land));
  built("lights and movers");
}

std::unique_ptr<LandScene> Renderer::Build(const Terrain& terrain, int land,
                                           bool aloft) {
  return std::make_unique<LandScene>(
      terrain, land,
      LandScene::Sources{.world = content_.world,
                         .clockwork = content_.automatons,
                         .rig = content_.rig,
                         .bodies = content_.monsters.bodies,
                         .resources = content_.resources,
                         .programs = land_programs_},
      programs_.surface.shader(), aloft, progress_);
}

void Renderer::Add(std::unique_ptr<LandScene> scene) {
  const LandScene& added = *scene;
  for (const Program* program : added.ShadowedPrograms()) {
    shadow_map_->Shade(*program, 0.0f);
  }
  if (lands_.empty()) {
    atmosphere_ = added.look().atmosphere;
    weather_->Clear();
  }
  lands_.Add(std::move(scene));
  ShareOut();
  if (gated_) {
    HangGates(added);
  }
}

void Renderer::Remove(int land) {
  lands_.Remove(land);
  ShareOut();
  if (gated_) {
    set_gates();
  }
}

void Renderer::ShareOut() {
  glow_map_->set_sights(lands_.sights());
  sky_dome_->Gather(lands_.cloud_seed(), lands_.sky_islands());
  weather_->set_lands(lands_.weather());
  limbs_.set_lands(lands_.grounds().terrains());
}

void Renderer::Empty() {
  figures_.clear();
  transits_.Clear();
  mounts_.Clear();
  knots_->Clear();
  tower_magic_.Clear();
  fireworks_->Clear();
  wake_ = Wake{};
  skies_.Reset();
  gated_ = false;
}

const std::vector<Bulk>& Renderer::bulks() const {
  static const std::vector<Bulk> kNone;
  const LandScene* here = Here();
  return here != nullptr ? here->bulks() : kNone;
}

std::vector<BoundingBox> Renderer::FurnitureNear(Vector3 at,
                                                 float reach) const {
  const LandScene* here = Here();
  return here != nullptr ? here->FurnitureNear(at, reach)
                         : std::vector<BoundingBox>{};
}

int Renderer::inside() const {
  const LandScene* here = Here();
  return here != nullptr ? here->inside() : -1;
}

bool Renderer::has_hall() const {
  return std::ranges::any_of(lands_.all(), &LandScene::has_hall);
}

void Renderer::set_figures(std::vector<Figure> figures) {
  transits_.Follow(figures_, figures, Transit());
  for (const Figure& figure : figures) {
    if (!figure.tower) {
      const bool trails = figure.leap.dips >= 1.0f;
      wake_.Stir(Who(figure), figure.position.x, figure.position.z,
                 trails ? kClawsDip
                 : figure.swim == Swim::kUnder
                     ? 0.0f
                     : Terrain::kSeaLevel - figure.position.y,
                 clock_, trails || figure.swim == Swim::kSurface);
      if (figure.leap.down <= 0.0f && figure.position.y < Terrain::kSeaLevel) {
        const float hard = std::lerp(kSmallSplash, 1.0f, figure.leap.impact);
        wake_.Splash(figure.position.x, figure.position.z, hard, clock_);
        LandScene* land = lands_.At(figure.position.x, figure.position.z);
        if (land != nullptr && figure.swim == Swim::kNone) {
          land->Splash(figure.position, 0.6f * hard);
        }
      }
    }
  }
  for (LandScene& scene : lands_.all()) {
    scene.FollowSwimmers(figures);
  }
  Float(figures);
  wake_.Settle(clock_, camera_.position.x, camera_.position.z);
  for (Figure& figure : figures) {
    if (const LandScene* land =
            lands_.At(figure.position.x, figure.position.z)) {
      figure.position.y += land->LiftAt(figure.position);
      // The lowest flight is a little under the surface.
      figure.position.y = std::lerp(figure.position.y, Terrain::kSeaLevel,
                                    Eased(figure.leap.dips));
      figure.slope = SlopeUnder(figure, land->terrain()) + figure.leap.tilt;
    }
  }
  mounts_.Seat(figures, figures_,
               {.clock = clock_,
                .target = camera_.target,
                .people = *characters_,
                .weather = *weather_});
  figures_ = std::move(figures);
}

void Renderer::Float(std::vector<Figure>& figures) const {
  for (Figure& figure : figures) {
    const Vector3& at = figure.position;
    const LandScene* land = lands_.At(at.x, at.z);
    if (land != nullptr && figure.afloat > 0.0f) {
      const float share = figure.afloat * std::exp(1.5f * figure.elevation);
      const Vector3 wave = land->WaterAt(at.x, at.z, clock_);
      figure.water = {wave.x, wave.y - wave.x * at.x - wave.z * at.z, wave.z};
      figure.position.y += share * wave.y;
    }
  }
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
    const Terrain* terrain = lands_.TerrainAt(telegraph.at.x, telegraph.at.z);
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

Transits::Frame Renderer::Transit() {
  return {.target = camera_.target,
          .clear = clear_,
          .knots = *knots_,
          .weather = *weather_,
          .monsters = monsters_};
}

void Renderer::set_gates() {
  if (lands_.empty()) {
    return;
  }
  cubes_.clear();
  knots_->Clear();
  for (const LandScene& scene : lands_.all()) {
    HangGates(scene);
  }
  gated_ = true;
}

void Renderer::HangGates(const LandScene& scene) {
  std::ranges::move(GateCubes(scene.terrain(), scene.land()),
                    std::back_inserter(cubes_));
  knots_->Hang(scene.terrain(), scene.land());
}

void Renderer::OpenGates(int land, const std::set<std::string>& flags) {
  knots_->Open(land, flags);
}

void Renderer::set_swallowed(bool swallowed) {
  const auto you = std::ranges::find_if(figures_, &Figure::you);
  if (you != figures_.end()) {
    transits_.set_swallowed(*you, swallowed, Transit());
  }
}

void Renderer::StrikeForceFields(const Contact& contact) {
  // Meters over the feet.
  constexpr float kChest = 1.2f;
  const auto attacker =
      std::ranges::find_if(figures_, [&contact](const Figure& figure) {
        return !figure.monster && !figure.npc && figure.id == contact.player;
      });
  if (attacker == figures_.end()) {
    return;
  }
  for (const uint32_t struck : contact.struck) {
    force_fields_->Strike(struck,
                          Vector3Add(attacker->position, {0.0f, kChest, 0.0f}));
  }
}

void Renderer::AnimateFigures(float seconds) {
  fx_->Update(figures_, seconds);
  fireworks_->Update(seconds);
  contacts_ = fx_->TakeContacts();
  force_fields_->Update(figures_, seconds);
  for (const Contact& contact : contacts_) {
    StrikeForceFields(contact);
    for (const uint32_t rival : contact.rivals) {
      reactions_.HitRival(rival, contact.player, contact.weight);
      held_poses_.HitRival(rival, contact.player);
    }
  }
  reactions_.Update(seconds);
  reactions_.Apply(figures_);
  fx_->Hold(figures_);
  held_poses_.Apply(figures_, seconds);
  for (const auto& [at, reach] : fx_->TakeShocks()) {
    // Ripples on water, particles on land.
    const Terrain* terrain = lands_.TerrainAt(at.x, at.z);
    if (terrain != nullptr &&
        terrain->Height(at.x, at.z) < Terrain::kSeaLevel + 0.3f) {
      wake_.Splash(at.x, at.z, std::min(0.2f * reach, 1.0f), clock_);
    } else {
      weather_->Scatter(at, 0.4f * reach, 0.5f);
    }
  }
  spiders_.Update(figures_, seconds, lands_.grounds());
  // Those that come into view are built here, and the limbs learn of them.
  for (const Figure& figure : figures_) {
    LooksFor(figure);
  }
  const std::vector<TowerStone> stones = TowerStones(WHITE, WHITE);
  limbs_.Update(
      figures_,
      [&](const Figure& figure, int bone) {
        return figure.tower ? StoneIn(figure, stones[bone])
                            : monsters_.Find(figure.kind)->BoneAt(figure, bone);
      },
      seconds);
  for (const Topple& tower : limbs_.toppled()) {
    const skills::Fx dust =
        TowerDust(TowerRock(lands_.At(tower.foot.x, tower.foot.z)));
    fx_->Raise(dust, tower.foot);
    fx_->Raise(dust, tower.foot + tower.way * Topple::kOut, Topple::kDown);
  }
  for (const Limbs::Crumb& crumb : limbs_.crumbled()) {
    weather_->Scatter(crumb.at, crumb.reach, crumb.reach, crumb.color,
                      kLimbFlakes);
  }
}

void Renderer::LeveledUp(uint32_t player) {
  const auto figure = std::ranges::find_if(figures_, [&](const Figure& f) {
    return f.id == player && !f.monster && !f.npc;
  });
  if (figure != figures_.end()) {
    fx_->Celebrate(content_.skills.new_level, *figure);
  }
}

void Renderer::QuestDone(uint32_t kind, Vector3 here) {
  const Figure* taker = nullptr;
  for (const Figure& figure : figures_) {
    if (figure.npc && figure.kind == kind &&
        (taker == nullptr || Vector3Distance(figure.position, here) <
                                 Vector3Distance(taker->position, here))) {
      taker = &figure;
    }
  }
  if (taker != nullptr) {
    fx_->Celebrate(content_.skills.quest_done, *taker);
  }
}

std::vector<LandShare> Renderer::SharesHere() const {
  const LandScene* here = Here();
  if (here == nullptr || here->terrain().shape().join.empty()) {
    return {{.land = here != nullptr ? here->land() : 0, .share = 1.0f}};
  }
  const Vector3& at = camera_.target;
  const auto shares = BlendAt(TilesOf(content_.world), {.x = at.x, .z = at.z});
  return {shares.begin(), shares.end()};
}

void Renderer::UpdateWeather(float seconds) {
  const LandScene* here = Here();
  skies_.Update(here != nullptr ? here->land() : 0, SharesHere(),
                {.x = camera_.target.x, .z = camera_.target.z}, seconds);
  weather_->Update(seconds, skies_.shown(), skies_.shares().Most(),
                   skies_.falls(), camera_);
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
  const Vector2 wind = skies_.wind();
  cloaks_->Update(figures_, *characters_, mounts_.backs(), camera_,
                  {wind.x, 0, wind.y}, seconds);
  if (lands_.empty()) {
    return;
  }
  const std::vector<Passer> passers = Passers();
  const std::vector<Foot> feet = Feet();
  breeze_.Update(seconds, wind);
  const LandScene::Motion motion{.seconds = seconds,
                                 .wall_clock = wall_clock_.value_or(clock_),
                                 .wind = wind,
                                 .breeze = breeze_,
                                 .day = skies_.shown().day(),
                                 .camera = camera_,
                                 .passers = passers,
                                 .feet = feet,
                                 .blighted = blighted_};
  for (LandScene& scene : lands_.all()) {
    scene.Animate(motion);
  }
}

void Renderer::UpdateAtmosphere(float seconds) {
  atmosphere_ = skies_.Air(weather_->wetness(), sight_);
  for (LandScene& scene : lands_.all()) {
    scene.AnimateFlocks(seconds, camera_.position,
                        skies_.DarknessIn(scene.land()), figures_);
  }
  if (!soft_light_) {
    atmosphere_.haze = 0.0f;
  }
  if (const LandScene* here = Here()) {
    TakeAir(*here, atmosphere_);
  }
}

void Renderer::Animate(float seconds) {
  for (LandScene& scene : lands_.all()) {
    scene.Follow(camera_, follows_, seconds);
  }
  wires_.Update(seconds);
  AnimateFigures(seconds);
  pets_.Update(
      figures_,
      {.clock = clock_,
       .seconds = seconds,
       .target = camera_.target,
       .ground = [this](float x, float z) { return lands_.TerrainAt(x, z); },
       .mounts = mounts_,
       .animals = npc_looks_,
       .weather = *weather_});
  knots_->Update(seconds, camera_.target);
  tower_magic_.Update(figures_, seconds, [this](Vector3 at, Color color) {
    weather_->Scatter(at, 1.2f, 0.8f, color);
  });
  transits_.Update(seconds);
  clock_ += seconds;
  for (LandScene& scene : lands_.all()) {
    scene.FollowIndoors(camera_.target, seconds);
    scene.AnimateWater(seconds, clock_, camera_, figures_, wake_.ripples());
  }
  UpdateWeather(seconds);
  AnimateScenery(seconds);
  UpdateAtmosphere(seconds);
  Strike();
  LaunchShows();
  if (motion_.lightning > 0.0f) {
    fireworks_->Shine(camera_.target, atmosphere_);
  }
}

void Renderer::LaunchShows() {
  if (!wall_clock_) {
    return;
  }
  const double from = std::exchange(launched_until_, *wall_clock_);
  for (const LandScene& scene : lands_.all()) {
    shows_.Update(from, launched_until_,
                  {.land = Lands()[scene.land()].name,
                   .terrain = scene.terrain(),
                   .darkness = skies_.DarknessIn(scene.land())},
                  camera_.position, *fireworks_);
  }
}

void Renderer::Strike() {
  const float flash = motion_.lightning * weather_->flash();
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

std::vector<const Program*> Renderer::SharedPrograms() const {
  std::vector<const Program*> programs = {&programs_.surface,
                                          &programs_.instanced};
  if (!lands_.empty()) {
    programs.push_back(&programs_.bark);
  }
  if (!parted_towers_.empty() ||
      std::ranges::any_of(lands_.all(), &LandScene::parts)) {
    programs.push_back(&programs_.parting);
  }
  return programs;
}

std::vector<const Program*> Renderer::WorldPrograms() const {
  std::vector<const Program*> programs = SharedPrograms();
  for (const LandScene& scene : lands_.all()) {
    std::ranges::copy(scene.WorldPrograms(), std::back_inserter(programs));
  }
  return programs;
}

void Renderer::AddHall(CastleModel hall, const castle::Look& look, float floor,
                       std::vector<Bulk> bulks) {
  LandScene* here = Here();
  if (here == nullptr) {
    return;
  }
  auto room =
      std::make_unique<Castle>(land_programs_, std::move(hall), look, floor);
  shadow_map_->Shade(room->program(), 0.0f);
  here->set_hall(std::move(room), std::move(bulks));
}

void Renderer::RemoveHall() {
  if (LandScene* here = Here()) {
    here->set_hall(nullptr, {});
  }
}

void Renderer::set_dungeon(const protocol::Dungeon& dungeon) {
  if (LandScene* here = Here()) {
    here->set_dungeon(dungeon);
  }
}

std::span<const Mechanisms::Heard> Renderer::devices_heard() const {
  const LandScene* here = Here();
  return here != nullptr ? here->heard() : std::span<const Mechanisms::Heard>();
}

bool Renderer::Underground() const {
  const LandScene* here = Here();
  return here != nullptr && here->buried();
}

float Renderer::ShadowStrength(const Atmosphere& atmosphere) const {
  if (!shadows_ || lands_.empty() || !shadow_map_->ready()) {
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

void Renderer::ShadeLand(const Uniforms& shader, const LandScene& land,
                         const Atmosphere& air) {
  land.ground_map().Shade(shader);
  shader.Set("snowed", air.snowed);
  shader.Set("seaGlow", air.sea_glow);
}

RenderFrame Renderer::Enter(const LandScene& land,
                            const RenderFrame& frame) const {
  RenderFrame over = Over(land, frame);
  if (entered_ == &land) {
    return over;
  }
  entered_ = &land;
  land.ground_map().Bind();
  for (const Program* program : SharedPrograms()) {
    ShadeLand(*program, land, over.seen);
  }
  const Vector4 edge =
      ColorNormalize(GetColor(BiomeOf(land.land()).flakes().edge()));
  const Vector3 ember{edge.x, edge.y, edge.z};
  programs_.surface.Set("ember", ember);
  programs_.instanced.Set("ember", ember);
  return over;
}

void Renderer::ForLands(
    const RenderFrame& frame,
    const std::function<void(LandScene&, const RenderFrame&)>& draw,
    Order order) const {
  std::vector<LandScene*> lands = lands_.Nearest(camera_.position);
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
  if (lands_.empty()) {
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
  programs_.land_depth.Set("swing", Swing());
  for (LandScene& scene : lands_.all()) {
    scene.DrawShadows(frame);
  }
  if (parts_.props) {
    work_.shadow_draws += cubes_drawn_.Draw(
        programs_.instanced_depth.shader(),
        [&map](Vector3 at, float reach) { return map.Covers(at, reach); });
    work_.shadow_draws +=
        drop_models_
            ->Draw(drops_,
                   [&](Vector3 at) {
                     return map.Covers(at, kDropReach) &&
                            Vector3Distance(at, camera_.target) < kDropShades;
                   })
            .draws;
    work_.shadow_draws +=
        scrolls_
            ->Draw(ScrollsOver(figures_, clock_),
                   [&](Vector3 at) {
                     return map.Covers(at, QuestScrolls::kReach) &&
                            Vector3Distance(at, camera_.target) < kScrollShades;
                   })
            .draws;
  }
  if (parts_.effects) {
    fx_->DrawSolid(Billows::Pass::kShadow);
  }
  if (parts_.figures) {
    work_.shadow_draws += bodies_drawn_.Draw(
        programs_.instanced_depth.shader(), programs_.instanced_cells.shader(),
        BodyBatch::Pass::kShadow, [&](const Figure& figure) {
          return map.Covers(DrawnAt(figure), kFigureReach);
        });
  }
  map.End();
}

bool Renderer::DrawReflections(const RenderFrame& frame) const {
  const Camera3D& camera = frame.camera;
  std::vector<const Sea*> seas;
  for (const LandScene& scene : lands_.all()) {
    if (scene.sea().mirrors()) {
      seas.push_back(&scene.sea());
    }
  }
  // The water is too far down for them from above.
  if (!reflections_on_ || !parts_.water || seas.empty() || frame.aloft > 0.5f ||
      Underground() || camera.position.y <= Terrain::kSeaLevel) {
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
    return !sea->InView(under, view_projection, frame.atmosphere.fog_far) ||
           sea->Reflecting(frame.steady) <= 0.0f;
  });
  if (seas.empty() || !reflections_->Begin()) {
    EndMode3D();
    return false;
  }
  const auto look = [this](const Vector3& eye, const Atmosphere& air) {
    for (const Program* program : WorldPrograms()) {
      SetFog(*program, air);
      program->Set("eye", eye);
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
      work_.reflected_draws +=
          cubes_drawn_.Draw(programs_.instanced.shader(), shown);
      work_.reflected_draws +=
          land->DrawAutomatons(programs_.instanced.shader(), mirror.shows_near)
              .calls;
    }
    if (parts_.figures) {
      work_.reflected_draws += bodies_drawn_.Draw(
          programs_.instanced.shader(), programs_.instanced_cells.shader(),
          BodyBatch::Pass::kColor, [&](const Figure& figure) {
            return shown(DrawnAt(figure), kFigureReach);
          });
    }
  });
  if (parts_.effects) {
    fx_->DrawSolid(Billows::Pass::kReflection);
  }
  ForLands(
      frame,
      [&](LandScene& land, const RenderFrame& over) {
        land.DrawMirroredDetails(over, mirror, skies_.shown(),
                                 weather_->wetness(), *fires_);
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
    if (figure.dissolve >= 1.0f || figure.lift > 0.5f || figure.leap.aloft ||
        figure.flit) {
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
  for (const auto& [item, mount] : mounts_.all()) {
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
  pets_.ForEach([&feet](uint32_t /*item*/, const Figure& pet) {
    feet.push_back({.at = {pet.position.x, pet.position.z},
                    .radius = 0.3f,
                    .weight = 0.5f * kLean});
  });
  for (const LyingDrop& drop : drops_) {
    if (drop.lies) {
      feet.push_back({.at = {drop.at.x, drop.at.z},
                      .radius = kLoot,
                      .weight = kUnderLoot});
    }
  }
  // Detached limbs, once landed. Fractions of the monster's height, or of
  // kStoneNest for the stones of a tower.
  constexpr float kLimbNest = 0.3f;
  constexpr float kLimbLies = 0.2f;
  constexpr float kStoneNest = 2.0f;
  for (const Figure& figure : figures_) {
    const float tall = figure.tower ? kStoneNest : figure.height;
    for (const Loose& loose : figure.loose) {
      const Vector3& at = loose.where.at;
      const Terrain* terrain = lands_.TerrainAt(at.x, at.z);
      if (loose.dissolve < 1.0f && terrain != nullptr &&
          at.y - terrain->Height(at.x, at.z) < kLimbLies * tall) {
        feet.push_back({.at = {at.x, at.z},
                        .radius = kLimbNest * tall,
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
  const Terrain* below = lands_.TerrainAt(eye.x, eye.z);
  if (below == nullptr ||
      std::ranges::none_of(lands_.all(), &LandScene::has_islands)) {
    return 0.0f;
  }
  // Meters. The part of a hill above this counts as height, which keeps the fog
  // steady for a camera that flies over the land.
  constexpr float kHighGround = 10.0f;
  return AloftAt(eye.y - std::clamp(below->Height(eye.x, eye.z),
                                    Terrain::kSeaLevel, kHighGround));
}

float Renderer::LiftAt(Vector3 at) const {
  const LandScene* land = lands_.At(at.x, at.z);
  return land != nullptr ? land->LiftAt(at) : 0.0f;
}

void Renderer::set_harvested(const std::set<uint32_t>& gone, bool at_once) {
  for (LandScene& scene : lands_.all()) {
    scene.set_harvested(gone, at_once);
  }
}

std::optional<Harvestable> Renderer::PickNode(Ray ray, Vector3 from,
                                              float far) const {
  std::optional<Harvestable> picked;
  for (const LandScene& scene : lands_.all()) {
    if (!IsBy(scene.terrain(), from, far)) {
      continue;
    }
    const std::optional<Harvestable> node = scene.PickNode(ray, from, far);
    if (node && (!picked || Vector3Distance(ray.position, node->at) <
                                Vector3Distance(ray.position, picked->at))) {
      picked = node;
    }
  }
  return picked;
}

std::optional<Harvestable> Renderer::NearestNode(Vector3 from,
                                                 float reach) const {
  std::optional<Harvestable> nearest;
  for (const LandScene& scene : lands_.all()) {
    if (!IsBy(scene.terrain(), from, reach)) {
      continue;
    }
    if (const std::optional<Harvestable> node =
            scene.NearestNode(from, reach)) {
      nearest = node;
      reach = std::hypot(node->at.x - from.x, node->at.z - from.z);
    }
  }
  return nearest;
}

std::optional<Harvestable> Renderer::NodeOf(uint32_t id) const {
  for (const LandScene& scene : lands_.all()) {
    if (const std::optional<Harvestable> node = scene.NodeOf(id)) {
      return node;
    }
  }
  return std::nullopt;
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
  for (const LandScene& scene : lands_.all()) {
    scene.Lights(atmosphere, camera_.target, clock_, lights);
  }
  std::ranges::copy(knots_->Lights(atmosphere.lamplight),
                    std::back_inserter(lights));
  for (const Knot& knot : tower_magic_.knots()) {
    lights.push_back(Knots::LightOf(knot, atmosphere.lamplight));
  }
  for (const Figure& figure : figures_) {
    constexpr float kPlayerTall = 1.8f;
    if (!figure.burning || figure.dissolve >= 1.0f) {
      continue;
    }
    const Vector3& at = figure.position;
    const float tall = figure.height > 0.0f ? figure.height : kPlayerTall;
    const float flicker = 1.5f + 0.3f * std::sin(clock_ * 11.0f + at.x) *
                                     std::sin(clock_ * 3.7f + at.z);
    const float ground = std::max(
        lands_.TerrainAt(at.x, at.z)->HeightUnder(at.x, at.y, at.z), at.y);
    lights.push_back({.at = {at.x, ground + figure.lift + 0.6f * tall, at.z},
                      .color = {flicker, 0.48f * flicker, 0.16f * flicker},
                      .reach = 6.0f});
  }
  weather_->Lights(camera_, atmosphere, lights);
  fireworks_->Lights(lands_.grounds(), lights);
  force_fields_->Lights(lights);
  fx_->Lights(camera_, lands_.grounds(), lights);
  return lights;
}

RenderFrame Renderer::StartFrame() const {
  RenderFrame frame{.steady = camera_,
                    .follows = follows_,
                    .aloft = Aloft(),
                    .heat = heat_,
                    .clock = clock_,
                    .grass = grass_detail_,
                    .leaves = leaf_detail_,
                    .parts = parts_,
                    .shading = {.programs = &programs_,
                                .shadows = shadow_map_.get(),
                                .leaf_gaps = &leaf_gaps_,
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
  const LandScene* around = lands_.At(eye.x, eye.z);
  const float down =
      around != nullptr && parts_.water
          ? Submerged(around->terrain(), around->water(), eye, clock_)
          : 0.0f;
  frame.underwater = down > 0.0f;
  Atmosphere air =
      AirAloft(StyledAir(Lifted(atmosphere_, clear_)), frame.aloft);
  if (Underground()) {
    air.sunlight = {};
    air.lamplight = 1.0f;
    air.flash = 0.0f;
  }
  frame.atmosphere =
      frame.underwater ? Underwater(air, around->water().At(eye.z), down) : air;
  frame.seen = parts_.fog ? frame.atmosphere : Unfogged(frame.atmosphere);
  frame.strength = ShadowStrength(frame.atmosphere);
  GatherEffects(frame.atmosphere);
  frame.camera = ShakenCamera();
  for (LandScene& scene : lands_.all()) {
    scene.Part(frame);
  }
  parted_towers_.Clear();
  if (frame.follows && parts_.figures) {
    parted_towers_.Pick(frame.camera, figures_);
  }
  Gather();
  return frame;
}

void Renderer::GatherEffects(const Atmosphere& atmosphere) const {
  if (lands_.empty()) {
    return;
  }
  GatherEffects(
      *fx_,
      {.grounds = lands_.grounds(),
       .characters = *characters_,
       .atmosphere = atmosphere,
       .look = [this](Vector3 at) { return lands_.At(at.x, at.z)->LookAt(at); },
       .wind = skies_.wind()},
      camera_);
  fireworks_->Gather(camera_);
}

void Renderer::GatherEffects(Fx& fx, const Fx::Scene& scene,
                             const Camera3D& camera) {
  fx.Gather(scene, camera);
  for (const Program* program : fx.programs()) {
    SetAtmosphere(*program, scene.atmosphere);
    program->Set("eye", camera.position);
  }
  fx.set_light(scene.atmosphere);
}

Camera3D Renderer::ShakenCamera() const {
  Camera3D camera = camera_;
  const Vector3 toward = Vector3Subtract(camera_.target, camera_.position);
  const float zoom =
      motion_.zoom * std::min(fx_->Zoom(), 0.6f * Vector3Length(toward));
  camera.position =
      Vector3Add(camera.position, Vector3Scale(Vector3Normalize(toward), zoom));
  const Vector3 shake = Vector3Scale(fx_->Shake(), motion_.blows);
  camera.position = Vector3Add(camera.position, shake);
  camera.target = Vector3Add(camera.target, shake);
  return camera;
}

std::vector<const Program*> Renderer::FramePrograms() const {
  std::vector<const Program*> programs = SharedPrograms();
  programs.insert(
      programs.end(),
      {&sky_dome_->dome_program(), &sky_dome_->cloud_program(),
       &programs_.submerged, &programs_.instanced_cells, &programs_.cells});
  for (const LandScene& scene : lands_.all()) {
    std::ranges::copy(scene.Programs(), std::back_inserter(programs));
  }
  if (!knots_->all().empty() || !tower_magic_.knots().empty()) {
    programs.push_back(&knots_->program());
  }
  return programs;
}

Vector2 Renderer::Swing() const {
  const float wind = Vector2Length(skies_.wind());
  return {1.7f * std::fmod(clock_, 3600.0f),
          0.35f + 0.1f * std::min(wind, 6.0f)};
}

void Renderer::ShadeFrame(const RenderFrame& frame) const {
  const std::vector<const Program*> world = WorldPrograms();
  for (const Program* program : world) {
    SetAtmosphere(*program, frame.seen);
  }
  for (const Program* program :
       {&programs_.instanced_cells, &programs_.cells}) {
    SetAtmosphere(*program, frame.seen);
    program->Set("eye", camera_.position);
    program->Set("clock", clock_);
    program->Set("hairline", hairline_);
  }
  for (const Program* program : FramePrograms()) {
    wires_.Shade(*program, TargetHeight());
    ShadeStyle(*program, frame.atmosphere, camera_, clock_);
  }
  for (const LandScene& scene : lands_.all()) {
    if (!scene.sea().mirrors() && skies_.shares().Of(scene.land()) < 1.0f) {
      // The inks of a meadow have no orange for lava.
      const Atmosphere own =
          skies_.AirOver(scene.land(), weather_->wetness(), sight_);
      Atmosphere air = frame.atmosphere;
      air.inks = own.inks;
      air.inks_by_day = own.inks_by_day;
      ShadeStyle(scene.sea().program(), air, camera_, clock_);
    }
  }
  CastLights(frame);
  const float below = frame.underwater ? LightUnder(frame.atmosphere) : 0.0f;
  const float leafed = LeavesReach(frame.leaves);
  for (const Program* program : world) {
    program->Set("leafed", leafed);
    glow_map_->Shade(*program);
    program->Set("clock", clock_);
    program->Set("underwater", below);
    program->Set("eye", camera_.position);
    shadow_map_->Shade(*program, frame.strength);
  }
  for (const Program* program : fx_->lamplit_programs()) {
    ShadeStyle(*program, frame.atmosphere, camera_, clock_);
    glow_map_->Shade(*program);
    shadow_map_->Shade(*program, frame.strength);
  }
  const Vector2 swing = Swing();
  programs_.surface.Set("swing", swing);
  programs_.parting.Set("swing", swing);
  const LandScene* here = Here();
  if (here == nullptr) {
    return;
  }
  LightFigures(here->OnFigures(frame.seen));
  for (const LandScene& scene : lands_.all()) {
    for (const Program* program : scene.WorldPrograms()) {
      ShadeLand(*program, scene, Over(scene, frame).seen);
    }
  }
  Enter(*here, frame);
  ShadeByClouds(frame, world);
}

void Renderer::LightAs(const Program& program, const Atmosphere& atmosphere) {
  SetAtmosphere(program, atmosphere);
  LightStyle(program, atmosphere);
}

void Renderer::LightFigures(const Atmosphere& atmosphere) const {
  LightAs(programs_.instanced, atmosphere);
}

void Renderer::CastLights(const RenderFrame& frame) const {
  std::vector<PointLight> lights;
  if (!frame.underwater) {
    lights = Lights(frame.atmosphere);
  }
  if (soft_light_) {
    for (const LandScene& scene : lands_.all()) {
      scene.CastleLights(frame.atmosphere, camera_.target, clock_, lights);
    }
  }
  glow_map_->Cast(camera_, lights);
}

void Renderer::ShadeByClouds(const RenderFrame& frame,
                             std::span<const Program* const> programs) const {
  sky_dome_->CastShade(frame.camera, frame.atmosphere, clock_);
  for (const Program* program : programs) {
    sky_dome_->Shade(*program, frame.atmosphere);
  }
  // No cloud shadow under a roof.
  for (const LandScene& scene : lands_.all()) {
    const Castle* castle = scene.castle();
    if (castle == nullptr || scene.indoors() <= 0.5f) {
      continue;
    }
    programs_.instanced.Set("cloudShade", 0.0f);
    castle->program().Set("cloudShade", 0.0f);
  }
}

void Renderer::DrawProps(const RenderFrame& frame) const {
  LightFigures(frame.seen);
  entered_ = nullptr;
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    cubes_drawn_.Draw(programs_.instanced.shader(),
                      [&](Vector3 at, float reach) {
                        return Stands(land, at) && frame.InView(at, reach);
                      });
  });
  const auto magic_in_view = [&](const BoundingBox& box) {
    return frame.InView(box);
  };
  const int knots = knots_->Draw(camera_, frame.seen, follows_, magic_in_view) +
                    knots_->Draw(tower_magic_.knots(), camera_, frame.seen,
                                 follows_, magic_in_view);
  frame.Count(knots, knots * knots_->triangles());
  ForLands(frame, [&](const LandScene& land, const RenderFrame&) {
    const Instances::Drawn figures = land.DrawAutomatons(
        programs_.instanced.shader(), [&](Vector3 at, float reach) {
          return frame.InView(at, reach) && !land.CutAway(at);
        });
    frame.Count(figures.calls, figures.triangles);
  });
  if (flag_) {
    if (const LandScene* land = lands_.At(flag_->x, flag_->z)) {
      Enter(*land, frame);
    }
    cubes_drawn_.DrawAlone(
        programs_.surface,
        {.position = {flag_->x, flag_->y + kPole.y / 2.0f, flag_->z},
         .size = kPole,
         .color = kFlag,
         .shape = Shape::kSpire},
        clock_);
  }
}

void Renderer::DrawFigures(const RenderFrame& frame) const {
  // Hide the player if the camera is inside the head.
  const bool head_shown =
      Vector3Distance(camera_.target, camera_.position) > kOutOfYourHead;
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame& over) {
    const Atmosphere light =
        land != nullptr ? land->OnFigures(over.seen) : over.seen;
    LightFigures(light);
    DrawPartedTowers(land, over.seen, light);
    work_.draws += bodies_drawn_.Draw(
        programs_.instanced.shader(), programs_.instanced_cells.shader(),
        BodyBatch::Pass::kColor, [&](const Figure& figure) {
          if ((figure.you && !head_shown) || !Stands(land, figure.position)) {
            return false;
          }
          return figure.tower ||
                 frame.InView(DrawnAt(figure),
                              std::max(kFigureReach, 1.5f * figure.height));
        });
  });
}

void Renderer::DrawPartedTowers(const LandScene* land, const Atmosphere& seen,
                                const Atmosphere& light) const {
  if (parted_towers_.empty()) {
    return;
  }
  const Unblended solid;
  LightAs(programs_.parting, light);
  work_.draws += parted_towers_.Draw(
      programs_.parting, cubes_drawn_,
      [&](const Figure& tower) { return Stands(land, tower.position); },
      [this](const Figure& tower) { return TowerRock(tower); });
  // The land draws flags and furniture with the same program.
  LightAs(programs_.parting, seen);
}

void Renderer::DrawDrops(const RenderFrame& frame) const {
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    const auto shown = [&](Vector3 at) {
      return Stands(land, at) &&
             Vector3Distance(at, camera_.position) < kDropsFar &&
             frame.InView(at, kDropReach);
    };
    for (const MeshPass::Work& work :
         {drop_models_->Draw(drops_, shown),
          drop_models_->DrawGlints(drops_, frame.camera, shown)}) {
      frame.Count(work.draws, work.triangles);
    }
  });
}

void Renderer::DrawScrolls(const RenderFrame& frame) const {
  const std::vector<QuestScroll> scrolls =
      ScrollsInView(figures_, clock_, camera_.position);
  if (scrolls.empty()) {
    return;
  }
  ForPlaces(frame, [&](const LandScene* land, const RenderFrame&) {
    const auto shown = [&](Vector3 at) {
      return Stands(land, at) && frame.InView(at, 2.0f * QuestScrolls::kReach);
    };
    for (const MeshPass::Work& work :
         {scrolls_->Draw(scrolls, shown),
          scrolls_->DrawGlints(scrolls, frame.camera, shown)}) {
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
    for (const std::vector<Figure>* figures :
         {&figures_, &transits_.leaving()}) {
      for (const Figure& figure : *figures) {
        const Vector3 at = DrawnAt(figure);
        const LandScene& land = *lands_.At(at.x, at.z);
        const Terrain& terrain = land.terrain();
        const Vector3 below{at.x, terrain.HeightUnder(at.x, at.y, at.z), at.z};
        // The shadow map has the sun alone, and a room has torches.
        const std::optional<Vector2> thrown =
            land.castle() != nullptr ? land.castle()->ThrownShade(at)
                                     : std::nullopt;
        const float radius = thrown ? kRoomShadowRadius : kShadowRadius;
        if (!frame.InView(below, radius)) {
          continue;
        }
        DrawShadow(
            terrain, at, radius,
            static_cast<unsigned char>((thrown ? kRoomDarkness : darkness) *
                                       (1.0f - figure.dissolve)),
            thrown.value_or(Vector2{}), thrown ? kOverCarpets : 0.03f);
      }
    }
  }
  if (parts_.effects) {
    for (const auto& [telegraph, landed] : impacts_) {
      DrawImpact(*lands_.TerrainAt(telegraph.at.x, telegraph.at.z), telegraph,
                 (clock_ - landed) / kImpactTime);
    }
  }
  if (flag_ && parts_.props) {
    const Terrain& terrain = *lands_.TerrainAt(flag_->x, flag_->z);
    DrawRing(terrain, *flag_, kRingInner, kRingOuter, kFlag);
    DrawRing(terrain, *flag_, Duels::kFlagReach - 0.2f, Duels::kFlagReach,
             kFlagEdge);
  }
  // Flush the batch before the depth mask changes.
  rlDrawRenderBatchActive();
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
    for (const LandScene& scene : lands_.all()) {
      DrawSubmerged(scene, frame);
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
        land.DrawFires(over, skies_.shown(), weather_->wetness(), figures_,
                       *fires_);
      },
      Order::kFarFirst);
  const LandScene* here = Here();
  if (here != nullptr) {
    Enter(*here, frame);
  }
  const auto [fields, triangles] = force_fields_->Draw(
      frame.camera, frame.seen,
      [&](const BoundingBox& box) { return frame.InView(box); });
  frame.Count(fields, triangles);
  fx_->DrawGhosts(*characters_, programs_.instanced.shader());
  if (here != nullptr) {
    fx_->DrawLight(frame.atmosphere);
    // The alpha of a distortion holds the kind, read by combine.frag.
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
    if (!lands_.empty() && parts_.sky && !frame.underwater && !Underground()) {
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
    const Unblended solid;
    DrawDrops(frame);
    DrawScrolls(frame);
  }
  if (!lands_.empty() && parts_.effects) {
    fx_->DrawSolid();
  }
  const Unblended solid;
  each(&LandScene::DrawLiveMeshes);
}

void Renderer::DrawTransparent(const RenderFrame& frame) const {
  const AlphaMask mask(false);
  if (lands_.empty()) {
    DrawWeather(frame);
    DrawEffects(frame);
    return;
  }
  const auto each =
      [&](const std::function<void(LandScene&, const RenderFrame&)>& draw) {
        ForLands(frame, draw, Order::kFarFirst);
      };
  DrawGroundMarks(frame);
  if (Underground()) {
    DrawEffects(frame);
    return;
  }
  DrawSea(frame);
  each(&LandScene::DrawLighthouses);
  // After the sea, which covers their lower ends.
  each([this](LandScene& land, const RenderFrame& over) {
    land.DrawFallingWater(over, faded_depth_);
  });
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

void Renderer::DrawAhead() {
  if (std::exchange(drawn_ahead_, true)) {
    return;
  }
  const DryRun run;
  if (shadows_ && shadow_map_->ready()) {
    shadow_map_->Begin(camera_, atmosphere_.sun);
    DryRun::Draw({&programs_.surface});
    shadow_map_->End();
  }
  BeginMode3D(camera_);
  {
    const Unblended solid;
    sky_dome_->Draw(camera_, atmosphere_, clock_);
    DryRun::Draw({&programs_.surface, &programs_.bark, &programs_.instanced,
                  &programs_.instanced_cells});
  }
  {
    const AlphaMask mask(false);
    DryRun::Draw({&programs_.surface});
    fx_->DrawAhead();
  }
  EndMode3D();
}

void Renderer::LightAlone(std::span<const Program* const> programs) const {
  for (const Program* program : programs) {
    glow_map_->Shade(*program);
    program->Set("cloudShade", 0.0f);
    program->Set("landHalf", 0.0f);
    program->Set("glowPlace", Vector3{0.0f, 0.0f, 0.0f});
    shadow_map_->Shade(*program, 0.0f);
  }
}

Atmosphere Renderer::PreviewAir() const {
  Atmosphere air = LookOf(0).atmosphere;
  air.sky = kPreviewBackground;
  return air;
}

void Renderer::BeginPreview(const Camera3D& camera, bool lit) const {
  // Alpha 0, for the UI's background to show.
  ClearBackground(
      ColorFromNormalized({kPreviewBackground[0], kPreviewBackground[1],
                           kPreviewBackground[2], 0.0f}));
  Atmosphere preview = PreviewAir();
  if (!lit) {
    preview = {.sky = kPreviewBackground,
               .fog_near = preview.fog_near,
               .fog_far = preview.fog_far,
               .sun = preview.sun,
               .ambient = {1.0f, 1.0f, 1.0f}};
  }
  const std::array<const Program*, 2> programs = {&programs_.surface,
                                                  &programs_.instanced};
  LightAlone(programs);
  for (const Program* program : programs) {
    SetAtmosphere(*program, preview);
    ShadeStyle(*program, preview, camera, clock_);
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
                {.grounds = Grounds(ground),
                 .characters = *characters_,
                 .atmosphere = look.atmosphere,
                 .look = [&look](Vector3) { return look; }},
                camera);
  LightAlone(fx.lamplit_programs());
  for (const Program* program : fx.lamplit_programs()) {
    ShadeStyle(*program, PreviewAir(), camera, clock_);
  }
  BeginPreview(camera);
  for (const Figure& figure : figures) {
    DrawFigure(figure);
  }
  fx.DrawSolid();
  fires_->Start(camera, clock_, false);
  for (const Figure& figure : figures) {
    AddBlaze(figure, [](float, float) { return Terrain::kSeaLevel; }, *fires_);
  }
  fires_->Draw(look.atmosphere);
  fx.DrawGhosts(*characters_, programs_.instanced.shader());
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
  if (const Characters* pet = pets_.LooksOf(item)) {
    pet->Draw(Figure{}, WHITE);
  } else if (const Characters* mount = mounts_.LooksOf(item)) {
    mount->Draw(Figure{}, WHITE);
  } else {
    characters_->DrawItem(item);
  }
  EndMode3D();
}

void Renderer::BuildLooks(int land) const {
  const std::string& name = content_.world.lands(land).name();
  characters_->GrowHairs();
  monsters_.BuildAll(MonstersOf(content_, name));
  npc_looks_.BuildAll(NpcsOf(content_, name));
}

const Characters* Renderer::LooksFor(const Figure& figure) const {
  if (figure.monster) {
    return monsters_.Find(figure.kind);
  }
  if (figure.npc) {
    if (const Characters* animal = npc_looks_.Find(figure.kind)) {
      return animal;
    }
  }
  return characters_.get();
}

Stature Renderer::StatureOf(const Figure& figure) const {
  const float height = HeightOf(figure);
  Stature mark{.at = Vector3Add(figure.position, {0.0f, figure.lift, 0.0f}),
               .yaw = figure.yaw,
               .height = height};
  // Shares of the height. The legs make up most of the width of a spider.
  constexpr float kPerson = 0.17f;
  constexpr float kSpider = 0.6f;
  constexpr float kTower = 0.25f;
  if (figure.spider || figure.tower || !figure.monster) {
    mark.half_wide = height * (figure.spider  ? kSpider
                               : figure.tower ? kTower
                                              : kPerson);
    mark.half_long = mark.half_wide;
  } else if (const Characters* looks = LooksFor(figure)) {
    mark.half_wide = looks->half().x;
    mark.half_long = looks->half().y;
  }
  return mark;
}

void Renderer::FitSpots() {
  fx_->set_around(
      {.mark = [this](const Figure& figure) { return StatureOf(figure); },
       .terrain = [this](Vector3 at) { return lands_.TerrainAt(at.x, at.z); }});
}

std::optional<Gait> Renderer::GaitOf(const Figure& figure) const {
  const Characters* looks = LooksFor(figure);
  return looks != nullptr ? looks->GaitOf(figure) : std::nullopt;
}

Characters::ItemFaces Renderer::FacesOf(uint32_t item) const {
  for (const Characters* body : {pets_.LooksOf(item), mounts_.LooksOf(item)}) {
    if (body != nullptr) {
      return {.faces = body->BodyFaces()};
    }
  }
  return characters_->FacesOf(item);
}

void Renderer::DrawFigure(const Figure& figure) const {
  if (figure.dissolve >= 1.0f) {
    return;
  }
  alone_.Clear();
  AddFigure(figure, alone_);
  alone_.Send();
  alone_.Draw(programs_.instanced.shader());
}

Color Renderer::TowerRock(const LandScene* land) const {
  const uint32_t stone = content_.campus.tower_look().stone();
  return stone != 0        ? GetColor(stone)
         : land != nullptr ? land->look().rock
                           : LookOf(0).rock;
}

void Renderer::AddFigure(const Figure& figure, Instances& into,
                         Instances* cells) const {
  if (figure.barrier) {
    return;
  }
  if (figure.tower) {
    AddTower(figure, into);
    AddLooseStones(figure, into);
    return;
  }
  if (figure.spider) {
    spider_bodies_.Add(figure, spiders_.Parts(figure), into, cells);
    return;
  }
  const Characters* looks = LooksFor(figure);
  const Color color = figure.color;
  if (looks != nullptr && looks->size() > 0) {
    looks->Draw(figure, color, into, cells);
    if (parts_.cloaks) {
      cloaks_->Draw(figure, color, into);
    }
    return;
  }
  const Vector3& at = figure.position;
  const Cube block{.position = {at.x, at.y + 0.5f, at.z}, .color = color};
  cubes_drawn_.Add(block, PlaceOf(block, clock_), figure.dissolve, into);
}

Color Renderer::TowerRock(const Figure& tower) const {
  return TowerRock(lands_.At(tower.position.x, tower.position.z));
}

void Renderer::AddTower(const Figure& tower, Instances& into) const {
  for (const Cube& cube : TowerCubes(tower, TowerRock(tower))) {
    cubes_drawn_.Add(cube, PlaceOf(cube, clock_), tower.dissolve, into);
  }
}

void Renderer::AddLooseStones(const Figure& tower, Instances& into) const {
  if (tower.loose.empty()) {
    return;
  }
  const std::vector<TowerStone> stones =
      TowerStones(tower.color, TowerRock(tower));
  for (const Loose& loose : tower.loose) {
    const float dissolve = std::max(tower.dissolve, loose.dissolve);
    if (dissolve >= 1.0f) {
      continue;
    }
    const Cube& cube = stones[loose.bone].cube;
    const Vector3& at = loose.where.at;
    cubes_drawn_.Add(cube,
                     MatrixScale(cube.size.x, cube.size.y, cube.size.z) *
                         QuaternionToMatrix(loose.where.turn) *
                         MatrixTranslate(at.x, at.y, at.z),
                     dissolve, into);
  }
}

void Renderer::GatherFigure(const Figure& figure) const {
  constexpr BodyBatch::Kind kKind = BodyBatch::Kind::kFigure;
  if (!parted_towers_.Has(figure)) {
    bodies_drawn_.Add(
        figure, kKind,
        [this](const Figure& posed, Instances& bodies, Instances& cells) {
          AddFigure(posed, bodies, &cells);
        });
    return;
  }
  // DrawFigures() has the stones that still stand.
  bodies_drawn_.AddShadow(
      figure, kKind, [this](const Figure& tower, Instances& into, Instances&) {
        AddTower(tower, into);
      });
  bodies_drawn_.Add(figure, kKind,
                    [this](const Figure& tower, Instances& into, Instances&) {
                      AddLooseStones(tower, into);
                    });
}

void Renderer::Gather() const {
  std::vector<const std::vector<Cube>*> cubes = {&cubes_};
  for (const LandScene& scene : lands_.all()) {
    cubes.push_back(&scene.stones());
  }
  cubes_drawn_.Gather(cubes, clock_);

  bodies_drawn_.Clear();
  if (!parts_.figures) {
    return;
  }
  for (const std::vector<Figure>* figures : {&figures_, &transits_.leaving()}) {
    for (const Figure& figure : *figures) {
      GatherFigure(figure);
    }
  }
  const auto add_pet = [this](const Characters* looks, const Figure& pet) {
    if (looks == nullptr) {
      return;
    }
    bodies_drawn_.Add(
        pet, BodyBatch::Kind::kPet,
        [looks](const Figure& posed, Instances& bodies, Instances&) {
          looks->Draw(posed, WHITE, bodies);
        });
  };
  pets_.ForEach([&](uint32_t item, const Figure& pet) {
    add_pet(pets_.LooksOf(item), pet);
  });
  for (const auto& [item, horse] : mounts_.all()) {
    add_pet(mounts_.LooksOf(item), horse);
  }
  bodies_drawn_.Send();
}

void Renderer::DrawSubmerged(const LandScene& land,
                             const RenderFrame& frame) const {
  const auto swims = [&land](const Figure& figure) {
    return figure.swim != Swim::kNone && land.Has(figure.position);
  };
  if (std::ranges::none_of(figures_, swims)) {
    return;
  }
  const Liquid sea = land.water().At(camera_.target.z);
  // Water takes the red first, and lava the blue.
  const Vector4 deep = ColorNormalize(sea.deep);
  const float most = std::max({deep.x, deep.y, deep.z, 0.01f});
  const Vector3 taken = {1.0f - deep.x / most, 1.0f - deep.y / most,
                         1.0f - deep.z / most};
  const Clarity& clarity = sea.plate > 0.0f ? kThickClarity : kWaterClarity;
  const Program& submerged = programs_.submerged;
  submerged.Set("eye", frame.camera.position);
  submerged.Set("seconds", clock_);
  submerged.Set("height", sea.height);
  submerged.Set("taken", taken);
  submerged.Set("clear", clarity.third);
  submerged.Set("sinks", clarity.sinks);
  const auto draw = [&] {
    bodies_drawn_.DrawBlended(submerged.shader(), [&](const Figure& figure) {
      return swims(figure) &&
             frame.InView(figure.position,
                          std::max(kFigureReach, 1.5f * figure.height));
    });
  };
  // The depth first, which leaves the nearest part alone to blend.
  rlDrawRenderBatchActive();
  rlColorMask(false, false, false, false);
  draw();
  const AlphaMask lines(false);
  BeginBlendMode(BLEND_ALPHA);
  draw();
  EndBlendMode();
}

void Renderer::Clear() const {
  const std::array<float, 3>& sky = atmosphere_.sky;
  ClearBackground(ColorFromNormalized({sky[0], sky[1], sky[2], 1.0f}));
}

}  // namespace nanommo
