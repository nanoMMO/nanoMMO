#include "client/scenery/undergrowth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/shadows.h"
#include "client/scenery/blight.h"
#include "client/scenery/borderland.h"
#include "client/scenery/chunks.h"
#include "client/scenery/grass.h"
#include "client/scenery/ground.h"
#include "client/scenery/plants.h"
#include "client/scenery/rolls.h"
#include "client/scenery/shapes.h"
#include "client/scenery/wall_line.h"
#include "common/content/buildings.h"
#include "common/content/plowed_fields.h"
#include "common/content/resources.h"
#include "common/content/scatter.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters.
constexpr float kTile = 8.0f;
constexpr float kSeen = 45.0f;
constexpr float kNear = 20.0f;
// Seen from here at most, a kind keeps the meshes it has nearby.
constexpr float kSmall = 36.0f;

// Seconds that a harvested node takes to break, and to grow back.
constexpr float kBreaks = 0.35f;
constexpr float kGrows = 1.5f;

// What the instance buffers hold, which a view at the ground's height fills
// about a quarter of.
constexpr int kMost = 16384;

float Ramp(float value, float from, float to) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Packed(Color color) {
  return static_cast<float>(color.r * 65536 + color.g * 256 + color.b);
}

struct Detail {
  float share;
  float reach;
};

Detail DetailOf(GrassDetail detail) {
  return detail == GrassDetail::kLow ? Detail{.share = 0.5f, .reach = 0.6f}
                                     : Detail{.share = 1.0f, .reach = 1.0f};
}

Color GlowColor(const world::Plant& plant, int color) {
  if (plant.has_candles()) {
    return ColorOf(plant.candles().flame(), 255);
  }
  if (plant.has_crack()) {
    return ColorOf(plant.crack().color(), 255);
  }
  if (plant.has_log()) {
    return ColorOf(plant.log().wood(), 255);
  }
  const std::vector<Color> colors = PlantColors(plant);
  return colors.empty() ? PlantColor(plant) : colors[color];
}

}  // namespace

Habitat::Habitat(const Terrain& terrain, const Survey& survey,
                 const world::Plant& plant)
    : Habitat(terrain, survey, plant, OriginOf(terrain)) {}

Habitat::Habitat(const Terrain& terrain, const Survey& survey,
                 const world::Plant& plant, const NoiseOrigin& origin)
    : survey_(survey), scatter_(terrain, plant, origin) {}

float Habitat::At(float x, float z) const {
  return Allows(x, z)
             ? scatter_.DensityAt(x, z,
                                  [this](float along, float across) {
                                    return survey_.ToTree(along, across);
                                  })
             : 0.0f;
}

std::optional<Sprout> Habitat::In(int i, int j, Scatter::Room room) const {
  const std::optional<Sprout> sprout = scatter_.In(
      i, j,
      [this](float along, float across) {
        return survey_.ToTree(along, across);
      },
      room);
  return sprout && Allows(sprout->x, sprout->z) ? sprout : std::nullopt;
}

bool Habitat::Allows(float x, float z) const {
  constexpr float kBeside = 7.0f;
  return !scatter_.plant().inland() || survey_.ToWater(x, z) <= kBeside;
}

namespace {

// One kind of plant and the number that PlantsOf() gives it.
class Sower {
 public:
  Sower(const Terrain& terrain, const Survey& survey, const world::Plant& plant,
        int number, std::vector<Planted>& planted)
      : terrain_(terrain),
        survey_(survey),
        plant_(plant),
        number_(number),
        colors_(static_cast<int>(PlantColors(plant).size())),
        planted_(planted) {}

  /// Rows of the pattern of the land that it's from.
  void Sow(const NoiseOrigin& origin, int first, int last, Scatter::Room room) {
    const Habitat habitat(terrain_, survey_, plant_, origin);
    const Scatter& scatter = habitat.scatter();
    for (int j = first; j < last; ++j) {
      for (int from = 0; from < scatter.across(); from += Scatter::kStretch) {
        if (!scatter.Grows(from, j)) {
          continue;
        }
        const int to = std::min(from + Scatter::kStretch, scatter.across());
        for (int i = from; i < to; ++i) {
          if (const std::optional<Sprout> sprout = habitat.In(i, j, room)) {
            Plant(*sprout);
          }
        }
      }
    }
  }

