#include "client/render/land_scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/quest_scrolls.h"
#include "client/render/glow.h"
#include "client/render/leaf_gaps.h"
#include "client/render/rock_cut.h"
#include "client/render/shadows.h"
#include "client/scenery/blaze.h"
#include "client/scenery/brooks.h"
#include "client/scenery/buildings.h"
#include "client/scenery/canyon_fires.h"
#include "client/scenery/canyons.h"
#include "client/scenery/castle/court_trees.h"
#include "client/scenery/castle/forts.h"
#include "client/scenery/footbridge.h"
#include "client/scenery/fountain.h"
#include "client/scenery/ground.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/lamplight.h"
#include "client/scenery/landmarks.h"
#include "client/scenery/sky.h"
#include "client/scenery/stone_wall.h"
#include "client/scenery/survey.h"
#include "common/content/continent.h"
#include "common/content/text.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kFar = std::numeric_limits<float>::max();
constexpr float kFallReach = 12.0f;
// Meters. A campfire with the flames.
constexpr float kFireTall = 3.0f;
/// Meters. Draw distance of small castle details, in the view and in shadows.
constexpr float kCastleFine = 95.0f;
// Where the panes of a window hide the room behind them.
constexpr float kHearthsFar = 37.0f;
constexpr float kCastleShadesFine = 30.0f;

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

// Runs from `from` up to `to` without those that are gone.
std::vector<MeshPass::Run> Without(int from, int to,
                                   std::vector<MeshPass::Run> gone) {
  std::ranges::sort(gone);
  std::vector<MeshPass::Run> kept;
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
std::vector<MeshPass::Run> HiddenFaces(const Chunk& chunk, Vector4 eye) {
  std::vector<MeshPass::Run> hidden;
  for (const Chunk::WallFace& face : chunk.wall) {
    if (BehindWall(face.at, face.out, eye)) {
      hidden.push_back({face.first, face.count});
    }
  }
  return hidden;
}

// Meters from the camera to a box.
float AwayFrom(const Camera3D& camera, const BoundingBox& box) {
  return Vector3Distance(camera.position,
                         Vector3Clamp(camera.position, box.min, box.max));
}

// What the scenery of a land takes from the pool.
std::vector<ProgramPool::Files> ProgramsOf(const Terrain& terrain,
                                           const world::Land& local,
                                           const world::Land& own,
                                           const world::Biome& biome,
                                           bool joined) {
  std::vector<ProgramPool::Files> programs = {{"foliage.vert", "foliage.frag"},
                                              {"fall.vert", "fall.frag"}};
  const auto add = [&programs](bool has, const char* vertex,
                               const char* fragment) {
    if (has) {
      programs.emplace_back(vertex, fragment);
    }
  };
  const bool turf = biome.turf().cover() > 0.0f;
  add(joined || !biome.plants().empty(), "plants.vert", "plants.frag");
  add(joined, "sea_joined.vert", "sea_joined.frag");
  add(!joined, "sea.vert", "sea.frag");
  add(joined, "grass_joined.vert", "grass_joined.frag");
  add(!joined && turf, "grass.vert", "grass.frag");
  add(local.has_castle(), "castle.vert", "castle.frag");
  add(std::ranges::any_of(own.canyons().courts(),
                          &world::Canyons::Court::has_fort),
      "castle.vert", "castle.frag");
  add(std::ranges::any_of(own.town().buildings(),
                          &world::Building::has_fountain),
      "spill.vert", "spill.frag");
  if (terrain.sky() != nullptr) {
    add(true, "foliage.vert", "foliage.frag");
    add(true, "clouds.vert", "clouds.frag");
    add(!biome.plants().empty(), "plants.vert", "plants.frag");
    add(turf, "grass.vert", "grass.frag");
  }
  return programs;
}

}  // namespace

