#include "client/scenery/brooks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/falls.h"
#include "client/scenery/survey.h"
#include "common/terrain/noise.h"
#include "common/terrain/sky_islands.h"

namespace nanommo {

namespace {

constexpr float kStep = 0.5f;
// In meters under the sea, where a brook ends.
constexpr float kEnds = 0.25f;
// In meters from the bark of a tree, and from the middle to a bank.
constexpr float kFromTrees = 1.4f;
constexpr float kNarrow = 0.34f;
constexpr float kWide = 0.72f;
constexpr float kWidest = 2.0f;

// Cheapest way for water from a place down to the land's own, over squares of a
// meter. It costs the most to rise, then to cross a slope.
class Way {
 public:
  Way(const Terrain& terrain, const Survey& survey)
      : terrain_(terrain),
        survey_(survey),
        side_(static_cast<int>(2.0f * terrain.half_size())) {}

  std::vector<Vector2> From(Place place) const {
    struct Reached {
      float cost;
      int at;
      bool operator>(const Reached& other) const { return cost > other.cost; }
    };
    const std::size_t squares = static_cast<std::size_t>(side_) * side_;
    std::vector<float> costs(squares, std::numeric_limits<float>::infinity());
    std::vector<int> from(squares, -1);
    std::priority_queue<Reached, std::vector<Reached>, std::greater<>> next;
    const int first = FreeBy(place);
    costs[first] = 0.0f;
    next.push({0.0f, first});
    while (!next.empty()) {
      const auto [cost, at] = next.top();
      next.pop();
      if (cost > costs[at]) {
        continue;
      }
      const Vector2 here = Middle(at);
      const float height = terrain_.Height(here.x, here.y);
      if (height < Terrain::kSeaLevel - kEnds) {
        return Back(from, at);
      }
      for (int dj = -1; dj <= 1; ++dj) {
        for (int di = -1; di <= 1; ++di) {
          const int i = at % side_ + di;
          const int j = at / side_ + dj;
          if ((di == 0 && dj == 0) || i < 0 || j < 0 || i >= side_ ||
              j >= side_) {
            continue;
          }
          const int to = j * side_ + i;
          const float reached = cost + Cost(here, height, Middle(to));
          if (reached < costs[to]) {
            costs[to] = reached;
            from[to] = at;
            next.push({reached, to});
          }
        }
      }
    }
    return {};
  }

 private:
  static constexpr float kRise = 600.0f;
  static constexpr float kAcross = 5.0f;
  static constexpr float kBlocked = 400.0f;
  static constexpr float kRoad = 4.0f;

  int At(Place place) const {
    const Place corner = terrain_.corner();
    const auto square = [this](float past) {
      return std::clamp(static_cast<int>(past), 0, side_ - 1);
    };
    return square(place.z - corner.z) * side_ + square(place.x - corner.x);
  }

  // The nearest free square within a few meters, or the place's own.
  int FreeBy(Place place) const {
    constexpr int kNear = 4;
    const int at = At(place);
    int best = at;
    float nearest = std::numeric_limits<float>::infinity();
    for (int dj = -kNear; dj <= kNear; ++dj) {
      for (int di = -kNear; di <= kNear; ++di) {
        const int i = std::clamp(at % side_ + di, 0, side_ - 1);
        const int j = std::clamp(at / side_ + dj, 0, side_ - 1);
        const int to = j * side_ + i;
        const Vector2 middle = Middle(to);
        const float away =
            std::hypot(static_cast<float>(di), static_cast<float>(dj));
        if (away < nearest && survey_.Free(middle.x, middle.y) &&
            survey_.ToTree(middle.x, middle.y) > kFromTrees + 0.6f) {
          nearest = away;
          best = to;
        }
      }
    }
    return best;
  }

  Vector2 Middle(int at) const {
    const int column = at % side_;
    const int row = at / side_;
    const Place corner = terrain_.corner();
    return {corner.x + static_cast<float>(column) + 0.5f,
            corner.z + static_cast<float>(row) + 0.5f};
  }

  float Cost(Vector2 from, float height, Vector2 to) const {
    const float length = Vector2Distance(from, to);
    const float rise = terrain_.Height(to.x, to.y) - height;
    const Vector2 slope{0.5f * (terrain_.Height(from.x + 1.0f, from.y) -
                                terrain_.Height(from.x - 1.0f, from.y)),
                        0.5f * (terrain_.Height(from.x, from.y + 1.0f) -
                                terrain_.Height(from.x, from.y - 1.0f))};
    const float steep = Vector2Length(slope);
    // 0 straight down the slope, 1 along it.
    const float across =
        steep > 1e-3f ? 1.0f + std::min(rise / (steep * length), 0.0f) : 0.0f;
    const auto [x, z] = terrain_.Local(to.x, to.y);
    float cost =
        1.0f + 0.5f * Noise(terrain_.seed() + 6101, x / 7.0f, z / 7.0f);
    cost += kAcross * across * std::min(steep / 0.2f, 1.0f);
    if (survey_.ToRoad(to.x, to.y) < 0.5f) {
      cost += kRoad;
    } else if (!survey_.Free(to.x, to.y) ||
               survey_.ToTree(to.x, to.y) < kFromTrees) {
      cost += kBlocked;
    }
    return length * cost + kRise * std::max(rise, 0.0f);
  }

