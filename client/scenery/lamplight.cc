#include "client/scenery/lamplight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/corner_cache.h"
#include "client/render/spread.h"

namespace nanommo {

namespace {

// In meters, how far a wall can shade what's beside it, and how far the light
// goes past the town.
constexpr float kShade = 1.8f;
constexpr float kPast = 9.0f;

constexpr std::array<Vector3, 9> kWays = {
    Vector3{0.0f, 1.0f, 0.0f}, {0.82f, 0.57f, 0.0f},   {-0.82f, 0.57f, 0.0f},
    {0.0f, 0.57f, 0.82f},      {0.0f, 0.57f, -0.82f},  {0.66f, 0.36f, 0.66f},
    {-0.66f, 0.36f, 0.66f},    {0.66f, 0.36f, -0.66f}, {-0.66f, 0.36f, -0.66f}};

// In cubes, how far before a face its light is looked for.
constexpr float kBefore = 1.3f;

// In meters. A light's post and bracket don't count.
constexpr float kNear = 0.45f;

// Less light than this doesn't show.
constexpr float kFaint = 1.0f / 255.0f;

// In meters. A bigger face is lit at each of its corners.
constexpr float kSmall = 0.95f;
// The cells of a rug or a quilt are bigger, and one light for each would show
// as steps.
constexpr float kSmallOnWalls = 0.125f;

float Longest(const std::array<Vector3, 3>& corners) {
  return std::max({Vector3Distance(corners[0], corners[1]),
                   Vector3Distance(corners[1], corners[2]),
                   Vector3Distance(corners[2], corners[0])});
}

}  // namespace

Lamplight::Lamplight(const std::vector<Raised>& pieces,
                     std::vector<StillLight> lights)
    : lights_(std::move(lights)) {
  Vector3 least = {1e9f, 1e9f, 1e9f};
  Vector3 most = {-1e9f, -1e9f, -1e9f};
  for (const Raised& piece : pieces) {
    for (const Face& face : piece.parts.solid) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        least = Vector3Min(least, corner);
        most = Vector3Max(most, corner);
      }
    }
  }
  if (least.x > most.x) {
    return;
  }
  least_ = Vector3SubtractValue(least, kCube);
  most_ = Vector3AddValue(most, kCube);
  const auto cubes = [](float from, float to) {
    return static_cast<unsigned>((to - from) / kCube) + 1;
  };
  wide_ = cubes(least_.x, most_.x);
  tall_ = cubes(least_.y, most_.y);
  deep_ = cubes(least_.z, most_.z);
  const auto blocks = [](unsigned cubes) {
    return (cubes + kBlock - 1) / kBlock;
  };
  blocks_wide_ = blocks(wide_);
  blocks_tall_ = blocks(tall_);
  blocks_deep_ = blocks(deep_);
  blocks_.assign(
      static_cast<std::size_t>(blocks_wide_) * blocks_deep_ * blocks_tall_, 0);
  for (const Raised& piece : pieces) {
    if (!piece.parts.open) {
      for (const Face& face : piece.parts.solid) {
        Fill(face);
      }
      for (const HungDoor& door : piece.parts.doors) {
        std::ranges::for_each(door.faces,
                              [this](const Face& face) { Fill(face); });
      }
    }
  }
}

Vector3 Lamplight::InCubes(Vector3 at) const {
  return Vector3Scale(Vector3Subtract(at, least_), 1.0f / kCube);
}

std::size_t Lamplight::BlockOf(unsigned i, unsigned j, unsigned k) const {
  return (static_cast<std::size_t>(j / kBlock) * blocks_deep_ + k / kBlock) *
             blocks_wide_ +
         i / kBlock;
}

uint64_t Lamplight::BitOf(unsigned i, unsigned j, unsigned k) {
  return uint64_t{1} << ((j % kBlock * kBlock + k % kBlock) * kBlock +
                         i % kBlock);
}

bool Lamplight::Full(Vector3 cube) const {
  // One under 0 is past the last as well.
  const auto place = [](float along) {
    return static_cast<unsigned>(static_cast<int>(std::floor(along)));
  };
  const unsigned i = place(cube.x);
  const unsigned j = place(cube.y);
  const unsigned k = place(cube.z);
  return i < wide_ && j < tall_ && k < deep_ &&
         (blocks_[BlockOf(i, j, k)] & BitOf(i, j, k)) != 0;
}

