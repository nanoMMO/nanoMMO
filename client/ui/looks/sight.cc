#include "client/ui/looks/sight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <unordered_map>

#include <raylib.h>
#include <raymath.h>

#include "client/render/steps.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

// Meters.
constexpr float kFarthest = 60.0f;
constexpr float kStep = 0.8f;
constexpr float kTrunk = 5.0f;
constexpr float kCrownUp = 4.4f;
constexpr float kCrown = 1.3f;

// Frames between two tests of a head, and until an unused one is dropped.
constexpr int kLooks = 8;
constexpr int kForgotten = 120;

// Meters. 0 for what leaves most of the view free, which are stalls and posts,
// and round ones lower than a tower, such as a well, a fountain or a rock.
float HeightOf(const Footprint& building) {
  constexpr float kTower = 6.0f;
  if (building.round) {
    return building.half_x > 1.4f && building.top > kTower ? building.top
                                                           : 0.0f;
  }
  const float narrow = std::min(building.half_x, building.half_z);
  return narrow > 1.6f ? 2.6f + 0.8f * narrow : 0.0f;
}

}  // namespace

Sight::Sight(const Terrain& land, Vector3 eye,
             const std::optional<Parting>& parting, int inside)
    : land_(&land), eye_(eye), parting_(parting), inside_(inside) {
  for (const Tree& tree : land.trees()) {
    if (std::hypot(tree.x - eye.x, tree.z - eye.z) < kFarthest) {
      trees_.push_back(tree);
    }
  }
}

bool Sight::Hides(Vector3 head) const {
  return BehindTheGround(head) || BehindABuilding(head) || BehindATree(head);
}

bool Sight::Parted(Vector3 at, Parting::Of what) const {
  return parting_ && parting_->Left(at, what) < 0.5f;
}

bool Sight::BehindTheGround(Vector3 head) const {
  const float away = Vector3Distance(eye_, head);
  for (const float along : Steps(kStep, away - 1.0f, kStep)) {
    const Vector3 at = Vector3Lerp(eye_, head, along / away);
    const float ground = land_->Height(at.x, at.z);
    if (at.y < ground) {
      return true;
    }
    if (at.y < ground + land_->wall_height() && land_->InTheWall(at.x, at.z)) {
      return true;
    }
  }
  return false;
}

bool Sight::BehindABuilding(Vector3 head) const {
  const Vector3 way = Vector3Subtract(head, eye_);
  for (const Footprint& building : land_->footprints()) {
    const float tall = HeightOf(building);
    if (tall <= 0.0f ||
        (inside_ >= 0 && land_->rooms()[inside_].Has(building.x, building.z))) {
      continue;
    }
    const float reach =
        std::hypot(building.half_x, building.round ? 0.0f : building.half_z);
    const float flat = way.x * way.x + way.z * way.z;
    const float nearest = std::clamp(
        ((building.x - eye_.x) * way.x + (building.z - eye_.z) * way.z) /
            std::max(flat, 0.01f),
        0.0f, 1.0f);
    if (std::hypot(eye_.x + way.x * nearest - building.x,
                   eye_.z + way.z * nearest - building.z) > reach) {
      continue;
    }
    const float top = land_->Height(building.x, building.z) + tall;
    const float c = std::cos(building.yaw);
    const float s = std::sin(building.yaw);
    const float length = std::sqrt(flat);
    for (const float along : Steps(0.0f, length, kStep * 0.5f)) {
      const Vector3 at = Vector3Lerp(eye_, head, along / length);
      if (at.y > top) {
        continue;
      }
      const float dx = at.x - building.x;
      const float dz = at.z - building.z;
      const bool inside = building.round
                              ? std::hypot(dx, dz) < building.half_x
                              : std::abs(dx * c + dz * s) < building.half_x &&
                                    std::abs(dx * s - dz * c) < building.half_z;
      if (inside && !Parted(at, Parting::Of::kBuilt)) {
        return true;
      }
    }
  }
  return false;
}

bool Sight::BehindATree(Vector3 head) const {
  const Vector3 way = Vector3Subtract(head, eye_);
  const float flat = std::max(way.x * way.x + way.z * way.z, 0.01f);
  for (const Tree& tree : trees_) {
    const float nearest =
        ((tree.x - eye_.x) * way.x + (tree.z - eye_.z) * way.z) / flat;
    if (nearest <= 0.0f || nearest >= 1.0f) {
      continue;
    }
    const Vector3 at = Vector3Lerp(eye_, head, nearest);
    const float aside = std::hypot(at.x - tree.x, at.z - tree.z);
    if (aside > kCrown * tree.scale + Terrain::TrunkReach(tree)) {
      continue;
    }
    const float up = at.y - land_->Height(tree.x, tree.z);
    if (aside < Terrain::TrunkReach(tree) * 0.7f && up < kTrunk * tree.scale &&
        !Parted(at, Parting::Of::kWood)) {
      return true;
    }
    if (std::hypot(aside, up - kCrownUp * tree.scale) < kCrown * tree.scale &&
        !Parted(at, Parting::Of::kLeaves)) {
      return true;
    }
  }
  return false;
}

float Seen::Of(const Sight& sight, uint64_t who, Vector3 head, int frame,
               float seconds) {
  const auto [found, fresh] = heads_.try_emplace(who);
  Head& one = found->second;
  if (fresh || frame - one.looked >= kLooks) {
    one.hidden = sight.Hides(head);
    // Staggered, for a crowd that appears in one frame.
    one.looked = fresh ? frame - static_cast<int>(who % kLooks) : frame;
    if (fresh) {
      one.shown = one.hidden ? 0.0f : 1.0f;
    }
  }
  one.asked = frame;
  constexpr float kFade = 6.0f;
  one.shown = std::clamp(one.shown + (one.hidden ? -kFade : kFade) * seconds,
                         0.0f, 1.0f);
  return one.shown;
}

void Seen::Forget(int frame) {
  std::erase_if(heads_, [frame](const auto& head) {
    return frame - head.second.asked > kForgotten;
  });
}

}  // namespace nanommo::looks