  void Plant(const Sprout& sprout, uint32_t node = 0) {
    if (!survey_.Free(sprout.x, sprout.z)) {
      return;
    }
    planted_.push_back(
        {.at = {sprout.x, terrain_.Height(sprout.x, sprout.z), sprout.z},
         .slope = {sprout.east, sprout.south},
         .scale = sprout.scale,
         .yaw = sprout.yaw,
         .dice = sprout.dice,
         .plant = number_,
         .color = colors_ > 0
                      ? std::min(static_cast<int>(sprout.tint *
                                                  static_cast<float>(colors_)),
                                 colors_ - 1)
                      : 0,
         .node = node});
  }

 private:
  const Terrain& terrain_;
  const Survey& survey_;
  const world::Plant& plant_;
  int number_;
  int colors_;
  std::vector<Planted>& planted_;
};

}  // namespace

Plants PlantsOf(const world::Biome& biome, const Borderland& borderland) {
  Plants plants = biome.plants();
  for (const Borderland::Neighbor& next : borderland.neighbors()) {
    plants.MergeFrom(next.biome->plants());
  }
  return plants;
}

std::vector<Planted> PlacePlants(const Terrain& terrain, const Survey& survey,
                                 const Plants& plants,
                                 const Borderland& borderland,
                                 const ResourceNodes* nodes) {
  std::vector<Planted> planted;
  const auto rows = [](float meters, const world::Plant& plant) {
    return static_cast<int>(meters / plant.spacing());
  };
  const float across = 2.0f * terrain.half_size();
  const auto own = [&borderland](float x, float z) {
    return borderland.OwnPlants(x, z);
  };
  int number = 0;
  for (const world::Plant& plant : plants) {
    Sower sower(terrain, survey, plant, number, planted);
    if (nodes != nullptr && nodes->Harvests(number)) {
      for (const ResourceNode& node : nodes->Of(number, own)) {
        sower.Plant(node.at, node.id);
      }
    } else {
      sower.Sow(OriginOf(terrain), 0, rows(across, plant), own);
    }
    ++number;
  }
  constexpr float kHalf = 0.5f * kBlendBand;
  for (const Borderland::Neighbor& next : borderland.neighbors()) {
    const auto its = [&](float x, float z) {
      const bool past = next.south ? z >= next.seam : z < next.seam;
      return past ? 0.0f : borderland.Plants(next, x, z);
    };
    for (const world::Plant& plant : next.biome->plants()) {
      Sower sower(terrain, survey, plant, number++, planted);
      // The server has no nodes of a land in the next one.
      if (nodes != nullptr && nodes->Harvests(*next.biome, plant)) {
        continue;
      }
      sower.Sow(next.origin,
                next.south ? -rows(kHalf, plant) - 1 : rows(across, plant),
                next.south ? 0 : rows(across + kHalf, plant) + 1, its);
    }
  }
  return planted;
}

std::vector<Planted> PlaceVerges(
    const Terrain& terrain, const world::Town& town,
    const google::protobuf::RepeatedPtrField<world::Plant>& plants) {
  std::vector<Planted> planted;
  if (terrain.town() <= 0.0f || !town.has_stone_wall()) {
    return planted;
  }
  // Meters, from the center line to the boulders of the foot, how far past it
  // they grow, and what a gate stays clear by.
  const world::StoneWall wall = Filled(town.stone_wall());
  const float foot = 0.5f * wall.thickness() + 0.12f;
  constexpr float kDeep = 0.75f;
  constexpr float kClear = 0.8f;
  const WallLine line(terrain, town);
  for (const world::Verge& verge : wall.verges()) {
    const auto found =
        std::ranges::find(plants, verge.plant(), &world::Plant::name);
    if (found == plants.end()) {
      continue;
    }
    const world::Plant& plant = *found;
    const uint32_t seed = wall.seed() + SeedOf(plant.name());
    const auto colors = static_cast<int>(PlantColors(plant).size());
    int nth = 0;
    for (const WallLine::Run& run : line.runs()) {
      for (float along = run.from + kClear; along < run.to - kClear;) {
        Rolls rolls(seed, nth++);
        // Closer together in some stretches than in others.
        const float crowd =
            std::exp(-1.6f * Fractal(seed, along / 5.0f, 2.5f, 2));
        along += verge.spacing() * crowd * rolls.Between(0.35f, 1.65f);
        const float deep = rolls.Between(0.0f, 1.0f);
        const float out = foot + kDeep * deep * deep;
        const Vector3 at =
            line.At(along, rolls.Chance(0.72f) ? out : -out, 0.0f);
        if (along > run.to - kClear || !terrain.Walkable(at.x, at.z)) {
          continue;
        }
        planted.push_back(
            {.at = {at.x, terrain.Height(at.x, at.z), at.z},
             .scale = (plant.size().smallest() +
                       plant.size().spread() * rolls.Between(0.0f, 0.7f)) /
                      UsualSize(plant),
             .yaw = kTurn * rolls.Between(0.0f, 1.0f),
             .dice = rolls.Between(0.0f, 1.0f),
             .plant = static_cast<int>(found - plants.begin()),
             .color = colors > 0
                          ? static_cast<int>(rolls.Between(0.0f, 0.999f) *
                                             static_cast<float>(colors))
                          : 0});
      }
    }
  }
  return planted;
}

