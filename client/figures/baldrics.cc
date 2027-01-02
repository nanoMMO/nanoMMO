#include "client/figures/baldrics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/skin.h"
#include "client/figures/slings.h"
#include "client/figures/straps.h"

namespace nanommo {

namespace {

constexpr Color kLeather = {0x4A, 0x32, 0x22, 0xFF};
constexpr Color kBrass = {0x9A, 0x84, 0x58, 0xFF};

// In meters. A strap is as wide as it is on the body, and as thick on both.
constexpr float kWide = 0.046f;
constexpr float kThick = 0.006f;
constexpr float kOff = 0.003f;
constexpr float kStep = 0.05f;

float Cross(Vector2 a, Vector2 b) { return a.x * b.y - a.y * b.x; }

// The convex outline of the points, counterclockwise, by Andrew's monotone
// chain. Empty if the origin isn't within.
std::vector<Vector2> OutlineOf(std::vector<Vector2> points) {
  if (points.size() < 3) {
    return {};
  }
  std::ranges::sort(points, [](Vector2 a, Vector2 b) {
    return a.x < b.x || (a.x == b.x && a.y < b.y);
  });
  std::vector<Vector2> outline;
  const auto add_half = [&] {
    const std::size_t first = outline.size();
    for (const Vector2& point : points) {
      while (outline.size() >= first + 2 &&
             Cross(outline.back() - outline[outline.size() - 2],
                   point - outline.back()) <= 0.0f) {
        outline.pop_back();
      }
      outline.push_back(point);
    }
    outline.pop_back();
  };
  add_half();
  std::ranges::reverse(points);
  add_half();
  for (std::size_t i = 0; i < outline.size(); ++i) {
    if (Cross(outline[i], outline[(i + 1) % outline.size()]) <= 0.0f) {
      return {};
    }
  }
  return outline;
}

// From the origin to the outline around it.
float ReachOf(std::span<const Vector2> outline, Vector2 way) {
  for (std::size_t i = 0; i < outline.size(); ++i) {
    const Vector2 a = outline[i];
    const Vector2 edge = outline[(i + 1) % outline.size()] - a;
    const float turned = Cross(way, edge);
    if (turned <= 0.0f) {
      continue;
    }
    const float share = Cross(a, way) / turned;
    if (share >= -1e-4f && share <= 1.0f + 1e-4f) {
      return std::max(Cross(a, edge) / turned, 0.0f);
    }
  }
  return 0.0f;
}

// A plane through what a strap goes round, with the two axes of the plane.
class StrapPlane {
 public:
  explicit StrapPlane(const TautLoop& loop)
      : middle_(loop.middle), across_(loop.across) {
    const Vector3 ahead = std::abs(across_.z) < 0.9f
                              ? Vector3{0.0f, 0.0f, 1.0f}
                              : Vector3{0.0f, 1.0f, 0.0f};
    u_ = Vector3Normalize(ahead - across_ * Vector3DotProduct(ahead, across_));
    v_ = Vector3CrossProduct(across_, u_);
  }

  Vector3 WayOf(Vector2 at) const { return u_ * at.x + v_ * at.y; }
  Vector3 At(Vector2 at, float up) const {
    return middle_ + WayOf(at) + across_ * up;
  }

  struct Crossed {
    Vector2 at;
    // The corner of the triangle that is nearer.
    const SkinSpot* by;
  };

  // Where the edges of the triangles pass `up` above the plane.
  std::vector<Crossed> Cut(std::span<const SkinSpot> triangles,
                           float up) const {
    std::vector<Crossed> crossed;
    for (std::size_t i = 0; i < triangles.size(); ++i) {
      const SkinSpot& a = triangles[i];
      const SkinSpot& b = triangles[i % 3 == 2 ? i - 2 : i + 1];
      const float from = Height(a.at) - up;
      const float to = Height(b.at) - up;
      if ((from < 0.0f) == (to < 0.0f)) {
        continue;
      }
      const float share = from / (from - to);
      const Vector3 at = Vector3Lerp(a.at, b.at, share) - middle_;
      crossed.push_back(
          {.at = {Vector3DotProduct(at, u_), Vector3DotProduct(at, v_)},
           .by = share < 0.5f ? &a : &b});
    }
    return crossed;
  }