LandScene::LandScene(const Terrain& terrain, int land, const Sources& sources,
                     Shader surface, bool aloft, const Progress& progress)
    : land_(land),
      look_(LookOf(land)),
      terrain_(terrain),
      borderland_(terrain, land, sources.world),
      water_(SeaMixOf(look_, borderland_)) {
  const auto built = [&progress](std::string_view part) {
    if (progress) {
      progress(part);
    }
  };
  ProgramPool& programs = sources.programs;
  const world::Biome& biome = BiomeOf(land);
  const bool far = aloft || terrain.sky() != nullptr;
  if (terrain.sky() != nullptr) {
    terrain_.set_drift(
        std::vector<float>(terrain.sky()->islands().size(), 0.0f));
  }
  if (look_.sea.emission > 0.0f) {
    constexpr float kSeaGlow = 0.5f;
    const float glow = kSeaGlow * look_.sea.emission;
    sea_glow_ = {glow * static_cast<float>(look_.sea.shallow.r) / 255.0f,
                 glow * static_cast<float>(look_.sea.shallow.g) / 255.0f,
                 glow * static_cast<float>(look_.sea.shallow.b) / 255.0f};
  }
  if (biome.has_winter()) {
    const Color snow = GetColor(biome.winter().snow());
    snowed_ = {static_cast<float>(snow.r) / 255.0f,
               static_cast<float>(snow.g) / 255.0f,
               static_cast<float>(snow.b) / 255.0f, biome.winter().crowns()};
  }
  const world::Land local = terrain.shape().join.empty()
                                ? LandOf(sources.world, land)
                                : JoinedLandOf(sources.world, land);
  const world::Land own = LandAt(local, terrain.middle());
  // Compiled while the land takes shape.
  programs.Prepare(
      ProgramsOf(terrain, local, own, biome, !borderland_.empty()));
  paved_ = Paved(own);
  cobbles_ = ColorOf(own.town().paving().stone());
  Survey survey(terrain, own, land, borderland_);
  const std::vector<Brook> brooks = BrooksOf(terrain, survey);
  survey.Add(brooks);
  GroundPaint paint(terrain, look_, biome, survey, borderland_);
  if (own.has_canyons()) {
    paint.AddRock(terrain, own.canyons());
  }
  for (const world::PlowedField& field : own.plowed_fields()) {
    paint.AddRows(terrain, field, biome);
  }
  built("ground colors");
  const Plants kinds = PlantsOf(biome, borderland_);
  if (!kinds.empty()) {
    const ResourceNodes nodes(terrain, land, sources.resources);
    undergrowth_ = std::make_unique<Undergrowth>(
        programs, terrain, survey, biome, own, borderland_, &nodes);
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
    std::ranges::copy(piece.parts.flames, std::back_inserter(hearths_));
  }
  const Lamplight lamplight(town.pieces, still);
  if (own.has_canyons()) {
    std::ranges::move(FortFlags(own.canyons()),
                      std::back_inserter(town.movers));
  }
  doors_ = std::make_unique<Doors>(std::move(doors), lamplight, surface);
  CrossingScene crossing = RaiseCrossing(terrain, own);
  std::ranges::move(crossing.pieces, std::back_inserter(town.pieces));
  std::ranges::move(CourtTrees(local, terrain.middle(), look_.trees),
                    std::back_inserter(town.pieces));
  flames_ = std::move(crossing.flames);
  if (own.has_canyons()) {
    for (const std::vector<Frame>& fires :
         {FiresOf(terrain, own.canyons()), PostFiresOf(own.canyons())}) {
      std::ranges::move(FireFlames(fires, own.canyons().fires()),
                        std::back_inserter(flames_));
    }
  }
  flame_lights_ = FlameLights(flames_);
  built("buildings");
  Scenery scenery = LoadChunks(terrain, look_, borderland_, paint, own, land,
                               kinds, planted, placed, std::move(town.pieces),
                               brooks, lamplight, surface, far);
  chunks_ = std::move(scenery.chunks);
  trunks_ = std::move(scenery.trunks);
  foliage_ = std::make_unique<Foliage>(programs, scenery.leafage);
  built("chunks");
  std::vector<Mesh> meshes;
  meshes.reserve(chunks_.size());
  for (const Chunk& chunk : chunks_) {
    meshes.push_back(chunk.model.meshes[0]);
  }
  ground_map_ = std::make_unique<GroundMap>(terrain, meshes, borderland_);
  window_lights_ = WindowLights(meshes);
  // Town windows are among the static lights already.
  std::erase_if(window_lights_, [&](const PointLight& light) {
    return lamplight.Touches({light.at, light.at});
  });
  FreeCopies(chunks_);
  built("ground map");
  panes_ = std::make_unique<Panes>(terrain, own);
  if (local.has_castle()) {
    castle_ = std::make_unique<Castle>(programs, local.castle(),
                                       terrain.middle(), look_);
    buried_ = local.castle().buried();
  }
  if (castle_ && !own.stages().empty()) {
    mechanisms_ = std::make_unique<Mechanisms>(own, castle_->lamps());
  }
  built("castle");
  if (const auto fort = std::ranges::find_if(own.canyons().courts(),
                                             &world::Canyons::Court::has_fort);
      fort != own.canyons().courts().end()) {
    forts_ = std::make_unique<Castle>(programs, FortsOf(own.canyons()),
                                      LookOf(own.canyons(), *fort),
                                      own.canyons().floor());
  }
  built("forts");
  sea_ = std::make_unique<Sea>(programs, terrain, water_);
  thrown_ =
      std::make_unique<Splashes>(look_.sea, own.liquid().has_burn(), surface);
  falls_ = std::make_unique<Falls>(programs, terrain, look_, brooks);
  sea_->set_plunges(falls_->plunges());
  if (const FountainWater water = WaterOf(placed); !water.pools.empty()) {
    spills_ = std::make_unique<Spills>(programs, water, look_.sea);
  }
  for (const Placed& building : placed) {
    if (building.building.has_fountain()) {
      fountains_.push_back(
          building.frame.At(0.0f, building.building.fountain().rim(), 0.0f));
    }
  }
  if (look_.sea.seam_glow > 0.0f) {
    const Vector4 seam = ColorNormalize(look_.sea.seam);
    fall_light_ = {seam.x * 2.4f, seam.y * 2.4f, seam.z * 2.4f};
  }
  fish_ = std::make_unique<Fish>(terrain, biome.shoals(), surface);
  lilies_ = std::make_unique<Lilies>(terrain, own.lake(), look_, surface);
  built("water");
  if (terrain_.sky() != nullptr) {
    sky_land_ = std::make_unique<SkyLand>(programs, *terrain_.sky(), look_, own,
                                          biome, surface);
  }
  if (far) {
    far_land_ = std::make_unique<FarLand>(
        terrain, Soil(terrain, paint, paved_, EarthOf(look_)), chunks_,
        surface);
    for (Chunk& chunk : chunks_) {
      chunk.sketches = {};
    }
  }
  if (sky_land_) {
    low_clouds_ = std::make_unique<LowClouds>(programs, terrain);
  }
  built("floating islands");
  if (const world::Turf& turf = biome.turf();
      turf.cover() > 0.0f || !borderland_.empty()) {
    grass_ = std::make_unique<Grass>(programs, terrain, paint, turf, own, land,
                                     brooks, borderland_);
  }
  built("grass");
  if (!biome.flyers().empty()) {
    flocks_ =
        std::make_unique<Flocks>(terrain, survey, planted, biome, surface);
  }
  lanterns_ = RoadLanterns(terrain, own);
  std::ranges::copy(BridgeLanterns(terrain, own),
                    std::back_inserter(lanterns_));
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
  for (const StillLight& light : still) {
    if (light.walls_alone) {
      continue;
    }
    sights_.push_back(lamplight.SightFrom(light.at, light.reach));
    constexpr float kGlow = 1.3f;
    const float glow = kGlow * light.strength;
    town_lights_.push_back({.at = light.at,
                            .color = {glow, 0.62f * glow, 0.28f * glow},
                            .reach = light.reach,
                            .painted = true,
                            .sight = static_cast<int>(sights_.size())});
  }
  for (const Vector3& fire : campfires_) {
    // Dimmer in a town, which has other lights. Benches block part of it.
    const bool in_town = lamplight.Touches({fire, fire});
    PointLight light = FireLight(fire, in_town);
    if (in_town) {
      sights_.push_back(lamplight.SightFrom(
          Vector3Add(fire, {0.0f, 1.3f, 0.0f}), light.reach));
      light.sight = static_cast<int>(sights_.size());
    }
    fires_.push_back(light);
  }
  chimneys_ = std::move(town.chimneys);
  movers_ = std::make_unique<Movers>(std::move(town.movers), surface);
  std::vector<Placed> machines = placed;
  if (own.has_castle()) {
    std::ranges::move(AutomatonsOf(own.castle()), std::back_inserter(machines));
  }
  automatons_ = std::make_unique<Automatons>(sources.clockwork, sources.rig,
                                             sources.bodies, machines);
}

LandScene::~LandScene() { UnloadChunks(chunks_); }

void LandScene::set_territory(const Territory& territory, bool wide) {
  territory_ = territory;
  sea_->set_territory(territory, wide);
  if (low_clouds_) {
    low_clouds_->set_territory(territory);
  }
}

void LandScene::set_hall(std::unique_ptr<Castle> hall,
                         std::vector<Bulk> bulks) {
  if (!hall && !hall_) {
    return;
  }
  hall_ = hall != nullptr;
  castle_ = std::move(hall);
  indoors_ = hall_ ? 1.0f : 0.0f;
  bulks_.resize(land_bulks_);
  std::ranges::move(bulks, std::back_inserter(bulks_));
}