std::vector<Planted> PlaceRows(const Terrain& terrain,
                               const world::PlowedField& field,
                               const Plants& plants) {
  const auto found =
      std::ranges::find(plants, field.plant(), &world::Plant::name);
  if (found == plants.end()) {
    return {};
  }
  const FieldPlan plan(field);
  // As tall as the kind gets.
  const float scale =
      (found->size().smallest() + found->size().spread()) / UsualSize(*found);
  const int across = static_cast<int>(field.across() / field.spacing());
  const int rows =
      static_cast<int>((field.rows() - FieldPlan::kLine) / field.spacing());
  std::vector<Planted> planted;
  planted.reserve(static_cast<std::size_t>(across) * rows);
  for (int row = 0; row < rows; ++row) {
    for (int k = 0; k < across; ++k) {
      const float right =
          field.spacing() *
          (static_cast<float>(k) - 0.5f * static_cast<float>(across - 1));
      const Place at =
          plan.Of({.right = right,
                   .past = FieldPlan::kLine +
                           field.spacing() * (static_cast<float>(row) + 0.5f)});
      planted.push_back({.at = {at.x, terrain.Height(at.x, at.z), at.z},
                         .scale = scale,
                         .yaw = plan.yaw(),
                         .plant = static_cast<int>(found - plants.begin())});
    }
  }
  return planted;
}

std::vector<PlantLight> NearestLights(std::span<const PlantLight> lights,
                                      Vector3 eye, std::size_t most) {
  constexpr float kFar = 48.0f;
  constexpr float kFades = 3.0f;
  std::vector<std::pair<float, const PlantLight*>> near;
  for (const PlantLight& light : lights) {
    const float away = Vector3Distance(light.at, eye);
    if (away < kFar) {
      near.emplace_back(away, &light);
    }
  }
  const std::size_t kept = std::min(most, near.size());
  const auto end = near.begin() + std::min(most + 1, near.size());
  std::partial_sort(near.begin(), end, near.end());
  const float next = near.size() > most ? near[most].first : kFar;
  std::vector<PlantLight> nearest;
  for (std::size_t k = 0; k < kept; ++k) {
    nearest.push_back(*near[k].second);
    nearest.back().glow *=
        std::clamp((next - near[k].first) / kFades, 0.0f, 1.0f);
  }
  return nearest;
}