 private:
  float Height(Vector3 at) const {
    return Vector3DotProduct(at - middle_, across_);
  }

  Vector3 middle_;
  Vector3 across_;
  Vector3 u_;
  Vector3 v_;
};

std::vector<Vector2> OutlineOf(
    const std::vector<StrapPlane::Crossed>& crossed) {
  std::vector<Vector2> points;
  points.reserve(crossed.size());
  for (const StrapPlane::Crossed& point : crossed) {
    points.push_back(point.at);
  }
  return OutlineOf(std::move(points));
}

// The outline's corners, less those close to the one before, and places between
// those that are more than `step` apart.
std::vector<Vector2> Stepped(std::span<const Vector2> outline, float step) {
  constexpr float kClose = 0.25f;
  std::vector<Vector2> corners;
  for (const Vector2& corner : outline) {
    if (corners.empty() ||
        (Vector2Distance(corner, corners.back()) > kClose * step &&
         Vector2Distance(corner, corners.front()) > kClose * step)) {
      corners.push_back(corner);
    }
  }
  std::vector<Vector2> steps;
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const Vector2 to = corners[(i + 1) % corners.size()];
    const int parts = std::max(
        static_cast<int>(std::ceil(Vector2Distance(corners[i], to) / step)), 1);
    for (int part = 0; part < parts; ++part) {
      steps.push_back(
          Vector2Lerp(corners[i], to,
                      static_cast<float>(part) / static_cast<float>(parts)));
    }
  }
  return steps;
}

// Each place gets the mean of the bones of those around it, which keeps the
// strap from kinking where the body goes from one bone to the next.
void EaseBones(std::vector<StrapPlace>& places) {
  constexpr int kAround = 3;
  const std::vector<StrapPlace> was = places;
  const int count = static_cast<int>(places.size());
  for (int i = 0; i < count; ++i) {
    std::map<unsigned char, float> pulls;
    for (int k = i - kAround; k <= i + kAround; ++k) {
      const SkinSpot& spot = was[(k + kAround * count) % count].spot;
      for (std::size_t b = 0; b < spot.bones.size(); ++b) {
        pulls[spot.bones[b]] += spot.weights[b];
      }
    }
    std::vector<std::pair<float, unsigned char>> most;
    most.reserve(pulls.size());
    for (const auto& [bone, pull] : pulls) {
      most.emplace_back(pull, bone);
    }
    std::ranges::sort(most, std::greater());
    most.resize(4);
    float sum = 0.0f;
    for (const auto& [pull, bone] : most) {
      sum += pull;
    }
    for (std::size_t b = 0; b < most.size(); ++b) {
      places[i].spot.bones[b] = most[b].second;
      places[i].spot.weights[b] = sum > 0.0f ? most[b].first / sum : 0.0f;
    }
  }
}

}  // namespace

std::vector<StrapPlace> TautRound(std::span<const SkinSpot> triangles,
                                  const TautLoop& loop) {
  const StrapPlane plane(loop);
  const auto crossed = plane.Cut(triangles, 0.0f);
  const std::vector<Vector2> middle = OutlineOf(crossed);
  const std::array<std::vector<Vector2>, 2> edges = {
      OutlineOf(plane.Cut(triangles, 0.5f * loop.width)),
      OutlineOf(plane.Cut(triangles, -0.5f * loop.width))};
  std::vector<StrapPlace> places;
  for (const Vector2& at : Stepped(middle, loop.step)) {
    const Vector2 way = Vector2Normalize(at);
    const float reach = ReachOf(middle, way);
    // An edge that misses keeps the reach of the middle.
    std::array<Vector3, 2> beside{};
    for (std::size_t edge = 0; edge < beside.size(); ++edge) {
      const float there = ReachOf(edges[edge], way);
      beside[edge] = plane.At(way * ((there > 0.0f ? there : reach) + loop.off),
                              (edge == 0 ? 0.5f : -0.5f) * loop.width);
    }
    const Vector3 out = plane.WayOf(way);
    Vector3 on = Vector3Lerp(beside[0], beside[1], 0.5f);
    on = on +
         out * std::max(Vector3DotProduct(
                            plane.At(way * (reach + loop.off), 0.0f) - on, out),
                        0.0f);
    const SkinSpot* closest =
        std::ranges::min_element(crossed, {}, [&](auto& by) {
          return Vector2DistanceSqr(by.at, at);
        })->by;
    places.push_back(
        {.spot = {.at = on,
                  .out = out,
                  .bones = closest->bones,
                  .weights = closest->weights},
         .side = Vector3Normalize(Vector3Subtract(beside[0], beside[1]))});
  }
  const std::size_t count = places.size();
  for (std::size_t i = 0; i < count; ++i) {
    StrapPlace& place = places[i];
    place.along = Vector3Normalize(places[(i + 1) % count].spot.at -
                                   places[(i + count - 1) % count].spot.at);
    place.normal =
        Vector3Normalize(Vector3CrossProduct(place.along, place.side));
    if (Vector3DotProduct(place.normal, place.spot.out) < 0.0f) {
      place.normal = Vector3Negate(place.normal);
    }
  }
  EaseBones(places);
  return places;
}

