#include "client/scenery/ground_paint.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/canyons.h"
#include "client/scenery/ground.h"
#include "client/scenery/plants.h"
#include "client/scenery/rocks.h"
#include "client/scenery/shapes.h"
#include "client/scenery/undergrowth.h"
#include "common/content/plowed_fields.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

namespace nanommo {

namespace {

// Meters from the edge of a floating island, past the triangles that cross it.
constexpr float kPastEdge = 4.0f;

float Ramp(float value, float from, float to) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Color Toward(Color color, Color other, float share) {
  Color mixed = ColorLerp(color, other, share);
  mixed.a = color.a;
  return mixed;
}

}  // namespace

GroundPaint::GroundPaint(const Terrain& terrain, const Look& look)
    : across_(terrain.cells() + 1),
      slopes_(static_cast<std::size_t>(across_) * across_) {
  colors_.reserve(static_cast<std::size_t>(across_) * across_);
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      if (terrain.OutAt(i, j) > kPastEdge) {
        colors_.push_back(LevelColor(look));
        continue;
      }
      const auto [x, z] = terrain.CornerAt(i, j);
      colors_.push_back(PatchyGroundColor(terrain, look,
                                          {x, terrain.Corner(i, j), z},
                                          GroundNormal(terrain, i, j).y));
    }
  }
}

namespace {

// The floor and the drifts of a biome over the colors of the heights.
class FloorPaint {
 public:
  FloorPaint(const Terrain& terrain, const Survey& survey,
             const NoiseOrigin& origin, const Look& look,
             const world::Floor& floor, const Plants& plants)
      : terrain_(terrain),
        survey_(survey),
        origin_(origin),
        look_(look),
        floor_(floor),
        woods_(ColorOf(floor_.woods(), 255)),
        soil_(ColorOf(floor_.soil(), 255)),
        mud_(ColorOf(floor_.mud(), 255)),
        patches_(ColorOf(floor_.patches(), 255)) {
    for (const world::Plant& plant : plants) {
      if (plant.blush() > 0.0f) {
        blushes_.push_back({.habitat = Habitat(terrain, survey, plant, origin),
                            .color = PlantColor(plant),
                            .share = plant.blush()});
      }
    }
  }

  // Color of the ground at `at`, where `up` is the y of the normal. `floored`
  // leaves out what's under the sea or past the edge of an island.
  Color At(Vector3 at, float up, bool floored, Layer layer) const {
    const Color color =
        PatchyGroundColor(terrain_, origin_, look_, at, up, layer);
    return floored ? Over(color, at, up, layer) : color;
  }

  float Bare(Vector3 at, float up) const {
    return BareShare(BeltHeight(terrain_, at.y), up, look_.belts);
  }

 private:
  Color Over(Color color, Vector3 at, float up, Layer layer) const {
    const float height = BeltHeight(terrain_, at.y);
    const LocalPlace own = origin_.Local(at.x, at.z);
    const float grassy = GrassShare(height, up, look_.belts, layer);
    color = Toward(color, soil_, floor_.soil_share() * grassy);
    if (floor_.patches_share() > 0.0f) {
      const float patch = Fractal(origin_.seed + 5601, own.x / floor_.patch(),
                                  own.z / floor_.patch(), 3);
      color = Toward(color, patches_,
                     floor_.patches_share() *
                         (1.0f - SnowShare(height, look_.belts)) *
                         Ramp(patch, -0.05f, 0.3f));
    }
    if (floor_.woods_share() > 0.0f) {
      const float shaded = 1.0f - Ramp(survey_.ToTree(at.x, at.z), 0.8f, 4.5f);
      const float uneven =
          0.75f +
          0.5f * Fractal(origin_.seed + 5602, own.x / 6.0f, own.z / 6.0f, 2);
      color = Toward(
          color, woods_,
          std::min(floor_.woods_share() * shaded * grassy * uneven, 1.0f));
    }
    if (floor_.mud_share() > 0.0f) {
      const float wet = (1.0f - Ramp(survey_.ToWater(at.x, at.z), 1.0f, 9.0f)) *
                        (1.0f - Ramp(height, 0.5f, 1.8f));
      color = Toward(color, mud_, floor_.mud_share() * wet);
    }
    for (const Blush& blush : blushes_) {
      color = Toward(color, blush.color,
                     blush.share * grassy * blush.habitat.At(at.x, at.z));
    }
    return color;
  }

