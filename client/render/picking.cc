#include "client/render/picking.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

#include <raymath.h>

#include "client/render/steps.h"
#include "common/content/npcs.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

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
    const float half =
        figure.barrier ? figure.girth : kHalfWidth * height / kHeight;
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

bool Answers(const Figure& figure) {
  return figure.npc &&
         (figure.talks || figure.animal || !figure.teaches.empty() ||
          !figure.sells.empty() || !figure.quests.empty() ||
          !figure.meets.empty() || figure.faction != 0);
}

const Figure* NpcIn(const std::vector<Figure>& figures, uint32_t id) {
  const auto npc = std::ranges::find_if(
      figures, [id](const Figure& f) { return f.npc && f.id == id; });
  return npc != figures.end() ? &*npc : nullptr;
}

const Figure* PickNpc(const std::vector<Figure>& figures, const Ray& ray,
                      Vector3 you, float reach) {
  return Pick(figures, ray, [you, reach](const Figure& figure) {
    return Answers(figure) && std::hypot(figure.position.x - you.x,
                                         figure.position.z - you.z) <= reach;
  });
}

const Figure* NearestNpc(const std::vector<Figure>& figures, const Figure& you,
                         float reach) {
  const Figure* nearest = nullptr;
  for (const Figure& figure : figures) {
    const float away = std::hypot(figure.position.x - you.position.x,
                                  figure.position.z - you.position.z);
    if (away <= reach && figure.storey == you.storey && Answers(figure)) {
      nearest = &figure;
      reach = away;
    }
  }
  return nearest;
}

const Figure* PickPlayer(const std::vector<Figure>& figures, const Ray& ray,
                         Vector3 you) {
  constexpr float kFar = 30.0f;
  return Pick(figures, ray, [you](const Figure& figure) {
    return !figure.you && !figure.monster && !figure.npc &&
           !figure.name.empty() &&
           std::hypot(figure.position.x - you.x, figure.position.z - you.z) <=
               kFar;
  });
}

bool Ours(const Figure& figure, uint32_t rival_of) {
  return figure.monster && rival_of != 0 && figure.faction == rival_of;
}

bool Enemy(const Figure& figure, const Hostility& hostility) {
  if (figure.monster || figure.npc || figure.you) {
    return false;
  }
  return Picked(figure, 0, hostility.opponent) ||
         (!hostility.guild.empty() && figure.guild == hostility.guild) ||
         (hostility.rival_of != 0 && figure.faction != 0 &&
          figure.faction != hostility.rival_of);
}

bool Attackable(const Figure& figure, const Hostility& hostility) {
  return ((figure.monster && !Ours(figure, hostility.rival_of)) ||
          Enemy(figure, hostility)) &&
         !figure.enclosed && !figure.peaceful &&
         figure.to != protocol::MOTION_DEAD;
}

const Figure* NearestFoe(std::span<const Figure> figures, const Figure& you,
                         const Hostility& hostility, float reach) {
  const Figure* nearest = nullptr;
  for (const Figure& figure : figures) {
    const float away = std::hypot(figure.position.x - you.position.x,
                                  figure.position.z - you.position.z) -
                       figure.girth;
    if (away <= reach && figure.storey == you.storey &&
        Attackable(figure, hostility)) {
      nearest = &figure;
      reach = away;
    }
  }
  return nearest;
}

bool InSight(const Figure& figure, Vector3 you) {
  constexpr float kFar = 50.0f;
  return std::hypot(figure.position.x - you.x, figure.position.z - you.z) <=
         kFar;
}

const Figure* PickMonster(const std::vector<Figure>& figures, const Ray& ray,
                          Vector3 you, const Hostility& hostility) {
  return Pick(figures, ray, [you, &hostility](const Figure& figure) {
    return Attackable(figure, hostility) && InSight(figure, you);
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

// First floor above the ground that the ray crosses downward.
std::optional<Vector3> PickFloor(const WorldGround& ground, const Ray& ray) {
  if (ray.direction.y >= 0.0f) {
    return std::nullopt;
  }
  constexpr float kFine = 0.1f;
  constexpr float kFar = 60.0f;
  float before = ray.position.y;
  for (const float along : Steps(kFine, kFar, kFine)) {
    const Vector3 at =
        Vector3Add(ray.position, Vector3Scale(ray.direction, along));
    const Terrain& terrain = ground.At(at.x, at.z);
    const Storeys* storeys = terrain.storeys();
    if (storeys != nullptr && storeys->Has(at.x, at.z)) {
      // Cancels the step tolerance of Under().
      const Storeys::Footing under = storeys->Under(
          before - Storeys::kStep, at.x, at.z, terrain.Height(at.x, at.z));
      if (under.height >= at.y && under.height <= before) {
        return Vector3{at.x, under.height, at.z};
      }
    }
    before = at.y;
  }
  return std::nullopt;
}

std::optional<Vector3> PickGround(const WorldGround& ground, const Ray& ray) {
  const auto below = [&ground, &ray](float along) {
    const Vector3 at =
        Vector3Add(ray.position, Vector3Scale(ray.direction, along));
    return at.y < ground.At(at.x, at.z).Height(at.x, at.z);
  };
  if (const std::optional<Vector3> floor = PickFloor(ground, ray)) {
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

std::optional<Vector3> PickWater(const WorldGround& ground, const Ray& ray) {
  const std::optional<Vector3> bed = PickGround(ground, ray);
  if (!bed || bed->y >= Terrain::kSeaLevel ||
      ray.position.y <= Terrain::kSeaLevel) {
    return std::nullopt;
  }
  const float along = (Terrain::kSeaLevel - ray.position.y) / ray.direction.y;
  return Vector3Add(ray.position, Vector3Scale(ray.direction, along));
}

}  // namespace nanommo
