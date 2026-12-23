#include "client/render/picking.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

#include <raymath.h>

#include "common/content/npcs.h"
#include "common/terrain/storeys.h"

namespace nanommo {
namespace {

// Meters.
constexpr float kHalfWidth = 0.4f;
constexpr float kHeight = 1.8f;

// Step and range of the ray march in meters. The range is the fog distance.
constexpr float kStep = 0.5f;
constexpr float kFarthest = 150.0f;
// An integer count, since a float accumulator drifts.
constexpr int kSteps = static_cast<int>(kFarthest / kStep);

constexpr float kGroundBox = 0.35f;
constexpr Color kBrass{181, 148, 66, 255};

template <typename Test>
const Figure* Pick(const std::vector<Figure>& figures, const Ray& ray,
                   Test test) {
  const Figure* picked = nullptr;
  float nearest = std::numeric_limits<float>::infinity();
  for (const Figure& figure : figures) {
    if (!test(figure)) {
      continue;
    }
    const Vector3& at = figure.position;
    const float height = std::max(kHeight, figure.height);
    const float half = kHalfWidth * height / kHeight;
    const RayCollision hit = GetRayCollisionBox(
        ray, {.min = {at.x - half, at.y, at.z - half},
              .max = {at.x + half, at.y + height, at.z + half}});
    if (hit.hit && hit.distance < nearest) {
      nearest = hit.distance;
      picked = &figure;
    }
  }
  return picked;
}

}  // namespace

const Figure* PickNpc(const std::vector<Figure>& figures, const Ray& ray,
                      Vector3 you) {
  return Pick(figures, ray, [you](const Figure& figure) {
    return figure.npc &&
           (figure.talks || !figure.teaches.empty() || !figure.sells.empty() ||
            !figure.quests.empty() || !figure.meets.empty() ||
            figure.faction != 0) &&
           std::hypot(figure.position.x - you.x, figure.position.z - you.z) <=
               kTalkReach;
  });
}

bool Ours(const Figure& figure, uint32_t rival_of) {
  return figure.monster && rival_of != 0 && figure.faction == rival_of;
}

bool Enemy(const Figure& figure, std::string_view enemy, uint32_t rival_of) {
  if (figure.monster || figure.npc || figure.you) {
    return false;
  }
  return (!enemy.empty() && figure.guild == enemy) ||
         (rival_of != 0 && figure.faction != 0 && figure.faction != rival_of);
}

const Figure* PickMonster(const std::vector<Figure>& figures, const Ray& ray,
                          uint32_t opponent, std::string_view enemy,
                          uint32_t rival_of) {
  return Pick(figures, ray, [opponent, enemy, rival_of](const Figure& figure) {
    return ((figure.monster && !Ours(figure, rival_of)) ||
            Picked(figure, 0, opponent) || Enemy(figure, enemy, rival_of)) &&
           figure.to != protocol::MOTION_DEAD;
  });
}

const Figure* PickAnyone(const std::vector<Figure>& figures, const Ray& ray) {
  return Pick(figures, ray, [](const Figure& figure) { return !figure.you; });
}

bool Picked(const Figure& figure, uint32_t target, uint32_t target_player) {
  if (figure.monster) {
    return target != 0 && figure.id == target;
  }
  return !figure.npc && target_player != 0 && figure.id == target_player;
}

// First castle floor that the ray crosses downward.
std::optional<Vector3> PickFloor(const Terrain& terrain, const Ray& ray) {
  const Storeys* storeys = terrain.storeys();
  if (storeys == nullptr || ray.direction.y >= 0.0f) {
    return std::nullopt;
  }
  constexpr float kFine = 0.1f;
  constexpr float kFar = 60.0f;
  float before = ray.position.y;
  for (float along = kFine; along < kFar; along += kFine) {
    const Vector3 at =
        Vector3Add(ray.position, Vector3Scale(ray.direction, along));
    if (storeys->bounds().Has(at.x, at.z)) {
      const float ground = terrain.Height(at.x, at.z);
      // Cancels the step tolerance of Under().
      const Storeys::Footing under =
          storeys->Under(before - Storeys::kStep, at.x, at.z, ground);
      if (under.height >= at.y && under.height <= before) {
        return Vector3{at.x, under.height, at.z};
      }
    }
    before = at.y;
  }
  return std::nullopt;
}

std::optional<Vector3> PickGround(const Terrain& terrain, const Ray& ray) {
  const auto below = [&terrain, &ray](float along) {
    const Vector3 at =
        Vector3Add(ray.position, Vector3Scale(ray.direction, along));
    return at.y < terrain.Height(at.x, at.z);
  };
  if (const std::optional<Vector3> floor = PickFloor(terrain, ray)) {
    return floor;
  }
  float near = 0.0f;
  for (int step = 1; step <= kSteps; ++step) {
    float far = static_cast<float>(step) * kStep;
    if (below(far)) {
      for (int halving = 0; halving < 12; ++halving) {
        const float middle = (near + far) / 2.0f;
        (below(middle) ? far : near) = middle;
      }
      return Vector3Add(ray.position, Vector3Scale(ray.direction, far));
    }
    near = far;
  }
  return std::nullopt;
}

std::optional<Vector3> PickWater(const Terrain& terrain, const Ray& ray) {
  const std::optional<Vector3> ground = PickGround(terrain, ray);
  if (!ground || ground->y >= Terrain::kSeaLevel ||
      ray.position.y <= Terrain::kSeaLevel) {
    return std::nullopt;
  }
  const float along = (Terrain::kSeaLevel - ray.position.y) / ray.direction.y;
  return Vector3Add(ray.position, Vector3Scale(ray.direction, along));
}

std::vector<Cube> GroundCubes(const protocol::World& world,
                              const ItemTable& items, const Terrain& terrain) {
  std::vector<Cube> cubes;
  for (const protocol::GroundItem& item : world.ground()) {
    const auto kind = items.by_id.find(item.stack().item());
    const bool tinted =
        kind != items.by_id.end() && kind->second.look().has_tint();
    cubes.push_back(
        {.position = {item.drawn_x(),
                      terrain.Height({.x = item.drawn_x(),
                                      .z = item.drawn_z(),
                                      .storey = item.storey()}) +
                          kGroundBox / 2.0f,
                      item.drawn_z()},
         .size = {kGroundBox, kGroundBox, kGroundBox},
         .color = tinted ? GetColor(kind->second.look().tint()) : kBrass});
  }
  return cubes;
}

std::optional<std::size_t> PickCube(const std::vector<Cube>& cubes,
                                    const Ray& ray, Vector3 you) {
  std::optional<std::size_t> picked;
  float nearest = std::numeric_limits<float>::infinity();
  for (std::size_t i = 0; i < cubes.size(); ++i) {
    const Vector3& at = cubes[i].position;
    if (std::hypot(at.x - you.x, at.z - you.z) > kTalkReach) {
      continue;
    }
    const RayCollision hit =
        GetRayCollisionBox(ray, {.min = Vector3Subtract(at, cubes[i].size),
                                 .max = Vector3Add(at, cubes[i].size)});
    if (hit.hit && hit.distance < nearest) {
      nearest = hit.distance;
      picked = i;
    }
  }
  return picked;
}

}  // namespace nanommo