  struct Blush {
    Habitat habitat;
    Color color;
    float share;
  };

  const Terrain& terrain_;
  const Survey& survey_;
  NoiseOrigin origin_;
  const Look& look_;
  const world::Floor& floor_;
  Color woods_;
  Color soil_;
  Color mud_;
  Color patches_;
  std::vector<Blush> blushes_;
};

}  // namespace

GroundPaint::GroundPaint(const Terrain& terrain, const Look& look,
                         const world::Biome& biome, const Survey& survey,
                         const Borderland& borderland)
    : GroundPaint(terrain, look) {
  const FloorPaint own(terrain, survey, OriginOf(terrain), look, biome.floor(),
                       biome.plants());
  // For each neighbor, in the order of the grounds on the way there.
  std::vector<std::vector<FloorPaint>> floors;
  const Plants none;
  for (const Borderland::Neighbor& next : borderland.neighbors()) {
    std::vector<FloorPaint>& way = floors.emplace_back();
    way.reserve(next.grounds.size());
    for (const Borderland::Ground& ground : next.grounds) {
      way.emplace_back(terrain, survey, ground.origin, ground.look,
                       ground.floor,
                       ground.biome == nullptr ? none : ground.biome->plants());
    }
  }
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      const float height = terrain.Corner(i, j);
      const bool floored = BeltHeight(terrain, height) >= -1.0f &&
                           terrain.OutAt(i, j) <= kPastEdge;
      const auto [x, z] = terrain.CornerAt(i, j);
      const Vector3 at{x, height, z};
      const float up = GroundNormal(terrain, i, j).y;
      const float road = 1.0f - Ramp(survey.ToRoad(x, z), -0.9f, 1.3f);
      const std::size_t corner = static_cast<std::size_t>(j) * across_ + i;
      const uint32_t earth = floored ? survey.earth(x, z) : 0;
      Color dust = ColorOf(earth, 255);
      float bare = floored ? own.Bare(at, up) : 0.0f;
      struct Beside {
        const FloorPaint& north;
        const FloorPaint& south;
        float next;
      };
      // Of the neighbors, whose grounds take over from ours.
      std::optional<Beside> beside;
      for (std::size_t k = 0; k < floors.size(); ++k) {
        const Borderland::Neighbor& next = borderland.neighbors()[k];
        const float share = borderland.Share(next, x, z);
        if (share <= 0.0f) {
          continue;
        }
        const Borderland::Mix mix =
            Borderland::MixAt(next, borderland.South(next, x, z));
        beside.emplace(floors[k][mix.north], floors[k][mix.north + 1],
                       mix.next);
        dust = Toward(dust, ColorOf(next.road, 255), share);
      }
      if (floored && beside) {
        bare = std::lerp(beside->north.Bare(at, up), beside->south.Bare(at, up),
                         beside->next);
      }
      const auto painted = [&](Layer layer) {
        Color color = floored ? own.At(at, up, true, layer) : colors_[corner];
        if (beside) {
          color =
              Toward(beside->north.At(at, up, floored, layer),
                     beside->south.At(at, up, floored, layer), beside->next);
        }
        if (floored && road > 0.0f && BeltHeight(terrain, height) > -0.2f) {
          color = Toward(color, dust, 0.92f * road);
        }
        return color;
      };
      bare *= 1.0f - road;
      if (bare > 0.0f) {
        slopes_[corner] = {.turf = painted(Layer::kTurf),
                           .rock = painted(Layer::kRock),
                           .bare = bare};
      }
      colors_[corner] = painted(Layer::kMixed);
    }
  }
  if (!terrain.shape().join.empty()) {
    AddDykes(terrain);
  }
}