void LandScene::set_dungeon(const protocol::Dungeon& dungeon) {
  dungeon_ = dungeon;
}

std::span<const Mechanisms::Heard> LandScene::heard() const {
  return mechanisms_ ? mechanisms_->heard()
                     : std::span<const Mechanisms::Heard>();
}

void LandScene::set_lit_pane(int terminal, float share) {
  panes_->Light(terminal, share);
}

void LandScene::Play(float clock, std::vector<Playing>& playing) const {
  std::ranges::copy(automatons_->playing(), std::back_inserter(playing));
  for (const Vector3& fountain : fountains_) {
    playing.push_back({.name = "fountain", .at = fountain, .seconds = clock});
  }
}

float LandScene::LiftAt(Vector3 at) const {
  return sky_land_ ? sky_land_->Carry(at) : 0.0f;
}

Look LandScene::LookAt(Vector3 at) const {
  // Higher up it's a floating island.
  constexpr float kNear = 3.0f;
  const Look look = borderland_.LookAt(look_, at.x, at.z);
  if (castle_ && castle_->StoreyAt(at)) {
    return UnderStones(look, castle_->floor());
  }
  if (forts_ &&
      std::ranges::any_of(
          terrain_.shape().canyons.courts, [&at](const Canyons::Court& court) {
            return court.yard &&
                   court.yard->Away({.x = at.x, .z = at.z}) < 0.0f;
          })) {
    return UnderStones(look, forts_->floor());
  }
  return paved_.Inside(at.x, at.z) > 0.0f &&
                 at.y < terrain_.Height(at.x, at.z) + kNear
             ? UnderStones(look, cobbles_)
             : look;
}

Vector3 LandScene::WaterAt(float x, float z, float clock) const {
  return nanommo::WaterAt(terrain_, water_, x, z, clock, territory_);
}

std::vector<const Program*> LandScene::WorldPrograms() const {
  std::vector<const Program*> programs;
  for (const Castle* stones : Stonework()) {
    programs.push_back(&stones->program());
  }
  return programs;
}

std::vector<const Castle*> LandScene::Stonework() const {
  std::vector<const Castle*> all;
  for (const Castle* stones : {castle_.get(), forts_.get()}) {
    if (stones != nullptr) {
      all.push_back(stones);
    }
  }
  return all;
}

std::vector<Ray> LandScene::spouts() const {
  std::vector<Ray> spouts;
  if (castle_ && !hall_) {
    for (const Spout& spout : castle_->spouts()) {
      spouts.push_back({spout.at, spout.way});
    }
  }
  return spouts;
}

std::vector<const Program*> LandScene::ShadowedPrograms() const {
  std::vector<const Program*> programs = WorldPrograms();
  programs.push_back(&sea_->program());
  programs.push_back(&falls_->program());
  return programs;
}

std::vector<const Program*> LandScene::Programs() const {
  std::vector<const Program*> programs = WorldPrograms();
  if (grass_) {
    programs.push_back(&grass_->program());
  }
  if (undergrowth_) {
    programs.push_back(&undergrowth_->program());
  }
  programs.push_back(&foliage_->program());
  if (sky_land_) {
    programs.push_back(&sky_land_->foliage().program());
  }
  if (sky_land_ && sky_land_->grass() != nullptr) {
    programs.push_back(&sky_land_->grass()->program());
  }
  if (sky_land_ && sky_land_->undergrowth() != nullptr) {
    programs.push_back(&sky_land_->undergrowth()->program());
  }
  if (low_clouds_) {
    programs.push_back(&low_clouds_->program());
  }
  programs.push_back(&sea_->program());
  programs.push_back(&falls_->program());
  if (spills_) {
    programs.push_back(&spills_->program());
  }
  return programs;
}

void LandScene::Follow(const Camera3D& camera, bool follows, float seconds) {
  if (follows) {
    fades_.Update(camera, trunks_, seconds);
    cut_.Update(camera.target, camera.position, terrain_, seconds);
  } else {
    fades_.Clear();
    cut_.Clear();
  }
  FindCut();
}

void LandScene::FollowIndoors(Vector3 target, float seconds) {
  if (!castle_) {
    return;
  }
  // Smoothed over about half a second.
  const std::optional<Vector2> storey = castle_->StoreyAt(target);
  const float inside = storey ? 1.0f : 0.0f;
  const float share = 1.0f - std::exp(-6.0f * seconds);
  if (storey) {
    storey_ = indoors_ < 0.05f ? *storey : Vector2Lerp(storey_, *storey, share);
  }
  indoors_ += (inside - indoors_) * share;
  torchlit_ += (castle_->Torchlit(target) - torchlit_) * share;
}

void LandScene::FollowSwimmers(const std::vector<Figure>& figures) {
  thrown_->Follow(figures, territory_);
}

void LandScene::AnimateWater(float seconds, float clock, const Camera3D& camera,
                             const std::vector<Figure>& figures,
                             std::span<const Ripple> ripples) {
  const auto surface = [this, clock](float x, float z) {
    return Terrain::kSeaLevel + WaterAt(x, z, clock).y;
  };
  thrown_->Update(seconds, surface);
  fish_->Update(seconds, terrain_, camera.position, figures);
  lilies_->Update(seconds, clock, terrain_, camera.position, figures, ripples);
}

void LandScene::Animate(const Motion& motion) {
  doors_->Update(motion.passers, motion.seconds);
  movers_->Update(motion.seconds, motion.wind, motion.day);
  automatons_->Update(motion.wall_clock, motion.day, motion.camera.position);
  if (mechanisms_ && dungeon_) {
    mechanisms_->Update(motion.seconds, *dungeon_, !arranged_);
    arranged_ = true;
  }
  const Vector2 middle{motion.camera.target.x, motion.camera.target.z};
  if (grass_) {
    grass_->Update(motion.seconds, motion.breeze, middle, motion.feet);
  }
  std::vector<Blighted> patches;
  std::ranges::copy_if(motion.blighted, std::back_inserter(patches),
                       [this](const Blighted& patch) {
                         return territory_.Has(patch.x, patch.z);
                       });
  blight_.Update(motion.seconds, terrain_, patches);
  if (undergrowth_) {
    undergrowth_->Update(motion.seconds, motion.breeze);
  }
  foliage_->set_breeze(motion.breeze);
  if (sky_land_) {
    sky_land_->Update(motion.seconds, motion.breeze, middle, motion.feet);
    terrain_.set_drift(sky_land_->Lifts());
  }
}

void LandScene::set_harvested(const std::set<uint32_t>& gone, bool at_once) {
  if (undergrowth_) {
    undergrowth_->set_harvested(gone, at_once);
  }
}

