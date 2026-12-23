#include "client/figures/sheets.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"

namespace nanommo {

namespace {

// The part of a convex outline with at least `least` along `way`, or at most
// that much for a `sign` of -1.
std::vector<Vector3> Cut(const std::vector<Vector3>& outline, Vector3 from,
                         Vector3 way, float least, float sign) {
  std::vector<Vector3> kept;
  const auto past = [&](Vector3 at) {
    return sign * (Vector3DotProduct(at - from, way) - least);
  };
  for (std::size_t i = 0; i < outline.size(); ++i) {
    const Vector3 a = outline[i];
    const Vector3 b = outline[(i + 1) % outline.size()];
    const float before = past(a);
    const float after = past(b);
    if (before >= 0.0f) {
      kept.push_back(a);
    }
    if ((before >= 0.0f) != (after >= 0.0f)) {
      kept.push_back(Vector3Lerp(a, b, before / (before - after)));
    }
  }
  return kept;
}

class Folder {
 public:
  Folder(int bone, Color back) : bone_(bone), back_(back) {}

  void Add(const std::vector<Vector3>& outline, Vector3 normal, Color front) {
    for (std::size_t i = 2; i < outline.size(); ++i) {
      Side(outline[0], outline[i - 1], outline[i], normal, front);
    }
  }

  void AddBack(const std::vector<Vector3>& outline, Vector3 normal) {
    for (std::size_t i = 2; i < outline.size(); ++i) {
      Side(outline[0], outline[i], outline[i - 1], normal * -1.0f, back_);
    }
  }

  std::vector<SkinCorner> Take() { return std::move(corners_); }

 private:
  void Side(Vector3 a, Vector3 b, Vector3 c, Vector3 normal, Color color) {
    for (const Vector3 at : {a, b, c}) {
      corners_.push_back({.at = at,
                          .normal = normal,
                          .color = color,
                          .bones = {static_cast<unsigned char>(bone_)},
                          .weights = {1.0f}});
    }
  }

  int bone_;
  Color back_;
  std::vector<SkinCorner> corners_;
};

}  // namespace

std::vector<SkinCorner> Folded(const Model& model, const figures::Part& part,
                               float metre) {
  const int bone = BoneNamed(model, part.bone().c_str());
  if (bone < 0) {
    return {};
  }
  const figures::Sheet& sheet = part.sheet();
  const auto dyed = [&sheet](unsigned int color) {
    Color dye = GetColor(color);
    if (sheet.sheer() > 0.0f) {
      dye.a = static_cast<unsigned char>(
          std::lround(Lerp(kLeastSheer, kMostSheer, sheet.sheer())));
    }
    return dye;
  };
  const Color front = dyed(part.color());
  const Color ink = dyed(sheet.ink());
  const float spacing = sheet.spacing() * metre;
  const float half = sheet.line() * metre / 2.0f;
  Folder folder(bone, sheet.back() != 0 ? dyed(sheet.back()) : front);
  const Vector3 joint = model.skeleton.bindPose[bone].translation;
  for (const figures::Facet& facet : sheet.facets()) {
    std::vector<Vector3> outline;
    for (const figures::Offset& corner : facet.corners()) {
      const Vector3 at = {corner.x(), corner.y(), corner.z()};
      outline.push_back(joint + at * metre);
    }
    const Vector3 edge = Vector3Normalize(outline[1] - outline[0]);
    const Vector3 normal =
        Vector3Normalize(Vector3CrossProduct(edge, outline[2] - outline[0]));
    folder.AddBack(outline, normal);
    if (sheet.ink() == 0) {
      folder.Add(outline, normal, front);
      continue;
    }
    // Measured from the joint for lines that go on over a crease.
    const Vector3 along = {sheet.along().x(), sheet.along().y(),
                           sheet.along().z()};
    const Vector3 from = sheet.has_along() ? joint : outline[0];
    const Vector3 across = Vector3Normalize(
        Vector3CrossProduct(normal, sheet.has_along() ? along : edge));
    float drawn = std::numeric_limits<float>::max();
    float widest = std::numeric_limits<float>::lowest();
    for (const Vector3 corner : outline) {
      const float at = Vector3DotProduct(corner - from, across);
      drawn = std::min(drawn, at);
      widest = std::max(widest, at);
    }
    const auto band = [&](float to, Color color) {
      folder.Add(
          Cut(Cut(outline, from, across, drawn, 1.0f), from, across, to, -1.0f),
          normal, color);
      drawn = to;
    };
    for (float line = (std::ceil(drawn / spacing) + 0.5f) * spacing;
         line + half < widest; line += spacing) {
      band(line - half, front);
      band(line + half, ink);
    }
    band(widest, front);
  }
  return folder.Take();
}

}  // namespace nanommo