Undergrowth::Undergrowth(ProgramPool& programs, const Terrain& terrain,
                         const Survey& survey, const world::Biome& biome,
                         const world::Land& own, const Borderland& borderland,
                         const ResourceNodes* nodes)
    : planted_(PlacePlants(terrain, survey, biome.plants(), borderland, nodes)),
      program_(programs, "plants.vert", "plants.frag") {
  const Plants plants = PlantsOf(biome, borderland);
  std::ranges::copy(PlaceVerges(terrain, own.town(), biome.plants()),
                    std::back_inserter(planted_));
  for (const world::PlowedField& field : own.plowed_fields()) {
    std::ranges::copy(PlaceRows(terrain, field, biome.plants()),
                      std::back_inserter(planted_));
  }
  std::vector<PlantCorner> corners;
  for (const world::Plant& plant : plants) {
    Kind kind{.seen = plant.has_seen() ? plant.seen() : kSeen,
              .glow = plant.glow(),
              .bends = Bends(plant),
              .tall = plant.has_log() && !plant.log().standing()
                          ? 0.3f
                          : UsualSize(plant)};
    for (const Color& color : PlantColors(plant)) {
      kind.colors.push_back(Packed(color));
    }
    if (kind.colors.empty()) {
      kind.colors.push_back(Packed(WHITE));
    }
    for (int shape = 0; shape < 2 * kShapes; ++shape) {
      const std::vector<PlantCorner> grown =
          GrowPlant(plant, Hash(SeedOf(plant.name()), shape % kShapes, 11),
                    shape >= kShapes);
      kind.shapes[shape] = {.first = static_cast<int>(corners.size()),
                            .count = static_cast<int>(grown.size())};
      corners.insert(corners.end(), grown.begin(), grown.end());
    }
    kinds_.push_back(std::move(kind));
  }

  for (const Planted& plant : planted_) {
    const world::Plant& kind = plants[plant.plant];
    if (const std::optional<ResourceNode> node =
            plant.node != 0 ? nodes->Find(plant.node) : std::nullopt) {
      nodes_[plant.node] = {
          .at = plant.at,
          .size = plant.scale * UsualSize(kind),
          .color = GlowColor(kind, plant.color),
          .resource = node->resource->id(),
          .stub = node->resource->stub(),
          .light = kind.light() > 0.0f ? static_cast<int>(lights_.size()) : -1,
          .glow = kind.glow()};
    }
    if (kind.light() > 0.0f) {
      // A seam lies flat and is all light.
      const bool seam = kind.has_crack();
      const float tall = seam ? 0.0f : plant.scale * UsualSize(kind);
      lights_.push_back({.at = Vector3Add(plant.at, {0.0f, tall + 0.35f, 0.0f}),
                         .color = GlowColor(kind, plant.color),
                         .glow = seam ? 0.5f * kind.glow() : kind.glow(),
                         .reach = kind.light()});
    }
  }

  const Place corner = terrain.corner();
  const auto along =
      static_cast<int>(std::ceil(2.0f * terrain.half_size() / kTile));
  const auto tile_of = [&](const Planted& plant) {
    const auto square = [&](float past) {
      return std::clamp(static_cast<int>(past / kTile), 0, along - 1);
    };
    return square(plant.at.z - corner.z) * along +
           square(plant.at.x - corner.x);
  };
  std::ranges::stable_sort(planted_, {}, tile_of);
  for (std::size_t k = 0; k < planted_.size();) {
    const int square = tile_of(planted_[k]);
    Tile tile{.first = static_cast<int>(k)};
    constexpr float kMostEver = std::numeric_limits<float>::max();
    tile.box = {{kMostEver, kMostEver, kMostEver},
                {-kMostEver, -kMostEver, -kMostEver}};
    for (; k < planted_.size() && tile_of(planted_[k]) == square; ++k) {
      const Planted& plant = planted_[k];
      const float size = 1.5f * plant.scale * UsualSize(plants[plant.plant]);
      const Vector3 room{size, size, size};
      tile.box.min = Vector3Min(tile.box.min, Vector3Subtract(plant.at, room));
      tile.box.max = Vector3Max(tile.box.max, Vector3Add(plant.at, room));
      tile.seen = std::max(tile.seen, kinds_[plant.plant].seen);
      ++tile.count;
    }
    tiles_.push_back(tile);
  }

  vertices_ = rlLoadVertexArray();
  rlEnableVertexArray(vertices_);
  corners_ = rlLoadVertexBuffer(
      corners.data(), static_cast<int>(corners.size() * sizeof(PlantCorner)),
      false);
  constexpr int kStride = sizeof(PlantCorner);
  const auto attribute = [](int place, int parts, int type, bool normalized,
                            std::size_t offset) {
    rlSetVertexAttribute(place, parts, type, normalized, kStride,
                         static_cast<int>(offset));
    rlEnableVertexAttribute(place);
  };
  attribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 4, RL_FLOAT, false,
            offsetof(PlantCorner, at));
  attribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 3, RL_FLOAT, false,
            offsetof(PlantCorner, normal));
  attribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, RL_FLOAT, false,
            offsetof(PlantCorner, grain));
  attribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE, true,
            offsetof(PlantCorner, color));
  for (const Attribute& each : kAttributes) {
    rlEnableVertexAttribute(each.at);
    rlSetVertexAttributeDivisor(each.at, 1);
  }
  for (unsigned int& buffer : buffers_) {
    buffer = rlLoadVertexBuffer(nullptr, kMost * sizeof(Instance), true);
  }
  rlDisableVertexArray();
  upload_.reserve(kMost);
}

