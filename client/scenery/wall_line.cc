#include "client/scenery/wall_line.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/buildings.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters below the ground.
constexpr float kSunk = 0.35f;

// Meters between two places of the table.
constexpr float kStep = 0.1f;

// Meters. Unit of WallShape::Lost().
constexpr float kBreak = 0.85f;

}  // namespace

WallLine::WallLine(const Terrain& terrain, const world::Town& town)
    : terrain_(terrain) {
  constexpr int kAngles = 2048;
  std::vector<Vector3> ring(kAngles + 1);
  std::vector<float> lengths(kAngles + 1);
  for (int k = 0; k <= kAngles; ++k) {
    const float angle = kTurn * static_cast<float>(k % kAngles) / kAngles;
    const float x = std::cos(angle);
    const float z = std::sin(angle);
    const float edge = terrain.TownEdge(x, z);
    ring[k] = {edge * x, terrain.Height(edge * x, edge * z), edge * z};
    lengths[k] = k == 0
                     ? 0.0f
                     : lengths[k - 1] + std::hypot(ring[k].x - ring[k - 1].x,
                                                   ring[k].z - ring[k - 1].z);
  }
  length_ = lengths.back();
  const int count = std::max(8, static_cast<int>(std::lround(length_ / kStep)));
  step_ = length_ / static_cast<float>(count);
  std::vector<float> heights(count);
  samples_.resize(count);
  for (int k = 0, from = 0; k < count; ++k) {
    const float along = step_ * static_cast<float>(k);
    while (from + 1 < kAngles && lengths[from + 1] < along) {
      ++from;
    }
    samples_[k].at = Vector3Lerp(
        ring[from], ring[from + 1],
        (along - lengths[from]) / (lengths[from + 1] - lengths[from]));
    heights[k] = samples_[k].at.y;
  }
  const auto wrapped = [count](int k) { return (k % count + count) % count; };
  for (int k = 0; k < count; ++k) {
    const Vector3 way = Vector3Subtract(samples_[wrapped(k + 6)].at,
                                        samples_[wrapped(k - 6)].at);
    samples_[k].out = Vector3Normalize({way.z, 0.0f, -way.x});
  }
  for (int k = 0; k < count; ++k) {
    float sum = 0.0f;
    for (const int near : {-18, -9, 0, 9, 18}) {
      sum += heights[wrapped(k + near)];
    }
    samples_[k].at.y = sum / 5.0f;
  }

  // Ways are numbered from north, clockwise, and angles start in the east.
  std::array<float, 5> gates{};
  std::array<float, 5> stops{};
  for (int quarter = 0; quarter <= 4; ++quarter) {
    gates.at(quarter) = lengths[quarter * kAngles / 4];
    stops.at(quarter) = WallStops(town, (quarter + 1) % 4);
  }
  if (*std::ranges::min_element(stops) <= 0.0f) {
    runs_.push_back({0.0f, length_});
    return;
  }
  for (int quarter = 0; quarter < 4; ++quarter) {
    runs_.push_back({gates.at(quarter) + stops.at(quarter),
                     gates.at(quarter + 1) - stops.at(quarter + 1)});
  }
}

WallLine::Sample WallLine::Between(float along) const {
  const auto count = static_cast<int>(samples_.size());
  const float place = along / step_;
  const float whole = std::floor(place);
  const int k = (static_cast<int>(whole) % count + count) % count;
  const Sample& from = samples_[k];
  const Sample& to = samples_[(k + 1) % count];
  return {
      .at = Vector3Lerp(from.at, to.at, place - whole),
      .out = Vector3Normalize(Vector3Lerp(from.out, to.out, place - whole))};
}

Vector3 WallLine::At(float along, float out, float up) const {
  const Sample sample = Between(along);
  return {sample.at.x + out * sample.out.x, sample.at.y + up,
          sample.at.z + out * sample.out.z};
}

Vector3 WallLine::Outward(float along) const { return Between(along).out; }

float WallLine::Floor(float along, float out) const {
  const Vector3 at = At(along, out, 0.0f);
  return terrain_.Height(at.x, at.z) - at.y;
}

bool WallLine::Stands(float along) const {
  const Vector3 at = At(along, 0.0f, 0.0f);
  return terrain_.GroundFree(at.x, at.z) || terrain_.InABuilding(at.x, at.z);
}

bool WallLine::InABuilding(float along) const {
  const Vector3 at = At(along, 0.0f, 0.0f);
  return terrain_.InABuilding(at.x, at.z);
}

WallShape::WallShape(const world::StoneWall& wall)
    : height_(wall.height()),
      half_(wall.thickness() / 2.0f),
      batter_(wall.batter()),
      course_(wall.course()),
      uneven_(wall.uneven()),
      worn_(wall.worn()),
      seed_(wall.seed()) {
  const int courses =
      std::max(2, static_cast<int>(std::lround(height_ / course_)));
  // Low courses are the tallest.
  std::vector<float> tall(courses);
  float sum = 0.0f;
  for (int c = 0; c < courses; ++c) {
    const float up = static_cast<float>(c) / static_cast<float>(courses);
    tall[c] = 1.0f + uneven_ * (0.45f - 0.7f * up +
                                0.75f * (Roll(seed_, c, 51) - 0.5f));
    sum += tall[c];
  }
  bases_.push_back(-kSunk);
  float up = 0.0f;
  for (int c = 0; c < courses; ++c) {
    up += height_ * tall[c] / sum;
    bases_.push_back(up);
  }
}

float WallShape::Face(float up) const {
  return half_ + batter_ * (0.2f - std::clamp(up / height_, -0.1f, 1.1f));
}

float WallShape::Edge(int course, float along) const {
  if (course <= 0) {
    return bases_.front();
  }
  const float share =
      static_cast<float>(course) / static_cast<float>(courses());
  const float sags =
      uneven_ * (0.42f * Fractal(seed_ + 61, along / 9.0f, 0.5f, 2) +
                 0.08f * Noise(seed_ + 62, along / 1.7f, 0.5f));
  const float wanders =
      course == courses() ? 0.0f
                          : 0.6f * uneven_ * course_ *
                                Fractal(seed_ + 63, along / 4.5f,
                                        7.31f * static_cast<float>(course), 2);
  return bases_[course] + share * sags + wanders;
}

int WallShape::Lost(float along) const {
  const float place = std::floor(along / kBreak);
  const float gone = Fractal(seed_ + 64, 0.23f * place, 2.5f, 2) +
                     0.25f * (Roll(seed_, static_cast<int>(place), 52) - 0.5f);
  const float over = gone - std::lerp(1.0f, 0.12f, worn_);
  return over <= 0.0f ? 0 : over < 0.17f ? 1 : 2;
}

float WallShape::Relief(float along, float up) const {
  // Meters over which it turns into the wall.
  constexpr float kEdge = 0.08f;
  for (const Buttress& buttress : buttresses_) {
    const float beside =
        1.0f - (std::abs(along - buttress.along) - buttress.half) / kEdge;
    const float under = 1.0f - (up - buttress.tall) / kEdge;
    const float in = std::clamp(std::min(beside, under), 0.0f, 1.0f);
    if (in > 0.0f) {
      return in * buttress.deep;
    }
  }
  return 0.0f;
}

}  // namespace nanommo