std::optional<Harvestable> LandScene::PickNode(Ray ray, Vector3 from,
                                               float far) const {
  return undergrowth_ ? Clear(undergrowth_->PickNode(ray, from, far))
                      : std::nullopt;
}

std::optional<Harvestable> LandScene::NearestNode(Vector3 from,
                                                  float reach) const {
  return undergrowth_ ? Clear(undergrowth_->NearestNode(from, reach))
                      : std::nullopt;
}

std::optional<Harvestable> LandScene::NodeOf(uint32_t id) const {
  return undergrowth_ ? undergrowth_->NodeOf(id) : std::nullopt;
}

std::optional<Harvestable> LandScene::Clear(
    std::optional<Harvestable> node) const {
  return node && blight_.Covers(node->at.x, node->at.z) ? std::nullopt : node;
}

void LandScene::AnimateFlocks(float seconds, Vector3 eye, float dark,
                              const std::vector<Figure>& figures) {
  if (flocks_) {
    flocks_->Update(seconds, terrain_, eye, dark, figures);
  }
}

void LandScene::Part(const RenderFrame& frame) {
  parting_.clear();
  movers_part_ = false;
  gives_.reset();
  gone_.clear();
  thin_.clear();
  if (!frame.follows || !frame.parts.land) {
    return;
  }
  CutRock(frame.camera);
  for (const Cuttable& own : cuttable_) {
    if (cut_.Left(own.stand.part) < 1.0f) {
      gone_[own.model].emplace_back(own.stand.first, own.stand.count);
    }
  }
  gives_.emplace(frame.camera);
  movers_part_ =
      std::ranges::any_of(movers_->boxes(), [&](const BoundingBox& box) {
        return gives_->Reaches(box, Parting::Of::kFurniture);
      });
  const std::vector<int> fading = fades_.fading();
  const auto part = [&](const Model& model,
                        std::span<const Chunk::Stand> stands) {
    std::vector<Chunk::Stand> giving;
    std::ranges::copy_if(stands, std::back_inserter(giving),
                         [&](const Chunk::Stand& stand) {
                           if (stand.room >= 0 && stand.room == cut_.room() &&
                               cut_.Left(stand.part) < 1.0f) {
                             return false;
                           }
                           return std::ranges::contains(fading, stand.trunk) ||
                                  gives_->Reaches(stand.box, stand.what);
                         });
    if (!giving.empty()) {
      parting_[&model] = std::move(giving);
    }
  };
  // Signs hang out of the box of their chunk.
  for (const Chunk& chunk : chunks_) {
    for (const Chunk::Sign& sign : chunk.signs) {
      part(sign.model, {&sign.stand, 1});
    }
  }
  for (const Chunk& chunk : chunks_) {
    const bool fades = std::ranges::any_of(fading, [&](int trunk) {
      const Vector3& foot = trunks_[trunk].foot;
      return foot.x >= chunk.box.min.x && foot.x <= chunk.box.max.x &&
             foot.z >= chunk.box.min.z && foot.z <= chunk.box.max.z;
    });
    if (!fades && !gives_->Reaches(chunk.box, Parting::Of::kLeaves)) {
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

std::vector<BoundingBox> LandScene::FurnitureNear(Vector3 at,
                                                  float reach) const {
  std::vector<BoundingBox> near;
  const auto add = [&](std::span<const Chunk::Stand> stands) {
    for (const Chunk::Stand& stand : stands) {
      if ((stand.what == Parting::Of::kFurniture ||
           stand.what == Parting::Of::kSigns) &&
          CheckCollisionBoxSphere(stand.box, at, reach)) {
        near.push_back(stand.box);
      }
    }
  };
  for (const Chunk& chunk : chunks_) {
    add(chunk.stands);
    add(chunk.trims);
    for (const Chunk::Patch& patch : chunk.fine) {
      add(patch.stands);
    }
    for (const Chunk::Sign& sign : chunk.signs) {
      add({&sign.stand, 1});
    }
  }
  return near;
}

void LandScene::CutRock(const Camera3D& camera) {
  // Meters from the camera.
  constexpr float kNear = 18.0f;
  const RockCut cut(terrain_, camera.position, camera.target);
  if (!cut.cuts()) {
    return;
  }
  for (const Chunk& chunk : chunks_) {
    if (chunk.rocks.empty() || AwayFrom(camera, chunk.box) > kNear) {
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

void LandScene::FindCut() {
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

bool LandScene::CutAway(Vector3 at) const {
  // Meters past the inner walls, and over the floor.
  constexpr float kReach = 0.9f;
  constexpr float kOver = 1.0f;
  if (cut_.room() < 0 || cut_.Left(HousePart::kShell) > 0.5f) {
    return false;
  }
  const HouseRoom& room = terrain_.rooms()[cut_.room()];
  return at.y > room.level + kOver && room.Has(at.x, at.z, kReach);
}

bool LandScene::Cuts(const Model& model) const {
  return std::ranges::any_of(
      cuttable_, [&](const Cuttable& own) { return own.model == &model; });
}

std::vector<LandScene::Run> LandScene::Kept(const Model& model, int from,
                                            int to,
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

void LandScene::Lights(const Atmosphere& atmosphere, Vector3 target,
                       float clock, std::vector<PointLight>& lights) const {
  const auto add = [&](PointLight light, float share) {
    for (float& channel : light.color) {
      channel *= share;
    }
    light.sight += light.sight > 0 ? first_sight_ : 0;
    lights.push_back(light);
  };
  for (std::size_t i = 0; i < fires_.size(); ++i) {
    add(fires_[i],
        1.0f + 0.11f * std::sin(clock * 9.0f + static_cast<float>(i) * 2.1f) +
            0.07f * std::sin(clock * 23.0f + static_cast<float>(i)));
  }
  if (atmosphere.lamplight > 0.0f) {
    for (const PointLight& light : town_lights_) {
      add(light, atmosphere.lamplight);
    }
    for (std::size_t i = 0; i < flame_lights_.size(); ++i) {
      add(flame_lights_[i],
          atmosphere.lamplight *
              (1.0f +
               0.03f * std::sin(clock * 3.0f + 2.4f * static_cast<float>(i))));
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
         NearestLights(undergrowth_->lights(), target, kPlantLights)) {
      const Vector4 color = ColorNormalize(light.color);
      const float shine = 0.55f * light.glow *
                          (1.0f + 0.1f * std::sin(clock * 7.0f + light.at.x) +
                           0.06f * std::sin(clock * 17.0f + light.at.z));
      lights.push_back(
          {.at = light.at,
           .color = {shine * color.x, shine * color.y, shine * color.z},
           .reach = light.reach});
    }
  }
  if (atmosphere.lamplight > 0.0f) {
    for (const PointLight& light : window_lights_) {
      add(light, 0.42f * atmosphere.lamplight);
    }
  }
  if (fall_light_) {
    for (const Plunge& plunge : plunges()) {
      lights.push_back({.at = Vector3Add(plunge.at, {0.0f, 1.5f, 0.0f}),
                        .color = *fall_light_,
                        .reach = 12.0f});
    }
  }
}

void LandScene::CastleLights(const Atmosphere& atmosphere, Vector3 target,
                             float clock,
                             std::vector<PointLight>& lights) const {
  for (const Castle* stones : Stonework()) {
    stones->Lights(target, indoors_, storey_, atmosphere.lamplight, clock,
                   lights);
  }
  if (mechanisms_) {
    mechanisms_->Lights(target, clock, lights);
  }
}

Atmosphere LandScene::OnFigures(Atmosphere atmosphere) const {
  constexpr float kAmbient = 0.42f;
  constexpr float kSun = 0.15f;
  constexpr std::array<float, 3> kTorches{0.86f, 0.57f, 0.35f};
  for (std::size_t c = 0; c < atmosphere.ambient.size(); ++c) {
    const float sky =
        atmosphere.ambient[c] * std::lerp(1.0f, kAmbient, indoors_);
    const float torches = indoors_ * torchlit_ * kTorches[c];
    const float whole = sky + torches;
    // The tints of the sky and the ground are not for the torches.
    for (auto* tint : {&atmosphere.sky_tint, &atmosphere.ground_tint}) {
      (*tint)[c] = whole > 0.0f ? ((*tint)[c] * sky + torches) / whole : 0.0f;
    }
    atmosphere.ambient[c] = whole;
  }
  for (float& light : atmosphere.sunlight) {
    light *= std::lerp(1.0f, kSun, indoors_);
  }
  // The hall of a lobby is lit by the faction's colors and not by the land's.
  const auto& share = BiomeOf(land_).figure_light();
  if (!hall_ && !share.empty()) {
    for (int c = 0; c < share.size(); ++c) {
      atmosphere.ambient[c] *= share[c];
      atmosphere.sunlight[c] *= share[c];
      atmosphere.near_share[c] *= share[c];
    }
  }
  return atmosphere;
}

void LandScene::DrawShadows(const RenderFrame& frame) {
  const Vector3 eye = frame.steady.position;
  const Vector3 target = frame.steady.target;
  const ShadowMap& map = *frame.shading.shadows;
  int& draws = frame.work->shadow_draws;
  // Hills outside the view can cast into it.
  const auto casts = [&](const BoundingBox& box) {
    return InSight(box, eye, map.light(), kFar);
  };
  const auto covers = [&map](Vector3 at, float reach) {
    return map.Covers(at, reach);
  };
  if (frame.parts.land) {
    const std::array<float, 3> toward =
        ShadowSun(frame.atmosphere.light_from.value_or(frame.atmosphere.sun));
    const Vector4 sun = {toward[0], toward[1], toward[2], 0.0f};
    const Program& casting = frame.shading.programs->land_depth;
    casting.Set("toward", toward);
    const Texture2D& gaps = frame.shading.leaf_gaps->texture();
    MeshPass pass;
    for (const Chunk& chunk : chunks_) {
      if (!buried_ && casts(chunk.box)) {
        const Mesh& mesh = chunk.model.meshes[0];
        pass.Draw(mesh, casting.shader(), gaps,
                  Without(0, mesh.triangleCount, HiddenFaces(chunk, sun)));
      }
    }
    if (sky_land_) {
      // Those above the player shade the land by Sky::CastShade().
      for (int k = 0; k < std::ssize(sky_land_->islands()); ++k) {
        const SkyLand::Island& island = sky_land_->islands()[k];
        if (target.y > island.box.min.y && casts(island.box)) {
          pass.Place(MatrixTranslate(0.0f, sky_land_->Lift(k), 0.0f));
          const Mesh& mesh = island.model.meshes[0];
          const MeshPass::Run whole = {0, mesh.triangleCount};
          pass.Draw(mesh, casting.shader(), gaps, {&whole, 1});
        }
      }
      pass.Place(MatrixIdentity());
    }
    for (const Castle* stones : Stonework()) {
      // Skips glass and flames.
      stones->program().Set("casting", 1.0f);
      stones->Draw(target, kCastleShadesFine, true, casts,
                   [&pass](const Mesh& mesh, const Material& material) {
                     pass.Draw(mesh, material);
                   });
      stones->program().Set("casting", 0.0f);
    }
    draws += pass.work().draws;
  }
  if (frame.parts.land) {
    draws += blight_.Draw(frame.shading.programs->cells, casts).draws;
  }
  const auto draw = [&draws](bool part, const auto& mesh) {
    if (part && mesh->triangles() > 0) {
      mesh->Draw();
      ++draws;
    }
  };
  draw(frame.parts.water, fish_);
  draw(frame.parts.water, lilies_);
  draw(frame.parts.land, doors_);
  draw(frame.parts.props, movers_);
  if (frame.parts.props) {
    draws +=
        automatons_
            ->Draw(frame.shading.programs->instanced_depth.shader(), covers)
            .calls;
  }
}

void LandScene::DrawMirrored(const RenderFrame& frame, const Mirror& mirror) {
  if (!frame.parts.land) {
    return;
  }
  const auto shows = [&mirror](const BoundingBox& box) {
    return mirror.shows(box, mirror.atmosphere.fog_far);
  };
  MeshPass pass;
  for (const Chunk& chunk : chunks_) {
    if (shows(chunk.box)) {
      pass.Draw(chunk.model.meshes[0], chunk.model.materials[0]);
      if (chunk.trim) {
        pass.Draw(chunk.trim->meshes[0], chunk.trim->materials[0]);
      }
    }
  }
  for (const Castle* stones : Stonework()) {
    stones->Draw(mirror.camera.position, 0.0f, false, shows,
                 [&pass](const Mesh& mesh, const Material& material) {
                   pass.Draw(mesh, material);
                 });
  }
  frame.work->reflected_draws += pass.work().draws;
}

void LandScene::DrawMirroredDetails(const RenderFrame& frame,
                                    const Mirror& mirror,
                                    const protocol::Sky& sky, float wetness,
                                    Fires& fires) {
  int& draws = frame.work->reflected_draws;
  if (frame.parts.land && doors_->triangles() > 0) {
    doors_->Draw();
    ++draws;
  }
  if (frame.parts.props && movers_->triangles() > 0) {
    movers_->Draw();
    ++draws;
  }
  if (std::ranges::any_of(plunges(), [&](const Plunge& plunge) {
        return mirror.shows_near(plunge.at, kFallReach);
      })) {
    falls_->Draw(mirror.atmosphere, frame.clock);
    ++draws;
  }
  if (frame.parts.effects &&
      std::ranges::any_of(campfires_, [&](const Vector3& fire) {
        return mirror.shows_near(fire, kFireTall);
      })) {
    DrawCampfireSmoke(campfires_, mirror.camera, mirror.atmosphere, sky,
                      wetness, frame.clock);
    fires.Start(mirror.camera, frame.clock, false);
    for (const Flame& flame :
         CampfireFlames(campfires_, wetness, frame.clock)) {
      fires.Add(flame);
    }
    fires.Draw(mirror.atmosphere);
  }
}

void LandScene::DrawGrass(Grass& grass, const Blight& blight,
                          const RenderFrame& frame) const {
  const Program& shader = grass.program();
  SetAtmosphere(shader, frame.seen);
  frame.shading.glow->Shade(shader);
  ground_map_->Shade(shader);
  frame.shading.sky->Shade(shader, frame.atmosphere);
  frame.shading.shadows->Shade(shader, frame.strength);
  blight.Shade(shader);
  grass.Draw(frame.camera, frame.view_projection, frame.atmosphere,
             frame.grass);
  frame.Count(grass.draws(), grass.triangles());
}

void LandScene::DrawPlants(Undergrowth& undergrowth, const Grass* grass,
                           const Blight& blight,
                           const RenderFrame& frame) const {
  const Program& shader = undergrowth.program();
  SetAtmosphere(shader, frame.seen);
  frame.shading.glow->Shade(shader);
  ground_map_->Shade(shader);
  frame.shading.sky->Shade(shader, frame.atmosphere);
  frame.shading.shadows->Shade(shader, frame.strength);
  undergrowth.Draw(frame.camera, frame.view_projection, frame.atmosphere,
                   grass != nullptr ? &grass->tread() : nullptr, blight,
                   frame.grass);
  frame.Count(undergrowth.draws(), undergrowth.triangles());
}

void LandScene::DrawLeaves(Foliage& foliage, const RenderFrame& frame) const {
  const Program& shader = foliage.program();
  SetAtmosphere(shader, frame.seen);
  frame.shading.glow->Shade(shader);
  foliage.Draw(frame.camera, frame.view_projection, frame.atmosphere,
               gives_ ? &*gives_ : nullptr, frame.leaves);
  frame.Count(foliage.draws(), foliage.triangles());
}

void LandScene::DrawVegetation(const RenderFrame& frame) {
  if (frame.parts.land && !buried_) {
    DrawLeaves(*foliage_, frame);
    if (sky_land_) {
      DrawLeaves(sky_land_->foliage(), frame);
    }
  }
  if (!frame.parts.grass) {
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

void LandScene::DrawIslands(const RenderFrame& frame) const {
  const Atmosphere above = AboveLand(frame.seen);
  const std::array<const Program*, 2> programs = {
      &frame.shading.programs->bark, &frame.shading.programs->surface};
  for (const Program* program : programs) {
    SetFog(*program, above);
  }
  std::vector<std::pair<float, int>> nearest;
  for (int k = 0; k < std::ssize(sky_land_->islands()); ++k) {
    const BoundingBox& box = sky_land_->islands()[k].box;
    if (InSight(box, frame.steady.position, frame.view_projection,
                above.fog_far)) {
      nearest.emplace_back(AwayFrom(frame.steady, box), k);
    }
  }
  std::ranges::sort(nearest);
  MeshPass pass;
  for (const auto& [away, k] : nearest) {
    const SkyLand::Island& island = sky_land_->islands()[k];
    const std::array<Run, 2> parts = {
        {{0, island.bark}, {island.bark, island.triangles - island.bark}}};
    pass.Place(MatrixTranslate(0.0f, sky_land_->Lift(k), 0.0f));
    for (std::size_t part = 0; part < parts.size(); ++part) {
      if (parts[part].second > 0) {
        Material material = island.model.materials[0];
        material.shader = programs[part]->shader();
        pass.Draw(island.model.meshes[0], material, {&parts[part], 1});
      }
    }
  }
  frame.Count(pass.work());
  for (const Program* program : programs) {
    SetFog(*program, frame.seen);
  }
}

std::vector<std::pair<float, const Chunk*>> LandScene::DrawFarLand(
    const RenderFrame& frame) const {
  // Meters.
  constexpr float kDetailFar = 125.0f;
  std::vector<bool> coarse(chunks_.size());
  if (far_land_) {
    MeshPass pass;
    for (const FarLand::Sector& sector : far_land_->sectors()) {
      if (AwayFrom(frame.steady, sector.box) < kDetailFar) {
        continue;
      }
      for (const int nth : sector.chunks) {
        coarse[nth] = true;
      }
      if (frame.InView(sector.box)) {
        for (const Model& model : sector.models) {
          pass.Draw(model.meshes[0], model.materials[0]);
        }
      }
    }
    frame.Count(pass.work());
  }
  std::vector<std::pair<float, const Chunk*>> standing;
  for (std::size_t i = 0; i < chunks_.size(); ++i) {
    const Chunk& chunk = chunks_[i];
    if (!coarse[i] && frame.InView(chunk.box)) {
      standing.emplace_back(AwayFrom(frame.steady, chunk.box), &chunk);
    }
  }
  std::ranges::stable_sort(standing, {},
                           &std::pair<float, const Chunk*>::first);
  return standing;
}

void LandScene::DrawLand(const RenderFrame& frame) {
  giving_.clear();
  windowed_.clear();
  if (frame.parts.land) {
    if (sky_land_) {
      DrawIslands(frame);
    }
    if (!buried_) {
      DrawChunks(frame);
    }
    const auto shown = [&frame](const BoundingBox& box) {
      return frame.InView(box);
    };
    DrawStones(frame, shown);
    frame.Count(blight_.Draw(frame.shading.programs->cells, shown));
    frame.Count(
        panes_->Draw(frame.shading.programs->cells, frame.clock, shown));
  }
  if (low_clouds_ && frame.parts.sky) {
    low_clouds_->Draw(frame.camera, frame.seen, frame.clock, frame.aloft);
  }
}

void LandScene::DrawStones(
    const RenderFrame& frame,
    const std::function<bool(const BoundingBox&)>& shown) const {
  MeshPass pass;
  for (const Castle* stones : Stonework()) {
    stones->Draw(frame.steady.position, kCastleFine, false, shown,
                 [&pass](const Mesh& mesh, const Material& material) {
                   pass.Draw(mesh, material);
                 });
  }
  if (mechanisms_) {
    mechanisms_->Draw(castle_->material(), shown,
                      [&pass](const Mesh& mesh, const Material& material,
                              const Matrix& place) {
                        pass.Place(place);
                        pass.Draw(mesh, material);
                      });
  }
  frame.Count(pass.work());
}

void LandScene::DrawParted(const RenderFrame& frame) {
  DrawParting(frame);
  DrawCut(frame);
}

void LandScene::DrawBark(
    const RenderFrame& frame,
    std::span<const std::pair<float, const Chunk*>> standing) const {
  MeshPass pass;
  for (const auto& [away, chunk] : standing) {
    Material material = chunk->model.materials[0];
    material.shader = frame.shading.programs->bark.shader();
    pass.Draw(chunk->model.meshes[0], material,
              Kept(chunk->model, 0, chunk->bark));
  }
  frame.Count(pass.work());
}

void LandScene::DrawChunks(const RenderFrame& frame) {
  const std::vector<std::pair<float, const Chunk*>> standing =
      DrawFarLand(frame);
  DrawBark(frame, standing);
  DrawStanding(frame, standing);
  DrawRooms(frame);
  if (doors_->triangles() > 0) {
    doors_->Draw();
    frame.Count(1, doors_->triangles());
  }
}

void LandScene::DrawStanding(
    const RenderFrame& frame,
    std::span<const std::pair<float, const Chunk*>> standing) {
  const Vector3 eye = frame.steady.position;
  MeshPass pass;
  const auto still = [&](const Model& model, int from = 0,
                         const std::vector<Run>& hidden = {}) {
    const Mesh& mesh = model.meshes[0];
    pass.Draw(mesh, model.materials[0],
              Kept(model, from, mesh.triangleCount, hidden));
    if (parting_.contains(&model)) {
      giving_.push_back(&model);
    }
  };
  for (const auto& [away, chunk] : standing) {
    std::vector<Run> panes;
    for (const Chunk::Patch& patch : chunk->fine) {
      const bool cut = Cuts(patch.model);
      if (InSight(patch.box, eye, frame.view_projection,
                  cut ? frame.atmosphere.fog_far : kFineFar)) {
        still(patch.model);
      }
      if (patch.rooms && InSight(patch.rooms->box, eye, frame.view_projection,
                                 cut ? frame.atmosphere.fog_far : kRoomsFar)) {
        windowed_.push_back(&*patch.rooms);
        panes.push_back(patch.panes);
      }
    }
    for (const Chunk::Sign& sign : chunk->signs) {
      const bool cut = sign.stand.room >= 0 && sign.stand.room == cut_.room() &&
                       cut_.Left(HousePart::kShell) < 0.5f;
      if (!cut && frame.InView(sign.stand.box)) {
        still(sign.model);
      }
    }
    if (chunk->trim) {
      still(*chunk->trim, 0, panes);
    }
    still(chunk->model, chunk->bark,
          HiddenFaces(*chunk, {eye.x, eye.y, eye.z, 1.0f}));
  }
  frame.Count(pass.work());
}

void LandScene::DrawRooms(const RenderFrame& frame) {
  // After the walls, which hide most of them.
  MeshPass pass;
  for (const Chunk::Patch::Rooms* rooms : windowed_) {
    const Model& model = rooms->model;
    pass.Draw(model.meshes[0], model.materials[0],
              Kept(model, 0, rooms->glass));
    if (parting_.contains(&model)) {
      giving_.push_back(&model);
    }
  }
  frame.Count(pass.work());
}

void LandScene::DrawParting(const RenderFrame& frame) const {
  const Program& parting = frame.shading.programs->parting;
  const std::vector<int> fading = fades_.fading();
  parting.Set("trunkLeft", 1.0f);
  parting.Set("cutLeft", 1.0f);
  const auto draw = [&](Parting::Of what, bool bark) {
    MeshPass pass;
    for (const Model* model : giving_) {
      std::vector<Run> ranges;
      for (const Chunk::Stand& stand : parting_.at(model)) {
        if (stand.what != what || (stand.trunk >= 0) != bark ||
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
      material.shader = parting.shader();
      const Mesh& mesh = model->meshes[0];
      ReadPlaces(mesh, bark);
      pass.Draw(mesh, material, ranges);
      ReadPlaces(mesh, true);
    }
    frame.Count(pass.work());
  };
  if (giving_.empty() || !gives_) {
    return;
  }
  for (const Parting::Of what :
       {Parting::Of::kLeaves, Parting::Of::kBuilt, Parting::Of::kFurniture,
        Parting::Of::kSigns}) {
    gives_->Shade(parting, what);
    draw(what, false);
    draw(what, true);
  }
}

void LandScene::DrawCut(const RenderFrame& frame) const {
  if (gone_.empty() || !gives_) {
    return;
  }
  const Program& parting = frame.shading.programs->parting;
  gives_->Shade(parting, Parting::Of::kBuilt);
  parting.Set("trunkLeft", 1.0f);
  const auto draw = [&](float left,
                        const std::map<const Model*, std::vector<Run>>& runs) {
    parting.Set("cutLeft", left);
    MeshPass pass;
    for (const auto& [model, ranges] : runs) {
      Material material = model->materials[0];
      material.shader = parting.shader();
      pass.Draw(model->meshes[0], material, ranges);
    }
    frame.Count(pass.work());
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
}

void LandScene::DrawMarks(const RenderFrame& frame) {
  const Program& surface = frame.shading.programs->surface;
  const AlphaMask mask(false);
  rlDisableDepthMask();
  surface.Set("ragged", 1.0f);
  MeshPass pass;
  for (const Chunk& chunk : chunks_) {
    if (frame.parts.land && chunk.marks && frame.InView(chunk.box)) {
      pass.Draw(chunk.marks->meshes[0], chunk.marks->materials[0]);
    }
  }
  frame.Count(pass.work());
  surface.Set("ragged", 0.0f);
  rlEnableDepthMask();
}

void LandScene::DrawLiveMeshes(const RenderFrame& frame) {
  const auto draw = [&frame](bool part, const auto& mesh) {
    if (part && mesh && mesh->triangles() > 0) {
      mesh->Draw();
      frame.Count(1, mesh->triangles());
    }
  };
  draw(frame.parts.water, fish_);
  draw(frame.parts.water, thrown_);
  draw(frame.parts.props, flocks_);
  draw(frame.parts.water, lilies_);
  if (frame.parts.props) {
    DrawMovers(frame);
  }
}

// The flags of a town hang low enough to hide a player.
void LandScene::DrawMovers(const RenderFrame& frame) const {
  if (movers_->triangles() == 0) {
    return;
  }
  if (gives_ && movers_part_) {
    const Program& parting = frame.shading.programs->parting;
    gives_->Shade(parting, Parting::Of::kFurniture);
    parting.Set("trunkLeft", 1.0f);
    parting.Set("cutLeft", 1.0f);
    movers_->Draw(parting.shader());
  } else {
    movers_->Draw();
  }
  frame.Count(1, movers_->triangles());
}

void LandScene::DrawSea(const RenderFrame& frame,
                        std::span<const Ripple> ripples) const {
  const AlphaMask mask(true);
  frame.shading.glow->Shade(sea_->program());
  frame.shading.shadows->Shade(sea_->program(), frame.strength);
  sea_->Draw(frame.steady, frame.seen, frame.clock, frame.heat, ripples,
             sea_->mirrors() ? frame.reflection : 0, frame.underwater);
  frame.Count(1, sea_->triangles());
}

void LandScene::DrawLighthouses(const RenderFrame& frame) const {
  if (!frame.parts.effects) {
    return;
  }
  for (const Lamp& lamp : lighthouses_) {
    const float away = Vector3Distance(lamp.at, frame.steady.position);
    const float strength =
        frame.atmosphere.lamplight *
        std::clamp(1.2f - away / (1.6f * frame.atmosphere.fog_far), 0.0f, 1.0f);
    if (strength > 0.0f) {
      constexpr float kRound = 0.35f;
      DrawBeams(lamp.at, kRound * frame.clock, lamp.light, strength,
                frame.steady.position);
      frame.Count(1, 0);
    }
  }
}

void LandScene::DrawFallingWater(const RenderFrame& frame,
                                 DepthLayer& layer) const {
  if (!frame.parts.water) {
    return;
  }
  const AlphaMask mask(true);
  frame.shading.shadows->Shade(falls_->program(), frame.strength);
  const Parting* gives = gives_ ? &*gives_ : nullptr;
  int draws = falls_->Draw(frame.seen, frame.clock, gives, &layer);
  if (sky_land_) {
    draws += falls_->DrawSky(AboveLand(frame.seen), frame.clock,
                             sky_land_->Lifts(), gives, &layer);
  }
  frame.Count(draws, falls_->triangles());
  if (spills_) {
    frame.shading.glow->Shade(spills_->program());
    spills_->Draw(frame.steady, frame.seen, frame.clock,
                  gives_ ? &*gives_ : nullptr);
    frame.Count(1, spills_->triangles());
  }
}

void LandScene::DrawGlass(const RenderFrame& frame) {
  if (windowed_.empty()) {
    return;
  }
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  MeshPass pass;
  for (const Chunk::Patch::Rooms* rooms : std::views::reverse(windowed_)) {
    const Model& model = rooms->model;
    const float dim = Clamp((AwayFrom(frame.steady, rooms->box) - kClearTo) /
                                (kRoomsFar - kClearTo),
                            0.0f, 1.0f);
    Color& tint = model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color;
    tint.a = static_cast<unsigned char>(std::lround(
        255.0f * std::lerp(kPane, 1.0f, dim * dim * (3.0f - 2.0f * dim))));
    const Mesh& mesh = model.meshes[0];
    pass.Draw(mesh, model.materials[0],
              Kept(model, rooms->glass, mesh.triangleCount));
    tint.a = 255;
  }
  frame.Count(pass.work());
  EndBlendMode();
  rlEnableDepthMask();
}

void LandScene::DrawFaded(const RenderFrame& frame, DepthLayer& layer) {
  const std::vector<int> fading = fades_.fading();
  if (fading.empty() || !gives_) {
    return;
  }
  const Program& parting = frame.shading.programs->parting;
  const auto draw = [&](const Program& program, int trunk) {
    MeshPass pass;
    for (const auto& [model, stands] : parting_) {
      std::vector<Run> ranges;
      for (const Chunk::Stand& stand : stands) {
        if (stand.trunk == trunk) {
          ranges.push_back({stand.first, stand.count});
        }
      }
      if (ranges.empty()) {
        continue;
      }
      Material material = model->materials[0];
      material.shader = program.shader();
      pass.Draw(model->meshes[0], material, ranges);
    }
    frame.Count(pass.work());
  };
  const AlphaMask mask(true);
  const bool layered = layer.Begin();
  if (layered) {
    for (const int trunk : fading) {
      draw(frame.shading.programs->surface, trunk);
    }
    layer.End();
    layer.Shade(parting);
    rlDisableDepthMask();
    // The marks of what's behind fade with it, and the lines in finish.glsl.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
  }
  gives_->Shade(parting, Parting::Of::kLeaves);
  parting.Set("cutLeft", 1.0f);
  for (const int trunk : fading) {
    const float left = layered ? fades_.Left(trunk) : 1.0f;
    parting.Set("trunkLeft", left);
    draw(parting, trunk);
  }
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableDepthMask();
}

void LandScene::DrawFires(const RenderFrame& frame, const protocol::Sky& sky,
                          float wetness, const std::vector<Figure>& figures,
                          Fires& fires) const {
  DrawCampfireSmoke(campfires_, frame.camera, frame.atmosphere, sky, wetness,
                    frame.clock);
  fires.Start(frame.camera, frame.clock);
  for (const Flame& flame : CampfireFlames(campfires_, wetness, frame.clock)) {
    fires.Add(flame);
  }
  for (const Flame& flame : flames_) {
    if (Vector3Distance(flame.at, frame.camera.position) <
        frame.atmosphere.fog_far) {
      fires.Add(flame);
    }
  }
  for (const Flame& flame : hearths_) {
    if (Vector3Distance(flame.at, frame.camera.position) < kHearthsFar) {
      fires.Add(flame);
    }
  }
  for (const Castle* stones : Stonework()) {
    for (const Flame& flame : stones->fires()) {
      if (Vector3Distance(flame.at, frame.camera.position) < kCastleFine) {
        fires.Add(flame);
      }
    }
  }
  const auto surface = [&](float x, float z) {
    return Terrain::kSeaLevel + WaterAt(x, z, frame.clock).y;
  };
  for (const Figure& figure : figures) {
    if (territory_.Has(figure.position.x, figure.position.z)) {
      AddBlaze(figure, surface, fires);
    }
  }
  for (const QuestScroll& scroll :
       ScrollsInView(figures, frame.clock, frame.camera.position)) {
    if (territory_.Has(scroll.at.x, scroll.at.z)) {
      fires.AddHalo(GlowOf(scroll));
    }
  }
  fires.Draw(frame.atmosphere);
  frame.Count(1, fires.triangles());
  std::vector<Chimney> smoking = chimneys_;
  std::erase_if(smoking,
                [this](const Chimney& chimney) { return CutAway(chimney.at); });
  DrawChimneys(smoking, frame.camera, frame.atmosphere, sky, frame.clock);
}

}  // namespace nanommo