Undergrowth::~Undergrowth() {
  rlUnloadVertexArray(vertices_);
  rlUnloadVertexBuffer(corners_);
  for (const unsigned int buffer : buffers_) {
    rlUnloadVertexBuffer(buffer);
  }
}

void Undergrowth::Update(float seconds, const Breeze& breeze) {
  breeze_ = breeze;
  std::erase_if(changing_, [&](uint32_t id) {
    Node& node = nodes_.at(id);
    const float to = node.gone ? node.stub : 1.0f;
    const float step = seconds / (node.gone ? kBreaks : kGrows);
    Resize(node, node.left > to ? std::max(node.left - step, to)
                                : std::min(node.left + step, to));
    return node.left == to;
  });
}

void Undergrowth::set_harvested(const std::set<uint32_t>& gone, bool at_once) {
  for (auto& [id, node] : nodes_) {
    if (node.gone == gone.contains(id)) {
      continue;
    }
    node.gone = !node.gone;
    if (at_once) {
      Resize(node, node.gone ? node.stub : 1.0f);
      changing_.erase(id);
    } else {
      changing_.insert(id);
    }
  }
}

void Undergrowth::Resize(Node& node, float left) {
  node.left = left;
  if (node.light >= 0) {
    lights_[node.light].glow = left * node.glow;
  }
}

std::optional<Harvestable> Undergrowth::PickNode(Ray ray, Vector3 from,
                                                 float far) const {
  std::optional<Harvestable> picked;
  float nearest = std::numeric_limits<float>::max();
  for (const auto& [id, node] : nodes_) {
    if (node.gone || std::hypot(node.at.x - from.x, node.at.z - from.z) > far) {
      continue;
    }
    // At least as wide as a finger's aim at a flower.
    const float half = std::max(0.4f * node.size, 0.3f);
    const BoundingBox box{
        {node.at.x - half, node.at.y, node.at.z - half},
        {node.at.x + half, node.at.y + std::max(node.size, 0.4f),
         node.at.z + half}};
    const RayCollision hit = GetRayCollisionBox(ray, box);
    if (hit.hit && hit.distance < nearest) {
      nearest = hit.distance;
      picked = Shown(id, node);
    }
  }
  return picked;
}

std::optional<Harvestable> Undergrowth::NearestNode(Vector3 from,
                                                    float reach) const {
  std::optional<Harvestable> found;
  for (const auto& [id, node] : nodes_) {
    const float away = std::hypot(node.at.x - from.x, node.at.z - from.z);
    if (!node.gone && away <= reach) {
      reach = away;
      found = Shown(id, node);
    }
  }
  return found;
}

std::optional<Harvestable> Undergrowth::NodeOf(uint32_t id) const {
  const auto node = nodes_.find(id);
  return node != nodes_.end() ? std::optional(Shown(id, node->second))
                              : std::nullopt;
}

Harvestable Undergrowth::Shown(uint32_t id, const Node& node) {
  return {.node = id,
          .resource = node.resource,
          .at = node.at,
          .size = node.size,
          .color = node.color,
          .gone = node.gone};
}