void GroundPaint::AddDykes(const Terrain& terrain) {
  // Meters to a dyke's furthest rock, and across a patch of the paint.
  constexpr float kReach = 112.0f;
  constexpr float kPatch = 6.0f;
  const TileJoin& join = terrain.shape().join;
  const uint32_t seed = terrain.seed() - join.land_seed;
  const int last = across_ - 1;
  // Past the edge of the tile too, where the land gives way to the seam.
  const auto on = [&](int i, int j) {
    const auto [x, z] = terrain.CornerAt(std::clamp(i, 0, last), j);
    return j >= 0 && j <= last ? terrain.OnADyke(x, z)
                               : DykeTop(terrain.seed(), join,
                                         {.x = x, .z = z}) > Terrain::kSeaLevel;
  };
  for (const Seam& seam : join.seams) {
    if (seam.dyke.width <= 0.0f) {
      continue;
    }
    const float top = terrain.corner().z;
    const auto row = [&](float z) {
      return std::clamp(static_cast<int>((z - top) / Terrain::kCell), 0, last);
    };
    const int first = row(seam.z - kReach);
    const int end = row(seam.z + kReach);
    const int side = last + 3;
    std::vector<uint8_t> rock(static_cast<std::size_t>(end - first + 3) * side);
    for (int j = first - 1; j <= end + 1; ++j) {
      for (int i = -1; i <= last + 1; ++i) {
        rock[(j - first + 1) * side + i + 1] = on(i, j) ? 1 : 0;
      }
    }
    for (int j = first; j <= end; ++j) {
      for (int i = 0; i <= last; ++i) {
        int near = 0;
        for (int down = 0; down <= 2; ++down) {
          for (int right = 0; right <= 2; ++right) {
            near += rock[(j - first + down) * side + i + right];
          }
        }
        if (near == 0) {
          continue;
        }
        const auto [x, z] = terrain.CornerAt(i, j);
        const float level = Ramp(GroundNormal(terrain, i, j).y, 0.5f, 0.95f);
        const float patch =
            Ramp(Fractal(seed + 6311, x / kPatch, z / kPatch, 2), -0.1f, 0.2f);
        const Color basalt =
            ColorLerp(kBasalt, kBasaltTop, 0.6f * level + 0.4f * patch);
        const std::size_t corner = static_cast<std::size_t>(j) * across_ + i;
        const float share = Ramp(static_cast<float>(near), 0.0f, 5.0f);
        for (Color* color :
             {&colors_[corner], &slopes_[corner].turf, &slopes_[corner].rock}) {
          *color = Toward(*color, basalt, share);
        }
      }
    }
  }
}

void GroundPaint::AddRock(const Terrain& terrain,
                          const world::Canyons& canyons) {
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      const std::size_t corner = static_cast<std::size_t>(j) * across_ + i;
      const auto [x, z] = terrain.CornerAt(i, j);
      for (Color* color :
           {&colors_[corner], &slopes_[corner].turf, &slopes_[corner].rock}) {
        *color = BesideColumns(terrain, canyons, x, z, *color);
      }
    }
  }
}

void GroundPaint::AddRows(const Terrain& terrain,
                          const world::PlowedField& field,
                          const world::Biome& biome) {
  constexpr float kShare = 0.5f;
  const auto plant =
      std::ranges::find(biome.plants(), field.plant(), &world::Plant::name);
  if (plant == biome.plants().end()) {
    return;
  }
  const FieldPlan plan(field);
  const Color color = PlantColor(*plant);
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      const auto [x, z] = terrain.CornerAt(i, j);
      const float outside =
          std::max(plan.Outside(x, z), FieldPlan::kLine - plan.At(x, z).past);
      const float share = kShare * (1.0f - Ramp(outside, -1.0f, 1.0f));
      if (share > 0.0f) {
        Color& ground = colors_[static_cast<std::size_t>(j) * across_ + i];
        ground = Toward(ground, color, share);
      }
    }
  }
}

}  // namespace nanommo
