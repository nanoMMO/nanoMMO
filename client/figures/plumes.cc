#include "client/figures/plumes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/sheets.h"
#include "client/figures/solids.h"

namespace nanommo {

namespace {

// Half the width of a feather as a share of its widest, by the share of its
// length. The leading vane is the one toward the next feather.
struct Station {
  float along = 0.0f;
  float leading = 0.0f;
  float trailing = 0.0f;
};

constexpr std::array<Station, 7> kLong = {{{0.0f, 0.3f, 0.3f},
                                           {0.16f, 0.72f, 0.8f},
                                           {0.42f, 0.92f, 1.0f},
                                           {0.7f, 0.88f, 1.0f},
                                           {0.87f, 0.66f, 0.8f},
                                           {0.955f, 0.36f, 0.48f},
                                           {1.0f, 0.0f, 0.0f}}};
constexpr std::array<Station, 5> kShort = {{{0.0f, 0.6f, 0.6f},
                                            {0.4f, 0.96f, 1.0f},
                                            {0.74f, 0.9f, 0.96f},
                                            {0.92f, 0.52f, 0.58f},
                                            {1.0f, 0.0f, 0.0f}}};

// The share of its length over which a feather goes from the shade to its
// color.
constexpr float kShaded = 0.5f;

// Of the edges below the shaft, as a share of the width.
constexpr float kArched = 0.16f;

struct Root {
  Vector3 at{};
  Vector3 tip{};
  Vector3 bend{};
  float width = 0.0f;
  int bone = 0;
};

Vector3 VectorOf(const figures::Offset& offset) {
  return {offset.x(), offset.y(), offset.z()};
}

template <typename T>
T Curve(const std::vector<Root>& roots, T Root::*field, std::size_t from,
        float t) {
  const auto at = [&](std::size_t i) {
    return roots[std::min(i, roots.size() - 1)].*field;
  };
  const T a = from > 0 ? at(from - 1) : at(0);
  const T b = at(from);
  const T c = at(from + 1);
  const T d = at(from + 2);
  const float t2 = t * t;
  const float t3 = t2 * t;
  return a * (-0.5f * t3 + t2 - 0.5f * t) + b * (1.5f * t3 - 2.5f * t2 + 1.0f) +
         c * (-1.5f * t3 + 2.0f * t2 + 0.5f * t) + d * (0.5f * t3 - 0.5f * t2);
}

class Plumer {
 public:
  Plumer(const figures::Plumes& plumes, Color color, float metre)
      : plumes_(plumes),
        color_(color),
        shade_(Sheer(plumes.shade())),
        edge_(Sheer(plumes.edge())),
        line_(plumes.line() * metre) {
    color_.a = shade_.a;
  }

  void Add(const std::vector<Root>& roots, float place) {
    const auto from = std::min(static_cast<std::size_t>(place),
                               std::max<std::size_t>(roots.size(), 2) - 2);
    const float t = place - static_cast<float>(from);
    const Root& first = roots[from];
    const Root& second = roots[std::min(from + 1, roots.size() - 1)];
    bones_ = {static_cast<unsigned char>(first.bone),
              static_cast<unsigned char>(second.bone)};
    weights_ = {1.0f - t, t};
    root_ = Curve(roots, &Root::at, from, t);
    tip_ = Curve(roots, &Root::tip, from, t);
    bend_ = Curve(roots, &Root::bend, from, t);
    width_ = Curve(roots, &Root::width, from, t);
    const Vector3 axis = Vector3Normalize(tip_);
    side_ = Vector3Normalize(Vector3CrossProduct(VectorOf(plumes_.up()), axis));
    if (Vector3DotProduct(side_, second.at - first.at) < 0.0f) {
      side_ = Vector3Negate(side_);
    }
    // The leading edge lies over the feather that is next.
    up_ = Vector3Normalize(Vector3CrossProduct(axis, side_));
    if (Vector3DotProduct(up_, VectorOf(plumes_.up())) < 0.0f) {
      up_ = Vector3Negate(up_);
    }
    const float tilt = plumes_.tilt() * DEG2RAD;
    const Vector3 flat = side_;
    side_ = flat * std::cos(tilt) + up_ * std::sin(tilt);
    up_ = up_ * std::cos(tilt) - flat * std::sin(tilt);
    if (plumes_.cover()) {
      Vanes(kShort, 1.0f);
      return;
    }
    Vanes(kLong, 1.0f);
    Vanes(kLong, -1.0f);
  }

  std::vector<SkinCorner> Take() { return std::move(corners_); }

