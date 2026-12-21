#include "client/figures/solids.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

Vector3 Metres(const figures::Offset& offset, float metre) {
  return {offset.x() * metre, offset.y() * metre, offset.z() * metre};
}

}  // namespace

int BoneNamed(const Model& model, const char* name) {
  for (int i = 0; i < static_cast<int>(model.skeleton.boneCount); ++i) {
    if (std::string_view(name) == model.skeleton.bones[i].name) {
      return i;
    }
  }
  return -1;
}

std::vector<Solid> SolidsOf(const Model& model,
                            const std::vector<figures::Part>& parts,
                            float metre) {
  std::vector<Solid> solids;
  const Transform* rest = model.skeleton.bindPose;
  for (const figures::Part& part : parts) {
    const int bone = BoneNamed(model, part.bone().c_str());
    const int from =
        part.from().empty() ? bone : BoneNamed(model, part.from().c_str());
    const int to = BoneNamed(model, part.to().c_str());
    if (bone < 0 || from < 0) {
      continue;
    }
    Solid solid{.start = Vector3Add(rest[from].translation,
                                    Metres(part.from_offset(), metre)),
                .color = GetColor(part.color()),
                .bone = bone};
    if (part.shape() == figures::Part::SHAPE_BALL) {
      solid.ball = true;
      solid.end = solid.start;
      solid.size = Metres(part.size(), metre);
    } else if (part.shape() == figures::Part::SHAPE_LIMB && to >= 0) {
      solid.end =
          Vector3Add(rest[to].translation, Metres(part.to_offset(), metre));
      solid.size = {part.start_radius() * metre, part.end_radius() * metre,
                    0.0f};
      solid.flatten = part.flatten() > 0.0f ? part.flatten() : 1.0f;
    } else {
      continue;
    }
    solids.push_back(solid);
  }
  return solids;
}

std::pair<Vector3, Vector3> Across(Vector3 axis) {
  const Vector3 hint = std::fabs(axis.x) > 0.8f ? Vector3{0.0f, 0.0f, 1.0f}
                                                : Vector3{1.0f, 0.0f, 0.0f};
  const Vector3 u = Vector3Normalize(
      Vector3Subtract(hint, Vector3Scale(axis, Vector3DotProduct(hint, axis))));
  return {u, Vector3CrossProduct(axis, u)};
}

float Thickness(const Solid& solid) {
  const auto& [x, y, z] = solid.size;
  return solid.ball ? std::min({x, y, z})
                    : std::min(x, y) * std::min(solid.flatten, 1.0f);
}

float Distance(const Solid& solid, Vector3 p) {
  const Vector3& size = solid.size;
  if (solid.ball) {
    const Vector3 q = Vector3Divide(Vector3Subtract(p, solid.start), size);
    return (Vector3Length(q) - 1.0f) * std::min({size.x, size.y, size.z});
  }
  const Vector3 ab = Vector3Subtract(solid.end, solid.start);
  const float h =
      std::clamp(Vector3DotProduct(Vector3Subtract(p, solid.start), ab) /
                     Vector3DotProduct(ab, ab),
                 0.0f, 1.0f);
  const Vector3 off =
      Vector3Subtract(p, Vector3Add(solid.start, Vector3Scale(ab, h)));
  const std::pair<Vector3, Vector3> across = Across(Vector3Normalize(ab));
  const float u = Vector3DotProduct(off, across.first);
  const float v = Vector3DotProduct(off, across.second) / solid.flatten;
  const float w = Vector3DotProduct(off, Vector3Normalize(ab));
  return (std::sqrt(u * u + v * v + w * w) - Lerp(size.x, size.y, h)) *
         std::min(solid.flatten, 1.0f);
}

}  // namespace nanommo