std::vector<SkinSpot> SpotsOf(const Mesh& mesh, const std::set<int>& without) {
  std::vector<SkinSpot> spots;
  const auto* at = reinterpret_cast<const Vector3*>(mesh.vertices);
  for (int i = 0; i < 3 * mesh.triangleCount; ++i) {
    const int corner = mesh.indices != nullptr ? mesh.indices[i] : i;
    SkinSpot spot{.at = at[corner]};
    if (mesh.boneIndices != nullptr) {
      std::copy_n(&mesh.boneIndices[4 * corner], 4, spot.bones.begin());
      std::copy_n(&mesh.boneWeights[4 * corner], 4, spot.weights.begin());
    }
    spots.push_back(spot);
    if (i % 3 == 2 &&
        std::ranges::any_of(std::span(spots).last(3), [&](const SkinSpot& own) {
          return own.weights[0] > 0.0f && without.contains(own.bones[0]);
        })) {
      spots.resize(spots.size() - 3);
    }
  }
  return spots;
}

std::vector<SkinCorner> BaldricRound(std::span<const SkinSpot> torso,
                                     float side, int layer) {
  // On the rig as it stands, where the strap goes over a shoulder and past the
  // hip under the other arm.
  const Vector3 shoulder = {side * 0.115f, 1.59f, 0.0f};
  const Vector3 hip = {side * -0.16f, 1.08f, 0.0f};
  const Vector3 down = Vector3Normalize(Vector3Subtract(hip, shoulder));
  const std::vector<StrapPlace> places =
      TautRound(torso, {.middle = Vector3Lerp(shoulder, hip, 0.5f),
                        .across = Vector3CrossProduct(down, {0.0f, 0.0f, 1.0f}),
                        .width = kWide,
                        .off = kOff + static_cast<float>(layer) * kThick,
                        .step = kStep});
  std::vector<SkinCorner> corners;
  if (places.empty()) {
    return corners;
  }
  LayStrap(places, kWide, kThick, kLeather, figures::LEATHER, corners, true);
  // On the chest, below the collarbone.
  constexpr float kBuckleAt = 1.42f;
  const auto buckled =
      std::ranges::min_element(places, {}, [&](const StrapPlace& place) {
        return std::abs(place.spot.at.y - kBuckleAt) +
               (place.normal.z > 0.0f ? 0.0f : 1.0f);
      });
  AddBuckle(*buckled, kWide, kThick, 1.0f, kBrass, corners);
  return corners;
}

std::vector<SkinCorner> BandsRound(std::span<const SkinSpot> weapon,
                                   const Sling& sling) {
  constexpr float kBandWide = 0.036f;
  constexpr float kBandStep = 0.02f;
  // From where a hand takes it, as shares of the way to the low end.
  constexpr std::array<float, 2> kBands = {0.3f, 0.62f};
  const float end = sling.upright ? sling.foot : sling.tip;
  std::vector<SkinCorner> corners;
  for (const float share : kBands) {
    const float at = std::lerp(sling.take, end, share);
    const std::vector<StrapPlace> places =
        TautRound(weapon, {.middle = {0.0f, at, 0.0f},
                           .across = {0.0f, 1.0f, 0.0f},
                           .width = kBandWide,
                           .off = kOff,
                           .step = kBandStep});
    LayStrap(places, kBandWide, kThick, kLeather, figures::LEATHER, corners,
             true);
  }
  return corners;
}

}  // namespace nanommo