 private:
  struct Point {
    Vector3 at{};
    Vector3 normal{};
    Color color{};
  };

  Color Sheer(unsigned int color) const {
    Color dye = GetColor(color);
    dye.a = static_cast<unsigned char>(
        std::lround(Lerp(kLeastSheer, kMostSheer, plumes_.sheer())));
    return dye;
  }

  // `across` is from -1 for the trailing edge to 1 for the leading one, less
  // `in` meters.
  Point At(const Station& station, float across, float in, float face) const {
    const float half =
        width_ * (across < 0.0f ? station.trailing : station.leading);
    const float out = across * half - std::copysign(std::min(in, half), across);
    const float along = station.along;
    const float dyed = std::clamp(along / kShaded, 0.0f, 1.0f);
    return {.at = root_ + tip_ * along + bend_ * (along * along) + side_ * out -
                  up_ * (kArched * std::abs(out)),
            .normal = Vector3Normalize(up_ + side_ * (0.45f * across)) * face,
            .color = ColorLerp(shade_, color_, dyed * dyed * (3 - 2 * dyed))};
  }

  void Triangle(const Point& a, const Point& b, const Point& c) {
    const Vector3 face = Vector3CrossProduct(b.at - a.at, c.at - a.at);
    if (Vector3LengthSqr(face) < 1e-14f) {
      return;
    }
    const bool turned = Vector3DotProduct(face, a.normal) < 0.0f;
    for (const Point* point : {&a, turned ? &c : &b, turned ? &b : &c}) {
      corners_.push_back({.at = point->at,
                          .normal = point->normal,
                          .color = point->color,
                          .bones = {bones_[0], bones_[1]},
                          .weights = {weights_[0], weights_[1]}});
    }
  }

  void Quad(const Point& a, const Point& b, const Point& c, const Point& d) {
    Triangle(a, b, c);
    Triangle(a, c, d);
  }

  // The line is on the edge that shows, the leading one from above and the
  // trailing one from below.
  void Vanes(std::span<const Station> stations, float face) {
    for (std::size_t i = 1; i < stations.size(); ++i) {
      const Station& a = stations[i - 1];
      const Station& b = stations[i];
      Quad(At(a, -face, 0.0f, face), At(b, -face, 0.0f, face),
           At(b, 0.0f, 0.0f, face), At(a, 0.0f, 0.0f, face));
      Quad(At(a, 0.0f, 0.0f, face), At(b, 0.0f, 0.0f, face),
           At(b, face, line_, face), At(a, face, line_, face));
      if (line_ > 0.0f) {
        std::array<Point, 4> line = {
            At(a, face, line_, face), At(b, face, line_, face),
            At(b, face, 0.0f, face), At(a, face, 0.0f, face)};
        for (Point& point : line) {
          point.color = edge_;
        }
        Quad(line[0], line[1], line[2], line[3]);
      }
    }
  }

  const figures::Plumes& plumes_;
  Color color_;
  Color shade_;
  Color edge_;
  float line_;
  std::array<unsigned char, 2> bones_{};
  std::array<float, 2> weights_{};
  Vector3 root_{};
  Vector3 tip_{};
  Vector3 bend_{};
  Vector3 side_{};
  Vector3 up_{};
  float width_ = 0.0f;
  std::vector<SkinCorner> corners_;
};

}  // namespace

std::vector<SkinCorner> Feathered(const Model& model, const figures::Part& part,
                                  float metre) {
  const figures::Plumes& plumes = part.plumes();
  std::vector<Root> roots;
  for (const figures::Plumes::Root& root : plumes.roots()) {
    const std::string& name = root.bone().empty() ? part.bone() : root.bone();
    const int bone = BoneNamed(model, name.c_str());
    if (bone < 0) {
      return {};
    }
    roots.push_back({.at = model.skeleton.bindPose[bone].translation +
                           VectorOf(root.at()) * metre,
                     .tip = VectorOf(root.tip()) * metre,
                     .bend = VectorOf(root.bend()) * metre,
                     .width = root.width() * metre / 2.0f,
                     .bone = bone});
  }
  if (roots.size() < 2) {
    return {};
  }
  Plumer plumer(plumes, GetColor(part.color()), metre);
  const auto last = static_cast<float>(roots.size() - 1);
  const auto count = static_cast<int>(plumes.count());
  for (int i = 0; i < count; ++i) {
    plumer.Add(roots, count > 1 ? last * static_cast<float>(i) /
                                      static_cast<float>(count - 1)
                                : 0.5f * last);
  }
  return plumer.Take();
}

}  // namespace nanommo
