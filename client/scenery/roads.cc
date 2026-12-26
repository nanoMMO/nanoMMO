#include "client/scenery/roads.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/roads.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// In meters.
constexpr float kPost = 2.3f;
constexpr float kArm = 0.55f;
constexpr float kBeside = 0.7f;
constexpr float kDry = 0.5f;

constexpr Color kWood{96, 68, 44, 254};
constexpr Color kIron{52, 48, 50, 255};
constexpr uint32_t kGlass = 0xFFC46AFF;

bool ByABridge(const Terrain& terrain, Vector2 at) {
  constexpr float kRoom = 5.0f;
  return std::ranges::any_of(terrain.bridges(), [at](const Bridge& bridge) {
    return bridge.Away(at.x, at.y, 0.0f) < kRoom;
  });
}

}  // namespace

std::vector<RoadStep> RoadPath(const world::Road& road) {
  std::vector<RoadStep> path;
  for (const Place& at : CurveOf(road)) {
    path.push_back({.at = {at.x, at.z}});
  }
  for (std::size_t k = 0; k < path.size(); ++k) {
    const Vector2 from = path[k == 0 ? 0 : k - 1].at;
    const Vector2 to = path[std::min(k + 1, path.size() - 1)].at;
    if (Vector2Distance(from, to) > 0.0f) {
      path[k].way = Vector2Normalize(Vector2Subtract(to, from));
    }
  }
  return path;
}

std::vector<Lantern> RoadLanterns(const Terrain& terrain,
                                  const world::Land& own) {
  std::vector<Lantern> lanterns;
  for (const world::Road& road : own.roads()) {
    if (road.lanterns() <= 0.0f) {
      continue;
    }
    float gone = 0.5f * road.lanterns();
    float side = 1.0f;
    const std::vector<RoadStep> path = RoadPath(road);
    for (std::size_t k = 1; k < path.size(); ++k) {
      const RoadStep& step = path[k];
      gone += Vector2Distance(step.at, path[k - 1].at);
      if (gone < road.lanterns()) {
        continue;
      }
      const Vector2 out = Vector2Scale({-step.way.y, step.way.x}, side);
      const Vector2 at =
          Vector2Add(step.at, Vector2Scale(out, 0.5f * road.width() + kBeside));
      // The next step will do where this one has no room.
      if (!terrain.GroundFree(at.x, at.y) ||
          terrain.Height(at.x, at.y) < kDry || ByABridge(terrain, at)) {
        continue;
      }
      const float ground = terrain.Height(at.x, at.y);
      const Vector2 arm = Vector2Negate(out);
      const LocalPlace own_at = terrain.Local(at.x, at.y);
      lanterns.push_back({.foot = {at.x, ground, at.y},
                          .flame = {at.x + kArm * arm.x, ground + kPost - 0.42f,
                                    at.y + kArm * arm.y},
                          .arm = arm,
                          .seed = Hash(4409, static_cast<int32_t>(own_at.x),
                                       static_cast<int32_t>(own_at.z))});
      gone = 0.0f;
      side = -side;
    }
  }
  return lanterns;
}

BuiltParts BuildLantern(const Lantern& lantern) {
  BuiltParts parts;
  std::vector<Face>& faces = parts.solid;
  const Vector3& foot = lantern.foot;
  const uint32_t seed = lantern.seed;
  const Vector3 lean{0.12f * (Roll(seed, 0, 0) - 0.5f), 0.0f,
                     0.12f * (Roll(seed, 0, 1) - 0.5f)};
  const Vector3 head = Vector3Add(foot, {lean.x, kPost, lean.z});
  AddBar(faces, Vector3Add(foot, {0.0f, -0.3f, 0.0f}), head, 0.065f, kWood);
  const Vector3 reach{kArm * lantern.arm.x, 0.0f, kArm * lantern.arm.y};
  const Vector3 end = Vector3Add(head, Vector3Add(reach, {0.0f, -0.08f, 0.0f}));
  AddBar(faces, Vector3Add(head, Vector3Scale(reach, -0.25f)), end, 0.04f,
         kWood);
  AddBar(faces, Vector3Add(head, {0.0f, -0.5f, 0.0f}),
         Vector3Lerp(head, end, 0.6f), 0.03f, kWood);
  // Stones round its foot.
  for (int k = 0; k < 4; ++k) {
    const float turn = 1.6f * static_cast<float>(k) + Roll(seed, k, 2);
    AddKnob(faces,
            Vector3Add(foot,
                       {0.17f * std::cos(turn), 0.02f, 0.17f * std::sin(turn)}),
            0.1f + 0.06f * Roll(seed, k, 3),
            Stone({132, 124, 114, 255}, seed, k));
  }
  Hung lamp{.at = end, .along = {lantern.arm.x, 0.0f, lantern.arm.y}};
  const Frame frame{.origin = {end.x, lantern.flame.y, end.z}};
  AddBar(lamp.faces, end, frame.At(0.0f, 0.2f, 0.0f), 0.012f, kIron);
  AddCone(lamp.faces, frame, {0.0f, 0.12f, 0.0f}, 0.15f, 0.1f, 6, 0.0f, kIron,
          kIron);
  AddSolid(lamp.faces, Around(frame, {0.0f, -0.13f, 0.0f}, 0.075f, 6, 0.0f),
           Around(frame, {0.0f, 0.12f, 0.0f}, 0.1f, 6, 0.0f),
           ColorOf(kGlass, kLamplit), kIron);
  AddSolid(lamp.faces, Around(frame, {0.0f, -0.17f, 0.0f}, 0.1f, 6, 0.0f),
           Around(frame, {0.0f, -0.13f, 0.0f}, 0.1f, 6, 0.0f), kIron, kIron);
  parts.lamps.push_back(std::move(lamp));
  return parts;
}

}  // namespace nanommo
