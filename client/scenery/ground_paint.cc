#include "client/scenery/ground_paint.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/canyons.h"
#include "client/scenery/ground.h"
#include "client/scenery/plants.h"
#include "client/scenery/shapes.h"
#include "client/scenery/undergrowth.h"
#include "common/terrain/noise.h"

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
    : across_(terrain.cells() + 1) {
  colors_.reserve(static_cast<std::size_t>(across_) * across_);
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      if (terrain.OutAt(i, j) > kPastEdge) {
        colors_.push_back(LevelColor(look));
        continue;
      }
      const Vector3 at{i * Terrain::kCell - terrain.half_size(),
                       terrain.Corner(i, j),
                       j * Terrain::kCell - terrain.half_size()};
      colors_.push_back(
          PatchyGroundColor(terrain, look, at, GroundNormal(terrain, i, j).y));
    }
  }
}

GroundPaint::GroundPaint(const Terrain& terrain, const Look& look,
                         const world::Biome& biome, const Survey& survey)
    : GroundPaint(terrain, look) {
  const world::Floor& floor = biome.floor();
  const Color woods = ColorOf(floor.woods(), 255);
  const Color soil = ColorOf(floor.soil(), 255);
  const Color mud = ColorOf(floor.mud(), 255);
  const Color patches = ColorOf(floor.patches(), 255);
  struct Blush {
    Habitat habitat;
    Color color;
    float share;
  };
  std::vector<Blush> blushes;
  for (const world::Plant& plant : biome.plants()) {
    if (plant.blush() > 0.0f) {
      blushes.push_back({.habitat = Habitat(terrain, survey, plant),
                         .color = PlantColor(plant),
                         .share = plant.blush()});
    }
  }
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      const float height = BeltHeight(terrain, terrain.Corner(i, j));
      if (height < -1.0f || terrain.OutAt(i, j) > kPastEdge) {
        continue;
      }
      const float x = i * Terrain::kCell - terrain.half_size();
      const float z = j * Terrain::kCell - terrain.half_size();
      Color& color = colors_[static_cast<std::size_t>(j) * across_ + i];
      const float grassy =
          GrassShare(height, GroundNormal(terrain, i, j).y, look.belts);
      color = Toward(color, soil, floor.soil_share() * grassy);
      if (floor.patches_share() > 0.0f) {
        const float patch = Fractal(terrain.seed() + 5601, x / floor.patch(),
                                    z / floor.patch(), 3);
        color = Toward(color, patches,
                       floor.patches_share() *
                           (1.0f - SnowShare(height, look.belts)) *
                           Ramp(patch, -0.05f, 0.3f));
      }
      if (floor.woods_share() > 0.0f) {
        const float shaded = 1.0f - Ramp(survey.ToTree(x, z), 0.8f, 4.5f);
        const float uneven = 0.75f + 0.5f * Fractal(terrain.seed() + 5602,
                                                    x / 6.0f, z / 6.0f, 2);
        color = Toward(
            color, woods,
            std::min(floor.woods_share() * shaded * grassy * uneven, 1.0f));
      }
      if (floor.mud_share() > 0.0f) {
        const float wet = (1.0f - Ramp(survey.ToWater(x, z), 1.0f, 9.0f)) *
                          (1.0f - Ramp(height, 0.5f, 1.8f));
        color = Toward(color, mud, floor.mud_share() * wet);
      }
      for (const Blush& blush : blushes) {
        color = Toward(color, blush.color,
                       blush.share * grassy * blush.habitat.At(x, z));
      }
      const float road = 1.0f - Ramp(survey.ToRoad(x, z), -0.9f, 1.3f);
      if (road > 0.0f && height > -0.2f) {
        color = Toward(color, ColorOf(survey.earth(x, z), 255), 0.92f * road);
      }
    }
  }
}

void GroundPaint::AddRock(const Terrain& terrain,
                          const world::Canyons& canyons) {
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      Color& color = colors_[static_cast<std::size_t>(j) * across_ + i];
      color = BesideColumns(terrain, canyons,
                            i * Terrain::kCell - terrain.half_size(),
                            j * Terrain::kCell - terrain.half_size(), color);
    }
  }
}

}  // namespace nanommo
