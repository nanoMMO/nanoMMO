#include "client/scenery/roads.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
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

}  // namespace

std::vector<RoadStep> RoadPath(const world::Road& road) {
  std::vector<RoadStep> path;
  const int last = road.through_size() - 1;
  const auto place = [&](int i) {
    const world::Place& through = road.through(std::clamp(i, 0, last));
    return Vector2{through.x(), through.z()};
  };
  for (int i = 0; i < last; ++i) {
    const Vector2 a = place(i - 1);
    const Vector2 b = place(i);
    const Vector2 c = place(i + 1);
    const Vector2 d = place(i + 2);
    const int steps =
        std::max(1, static_cast<int>(std::ceil(Vector2Distance(b, c))));
    for (int k = i == 0 ? 0 : 1; k <= steps; ++k) {
      // Catmull and Rom's curve.
      const float t = static_cast<float>(k) / static_cast<float>(steps);
      const auto curve = [t](float p, float q, float r, float s) {
        return 0.5f * (2.0f * q + (r - p) * t +
                       (2.0f * p - 5.0f * q + 4.0f * r - s) * t * t +
                       (3.0f * q - p - 3.0f * r + s) * t * t * t);
      };
      path.push_back(
          {.at = {curve(a.x, b.x, c.x, d.x), curve(a.y, b.y, c.y, d.y)}});
    }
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
          terrain.Height(at.x, at.y) < kDry) {
        continue;
      }
      const float ground = terrain.Height(at.x, at.y);
      const Vector2 arm = Vector2Negate(out);
      lanterns.push_back({.foot = {at.x, ground, at.y},
                          .flame = {at.x + kArm * arm.x, ground + kPost - 0.42f,
                                    at.y + kArm * arm.y},
                          .arm = arm});
      gone = 0.0f;
      side = -side;
    }
  }
  return lanterns;
}

void AddLantern(std::vector<Face>& faces, const Lantern& lantern) {
  const Vector3& foot = lantern.foot;
  const uint32_t seed =
      Hash(4409, static_cast<int32_t>(foot.x), static_cast<int32_t>(foot.z));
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
  const Frame frame{.origin = {end.x, lantern.flame.y, end.z}};
  AddBar(faces, end, frame.At(0.0f, 0.2f, 0.0f), 0.012f, kIron);
  AddCone(faces, frame, {0.0f, 0.12f, 0.0f}, 0.15f, 0.1f, 6, 0.0f, kIron,
          kIron);
  AddSolid(faces, Around(frame, {0.0f, -0.13f, 0.0f}, 0.075f, 6, 0.0f),
           Around(frame, {0.0f, 0.12f, 0.0f}, 0.1f, 6, 0.0f),
           ColorOf(kGlass, kLamplit), kIron);
  AddSolid(faces, Around(frame, {0.0f, -0.17f, 0.0f}, 0.1f, 6, 0.0f),
           Around(frame, {0.0f, -0.13f, 0.0f}, 0.1f, 6, 0.0f), kIron, kIron);
}

}  // namespace nanommo