bool Lamplight::Holds(const BoundingBox& box) const {
  constexpr float kSide = kCube * kBlock;
  const auto first = [](float from, float least) {
    return static_cast<unsigned>(std::max(from - least, 0.0f) / kSide);
  };
  const auto end = [](float to, float least, unsigned count) {
    return std::min(
        static_cast<unsigned>(std::max(to - least + kSide, 0.0f) / kSide),
        count);
  };
  for (unsigned j = first(box.min.y, least_.y);
       j < end(box.max.y, least_.y, blocks_tall_); ++j) {
    for (unsigned k = first(box.min.z, least_.z);
         k < end(box.max.z, least_.z, blocks_deep_); ++k) {
      for (unsigned i = first(box.min.x, least_.x);
           i < end(box.max.x, least_.x, blocks_wide_); ++i) {
        if (blocks_[BlockOf(i * kBlock, j * kBlock, k * kBlock)] != 0) {
          return true;
        }
      }
    }
  }
  return false;
}

void Lamplight::Fill(const Face& face) {
  const float longest = std::max({Vector3Distance(face.a, face.b),
                                  Vector3Distance(face.b, face.c),
                                  Vector3Distance(face.c, face.a)});
  const int steps = std::max(1, static_cast<int>(longest / (0.6f * kCube)) + 1);
  const auto count = static_cast<float>(steps);
  for (int i = 0; i <= steps; ++i) {
    for (int j = 0; i + j <= steps; ++j) {
      const float u = static_cast<float>(i) / count;
      const float v = static_cast<float>(j) / count;
      const Vector3 cube = InCubes(Vector3Add(
          Vector3Scale(face.a, 1.0f - u - v),
          Vector3Add(Vector3Scale(face.b, u), Vector3Scale(face.c, v))));
      const auto x = static_cast<unsigned>(cube.x);
      const auto y = static_cast<unsigned>(cube.y);
      const auto z = static_cast<unsigned>(cube.z);
      blocks_[BlockOf(x, y, z)] |= BitOf(x, y, z);
    }
  }
}

bool Lamplight::Clear(Vector3 from, Vector3 to) const {
  constexpr float kStep = 0.8f;
  const Vector3 way = Vector3Subtract(to, from);
  const float far = Vector3Length(way);
  const int steps = static_cast<int>((far - kNear / kCube) / kStep);
  const Vector3 step = Vector3Scale(way, kStep / std::max(far, 0.01f));
  Vector3 at = from;
  for (int k = 0; k < steps; ++k) {
    if (Full(at)) {
      return false;
    }
    at = Vector3Add(at, step);
  }
  return true;
}

bool Lamplight::Touches(const BoundingBox& box) const {
  return wide_ > 0 && box.min.x < most_.x + kPast &&
         box.max.x > least_.x - kPast && box.min.z < most_.z + kPast &&
         box.max.z > least_.z - kPast;
}

Lamplight::Surroundings Lamplight::Around(const BoundingBox& box) const {
  Surroundings around;
  std::ranges::copy_if(
      lights_, std::back_inserter(around.lights),
      [&box](const StillLight& light) {
        // A stone that begins in the box can end this far outside.
        const Vector3 nearest = Vector3Clamp(light.at, box.min, box.max);
        return Vector3Distance(light.at, nearest) < light.reach + kSmall;
      });
  constexpr float kFar = kSmall + kBefore * kCube + kShade;
  around.walls = Holds(
      {Vector3SubtractValue(box.min, kFar), Vector3AddValue(box.max, kFar)});
  return around;
}

Lamplight::Mood Lamplight::At(Vector3 at, Vector3 normal, Where where) const {
  return By(Around({at, at}), at, normal, where);
}