void Undergrowth::Gather(const Camera3D& camera, const Matrix& view_projection,
                         const Atmosphere& atmosphere, const Tread* tread,
                         const Blight& blight, GrassDetail detail) {
  const Detail own = DetailOf(detail);
  for (Kind& kind : kinds_) {
    for (std::vector<Instance>& instances : kind.shown) {
      instances.clear();
    }
  }
  const Vector3 focus = FocusOf(camera);
  const float ahead = Vector3Distance(focus, camera.position);
  int left = kMost;
  for (const Tile& tile : tiles_) {
    if (!InSight(tile.box, camera.position, view_projection,
                 std::min(own.reach * tile.seen + ahead, atmosphere.fog_far))) {
      continue;
    }
    for (int k = tile.first; k < tile.first + tile.count; ++k) {
      const Planted& plant = planted_[k];
      Kind& kind = kinds_[plant.plant];
      const float to_eye = Vector3Distance(plant.at, camera.position);
      const float away = std::min(to_eye, Vector3Distance(plant.at, focus));
      const float reach =
          std::min(own.reach * kind.seen * (0.75f + 0.25f * plant.dice),
                   atmosphere.fog_far);
      if (away >= reach || to_eye >= atmosphere.fog_far ||
          (plant.dice >= own.share && plant.node == 0) || left == 0 ||
          blight.Covers(plant.at.x, plant.at.z)) {
        continue;
      }
      // It grows out of the ground as it comes near, and gives way to a camera
      // right behind it.
      const float whole = plant.node != 0 ? nodes_.at(plant.node).left : 1.0f;
      const float grown = whole * (1.0f - Ramp(away, 0.6f * reach, reach)) *
                          Ramp(to_eye, 0.8f, 2.4f);
      if (grown < 0.03f) {
        continue;
      }
      Vector2 push{};
      if (tread != nullptr && kind.bends) {
        const Tread::Bent bent = tread->At(plant.at.x, plant.at.z);
        push = {bent.x, bent.z};
      }
      const int shape =
          static_cast<int>(plant.dice * 97.0f) % kShapes +
          (kind.seen > kSmall && away > kNear + 4.0f * plant.dice ? kShapes
                                                                  : 0);
      kind.shown[shape].push_back(
          {.place = {plant.at.x,
                     plant.at.y +
                         (lift_ ? lift_(plant.at.x, plant.at.z) : 0.0f),
                     plant.at.z, plant.scale * grown},
           .own = {plant.yaw, plant.dice, kind.colors[plant.color]},
           .lay = {plant.slope.x, plant.slope.y, push.x, push.y}});
      --left;
    }
  }
}

void Undergrowth::Draw(const Camera3D& camera, const Matrix& view_projection,
                       const Atmosphere& atmosphere, const Tread* tread,
                       const Blight& blight, GrassDetail detail) {
  draws_ = 0;
  triangles_ = 0;
  Gather(camera, view_projection, atmosphere, tread, blight, detail);
  upload_.clear();
  for (const Kind& kind : kinds_) {
    for (const std::vector<Instance>& instances : kind.shown) {
      upload_.insert(upload_.end(), instances.begin(), instances.end());
    }
  }
  if (upload_.empty()) {
    return;
  }
  program_.Set("eye", camera.position);
  const float clock = breeze_.clock();
  program_.Set("clock", clock);
  const Vector3 wind = breeze_.wind();
  program_.Set("wind", wind);
  const Vector2 drift = breeze_.drift();
  program_.Set("drift", drift);
  program_.Set("mvp", view_projection);
  // Two kinds of sampler on one slot would keep it from drawing.
  constexpr int kShadows = ShadowMap::kSlot;
  program_.Set("shadowMap", kShadows);

  rlDrawRenderBatchActive();
  turn_ = (turn_ + 1) % kBuffers;
  rlDisableBackfaceCulling();
  rlEnableVertexArray(vertices_);
  rlUpdateVertexBuffer(buffers_[turn_], upload_.data(),
                       static_cast<int>(upload_.size() * sizeof(Instance)), 0);
  std::size_t first = 0;
  for (const Kind& kind : kinds_) {
    const Vector3 nature{kind.tall, kind.bends ? 1.0f : 0.0f, kind.glow};
    bool set = false;
    for (int shape = 0; shape < 2 * kShapes; ++shape) {
      const auto count = static_cast<int>(kind.shown[shape].size());
      if (count == 0) {
        continue;
      }
      if (!set) {
        program_.Set("nature", nature);
        set = true;
      }
      rlEnableShader(program_.shader().id);
      rlEnableVertexBuffer(buffers_[turn_]);
      for (const Attribute& each : kAttributes) {
        rlSetVertexAttribute(
            each.at, each.parts, RL_FLOAT, false, sizeof(Instance),
            static_cast<int>(first * sizeof(Instance) + each.offset));
      }
      const Stretch& stretch = kind.shapes[shape];
      rlDrawVertexArrayInstanced(stretch.first, stretch.count, count);
      first += count;
      ++draws_;
      triangles_ += count * stretch.count / 3;
    }
  }
  rlDisableVertexBuffer();
  rlDisableVertexArray();
  rlEnableBackfaceCulling();
  rlDisableShader();
}

}  // namespace nanommo