  std::vector<Vector2> Back(const std::vector<int>& from, int at) const {
    std::vector<Vector2> way;
    for (; at >= 0; at = from[at]) {
      way.push_back(Middle(at));
    }
    std::ranges::reverse(way);
    return way;
  }

  const Terrain& terrain_;
  const Survey& survey_;
  int side_;
};

// Rounds the corners of a way over squares, and keeps its ends.
std::vector<Vector2> Rounded(std::vector<Vector2> way) {
  constexpr int kPasses = 6;
  for (int pass = 0; pass < kPasses; ++pass) {
    std::vector<Vector2> next = way;
    for (std::size_t k = 1; k + 1 < way.size(); ++k) {
      next[k] =
          Vector2Lerp(way[k], Vector2Lerp(way[k - 1], way[k + 1], 0.5f), 0.6f);
    }
    way = std::move(next);
  }
  return way;
}

// Bends a way to and fro where it has the room.
void Wind(std::vector<Vector2>& steps, const Terrain& terrain,
          const Survey& survey) {
  constexpr float kSwings = 1.1f;
  constexpr float kEach = 4.5f;
  const std::vector<Vector2> straight = steps;
  const float own = terrain.Local(steps.front().x, steps.front().y).x;
  float swing = 0.0f;
  for (std::size_t k = 1; k + 1 < steps.size(); ++k) {
    const float along = kStep * static_cast<float>(k);
    const float left = kStep * static_cast<float>(steps.size() - 1 - k);
    const Vector2 way =
        Vector2Normalize(Vector2Subtract(straight[k + 1], straight[k - 1]));
    const float wanted = kSwings * std::min({along / 5.0f, left / 5.0f, 1.0f}) *
                         Noise(terrain.seed() + 6104, along / kEach, own);
    const Vector2 to{straight[k].x - wanted * way.y,
                     straight[k].y + wanted * way.x};
    const bool room =
        survey.Free(to.x, to.y) && survey.ToTree(to.x, to.y) > kFromTrees;
    swing = std::lerp(swing, room ? wanted : 0.0f, 0.35f);
    steps[k] = {straight[k].x - swing * way.y, straight[k].y + swing * way.x};
  }
}

std::vector<Vector2> Even(const std::vector<Vector2>& way) {
  std::vector<Vector2> steps = {way.front()};
  float left = kStep;
  for (std::size_t k = 1; k < way.size(); ++k) {
    const float length = Vector2Distance(way[k - 1], way[k]);
    float gone = left;
    while (gone <= length) {
      steps.push_back(Vector2Lerp(way[k - 1], way[k], gone / length));
      gone += kStep;
    }
    left = gone - length;
  }
  return steps;
}

}  // namespace

float Brook::Away(float x, float z, float far) const {
  float nearest = std::numeric_limits<float>::infinity();
  for (std::size_t k = 0; k < steps.size(); ++k) {
    const Step& step = steps[k];
    const Vector2 off{x - step.at.x, z - step.at.z};
    const float away = Vector2Length(off);
    if (away > far + kWidest) {
      // As far as the steps take to come near.
      k += static_cast<std::size_t>((away - far - kWidest) / kStep);
      continue;
    }
    const float right = Vector2DotProduct(off, {-step.way.y, step.way.x});
    nearest = std::min(nearest, away - (right > 0.0f ? step.right : step.left));
  }
  return nearest;
}

std::vector<Brook> BrooksOf(const Terrain& terrain, const Survey& survey) {
  std::vector<Brook> brooks;
  if (terrain.sky() == nullptr) {
    return brooks;
  }
  const Way way(terrain, survey);
  for (const SkyStream& stream : terrain.sky()->streams()) {
    const std::optional<Place> landing = LandingOf(terrain, stream);
    if (!landing) {
      continue;
    }
    const std::vector<Vector2> found = way.From(*landing);
    if (found.size() < 4) {
      continue;
    }
    std::vector<Vector2> middles = Even(Rounded(found));
    Wind(middles, terrain, survey);
    const float own = terrain.Local(middles.front().x, middles.front().y).x;
    Brook brook;
    brook.steps.resize(middles.size());
    for (std::size_t k = 0; k < middles.size(); ++k) {
      Brook::Step& step = brook.steps[k];
      const Vector2& at = middles[k];
      step.at = {at.x, terrain.Height(at.x, at.y), at.y};
      step.way = Vector2Normalize(
          Vector2Subtract(middles[std::min(k + 2, middles.size() - 1)],
                          middles[k >= 2 ? k - 2 : 0]));
      const float along = kStep * static_cast<float>(k);
      const float grown = std::min(along / 40.0f, 1.0f);
      for (const float hand : {-1.0f, 1.0f}) {
        float& bank = hand < 0.0f ? step.left : step.right;
        const float ragged = 40.0f * hand + own;
        bank = std::lerp(kNarrow, kWide, grown) +
               0.24f * Noise(terrain.seed() + 6102, along / 2.6f, ragged) +
               0.1f * Noise(terrain.seed() + 6105, along / 0.9f, ragged);
        // The pool under the fall.
        bank += 1.0f * std::max(1.0f - along / 2.5f, 0.0f);
      }
    }
    brooks.push_back(std::move(brook));
  }
  return brooks;
}

}  // namespace nanommo