Lamplight::Mood Lamplight::By(const Surroundings& around, Vector3 at,
                              Vector3 normal, Where where) const {
  constexpr float kMost = 1.6f;
  Mood mood;
  const Vector3 from = Vector3Add(InCubes(at), Vector3Scale(normal, kBefore));
  for (const StillLight& light : around.lights) {
    if (light.indoors && where == Where::kOutdoors) {
      continue;
    }
    const Vector3 apart = Vector3Subtract(light.at, at);
    const float far = Vector3Length(apart);
    if (far >= light.reach) {
      continue;
    }
    const float fall = 1.0f - far / light.reach;
    const float turned =
        0.65f * Vector3DotProduct(normal, apart) / std::max(far, 0.01f) + 0.35f;
    const float share = light.strength * fall * fall * turned;
    if (share > kFaint && mood.lamp < kMost && Clear(from, InCubes(light.at))) {
      mood.lamp += share;
    }
  }
  mood.lamp = std::min(mood.lamp, kMost);
  if (!around.walls) {
    return mood;
  }
  const bool inside = Full(from);
  float open = 0.0f;
  float all = 0.0f;
  for (const Vector3& way : kWays) {
    const float facing = Vector3DotProduct(way, normal);
    if (facing <= 0.05f) {
      continue;
    }
    all += facing;
    float share = inside ? 0.0f : 1.0f;
    constexpr int kSteps = 7;
    for (int k = 1; k < kSteps && !inside; ++k) {
      const float along = static_cast<float>(k) / kSteps;
      if (Full(Vector3Add(from, Vector3Scale(way, kShade / kCube * along)))) {
        share = along;
        break;
      }
    }
    open += facing * share;
  }
  // Faces turned down see little of the sky as it is.
  mood.shut = all > 0.0f ? 1.0f - open / all : 0.0f;
  return mood;
}

Sight Lamplight::SightFrom(Vector3 at, float reach) const {
  Sight sight;
  for (std::size_t k = 0; k < sight.size(); ++k) {
    const float turn =
        2.0f * PI * static_cast<float>(k) / static_cast<float>(sight.size());
    const Vector3 way = {std::cos(turn), 0.0f, std::sin(turn)};
    float far = std::min(kNear, reach);
    while (far < reach &&
           !Full(InCubes(Vector3Add(at, Vector3Scale(way, far))))) {
      far += 0.5f * kCube;
    }
    sight[k] = std::min(far / reach, 1.0f);
  }
  return sight;
}

void Lamplight::Paint(Triangles& triangles, const Painting& as) const {
  const bool indoors = as.where == Where::kIndoors;
  constexpr int kEach = 4096;
  // Triangles that look at the same lights.
  constexpr int kStretch = 128;
  // Under 0 where it's dark as well.
  constexpr float kLeast = 0.01f;
  const auto light = [&](int corner, const Mood& mood) {
    triangles.Light(corner, indoors ? std::min(-mood.lamp, -kLeast) : mood.lamp,
                    mood.shut);
  };
  const float small = as.walls ? kSmallOnWalls : kSmall;
  const int stop = std::min(as.end, triangles.size());
  const int count = std::max(stop - as.first, 0);
  triangles.Prepare();
  if (count == 0) {
    return;
  }
  Spread((count + kEach - 1) / kEach, [&](int part) {
    const int last = std::min(stop, as.first + (part + 1) * kEach);
    Surroundings around;
    int until = 0;
    CornerCache<Mood> known;
    for (int k = as.first + part * kEach; k < last; ++k) {
      if (k >= until) {
        until = std::min(k + kStretch, last);
        around = Around(triangles.Box(k, until - k));
      }
      const std::array<Vector3, 3> corners = triangles.Corners(k);
      const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
      if (Longest(corners) < small) {
        // The triangles of one stone or one pane are lit as one.
        Vector3 sum{};
        int end = k;
        for (; end < last; ++end) {
          const std::array<Vector3, 3> next = triangles.Corners(end);
          if (Longest(next) >= small ||
              Vector3Distance(next[0], corners[0]) > 1e-4f ||
              Vector3DotProduct(FaceNormal(next[0], next[1], next[2]), normal) <
                  0.97f) {
            break;
          }
          for (const Vector3& corner : next) {
            sum = Vector3Add(sum, corner);
          }
        }
        end = std::max(end, k + 1);
        const Mood mood = By(
            around, Vector3Scale(sum, 1.0f / static_cast<float>(3 * (end - k))),
            normal, as.where);
        for (int corner = 3 * k; corner < 3 * end; ++corner) {
          light(corner, mood);
        }
        k = end - 1;
        continue;
      }
      for (int corner = 0; corner < 3; ++corner) {
        const Vector3 at = corners.at(corner);
        light(3 * k + corner, known.Of(at, normal, [&] {
          return By(around, at, normal, as.where);
        }));
      }
    }
  });
}

}  // namespace nanommo
