#include "common/terrain/paths.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <queue>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Steps of half a square searched for a way out of a narrow gap.
constexpr int kMostSqueezed = 16;

// Sampling distance along a straight line. Meters.
constexpr float kLook = 0.25f;

constexpr float kDiagonal = std::numbers::sqrt2_v<float>;

bool Among(const Terrain& terrain, Position at) {
  return terrain.storeys()->bounds().Has(at.x.metres(), at.z.metres());
}

bool Within(std::span<const Shunned> shunned, Place at) {
  return std::ranges::any_of(shunned, [at](const Shunned& ground) {
    return std::hypot(at.x - ground.middle.x, at.z - ground.middle.z) <
           ground.reach;
  });
}

// Whether the points of a straight line pass, without the first.
template <typename Passes>
bool Along(Place from, Place to, const Passes& passes) {
  const float length = std::hypot(to.x - from.x, to.z - from.z);
  const int points = static_cast<int>(std::ceil(length / kLook));
  for (int point = 1; point <= points; ++point) {
    const float share = static_cast<float>(point) / static_cast<float>(points);
    if (!passes(Place{.x = from.x + (to.x - from.x) * share,
                      .z = from.z + (to.z - from.z) * share})) {
      return false;
    }
  }
  return true;
}

std::vector<Position> Positions(const std::vector<Place>& places) {
  std::vector<Position> positions;
  positions.reserve(places.size());
  for (const Place place : places) {
    positions.push_back(PositionOf(place));
  }
  return positions;
}

}  // namespace

Paths::Paths(const Terrain& terrain)
    : size_(static_cast<int>(std::ceil(2.0f * terrain.half_size() / kSquare))),
      half_(terrain.half_size()),
      lava_(terrain.shape().liquid.lava()) {
  const int squares = size_ * size_;
  points_ = 2 * size_ + 1;
  walkable_.resize(points_ * points_);
  for (int point = 0; point < points_ * points_; ++point) {
    const Place at = Point(point);
    walkable_[point] = terrain.Walkable(at.x, at.z);
  }
  // A square is open if the nine points on it are walkable.
  open_.resize(squares);
  water_.resize(squares);
  const SwimRules& liquid = terrain.shape().liquid;
  const float calm = terrain.edge() - liquid.current_from;
  for (int square = 0; square < squares; ++square) {
    const int corner = 2 * (square / size_) * points_ + 2 * (square % size_);
    const auto all = [&](const auto& passes) {
      for (int down = 0; down < 3; ++down) {
        for (int across = 0; across < 3; ++across) {
          if (!passes(corner + down * points_ + across)) {
            return false;
          }
        }
      }
      return true;
    };
    open_[square] = all([&](int point) { return walkable_[point]; });
    const Place middle = Middle(square);
    if (!open_[square] && liquid.floats > 0.0f && std::abs(middle.x) < calm &&
        std::abs(middle.z) < calm) {
      water_[square] = all([&](int point) {
        const Place at = Point(point);
        return terrain.Passable(at.x, at.z, Terrain::kAnyDepth,
                                terrain.Rest({.x = at.x, .z = at.z}));
      });
    }
  }
  cost_.resize(squares);
  came_from_.resize(squares);
  stamp_.assign(squares, 0);
  if (terrain.storeys() != nullptr) {
    storeys_ = std::make_unique<StoreyPaths>(terrain);
  }
}

int Paths::SquareOf(Place place) const {
  // Compare as floats, since a far position or NaN doesn't fit in an int.
  const float i = std::floor((place.x + half_) / kSquare);
  const float j = std::floor((place.z + half_) / kSquare);
  const auto size = static_cast<float>(size_);
  if (i >= 0.0f && j >= 0.0f && i < size && j < size) {
    return static_cast<int>(j) * size_ + static_cast<int>(i);
  }
  return -1;
}

Place Paths::Middle(int square) const {
  const int across = square % size_;
  const int down = square / size_;
  return {.x = (static_cast<float>(across) + 0.5f) * kSquare - half_,
          .z = (static_cast<float>(down) + 0.5f) * kSquare - half_};
}

Place Paths::Point(int point) const {
  constexpr float kStep = kSquare / 2.0f;
  return {.x = static_cast<float>(point % points_) * kStep - half_,
          .z = static_cast<float>(point / points_) * kStep - half_};
}

std::vector<Place> Paths::OutOf(Place from) const {
  constexpr float kStep = kSquare / 2.0f;
  const int i = static_cast<int>(std::floor((from.x + half_) / kStep));
  const int j = static_cast<int>(std::floor((from.z + half_) / kStep));
  int start = -1;
  float nearest = std::numeric_limits<float>::max();
  for (const auto& [di, dj] : {std::pair{0, 0}, {1, 0}, {0, 1}, {1, 1}}) {
    const int point = (j + dj) * points_ + i + di;
    const Place at = Point(point);
    const float away = std::hypot(at.x - from.x, at.z - from.z);
    if (walkable_[point] && away < nearest) {
      start = point;
      nearest = away;
    }
  }
  if (start < 0) {
    return {};
  }
  std::unordered_map<int, int> came_from = {{start, -1}};
  std::vector<int> edge = {start};
  for (int step = 0; step < kMostSqueezed && !edge.empty(); ++step) {
    std::vector<int> next_edge;
    for (const int point : edge) {
      const int across = point % points_;
      const int down = point / points_;
      if (across % 2 == 1 && down % 2 == 1 &&
          open_[down / 2 * size_ + across / 2]) {
        std::vector<Place> way;
        for (int at = point; at != -1; at = came_from.at(at)) {
          way.push_back(Point(at));
        }
        std::ranges::reverse(way);
        return way;
      }
      for (const auto& [di, dj] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const int next = (down + dj) * points_ + across + di;
        if (across + di >= 0 && across + di < points_ && down + dj >= 0 &&
            down + dj < points_ && walkable_[next] &&
            came_from.try_emplace(next, point).second) {
          next_edge.push_back(next);
        }
      }
    }
    edge = std::move(next_edge);
  }
  return {};
}

bool Paths::Open(Place place) const {
  const int square = SquareOf(place);
  return square >= 0 && open_[square];
}

bool Paths::Wet(Place place) const {
  const int square = SquareOf(place);
  return square >= 0 && water_[square];
}

bool Paths::Clear(Place from, Place to,
                  std::span<const Shunned> shunned) const {
  return Along(from, to, [this, shunned](Place at) {
    return Open(at) && !Within(shunned, at);
  });
}

bool Paths::ClearAfloat(Place from, Place to) const {
  return Along(from, to, [this](Place at) { return Open(at) || Wet(at); });
}

// Octile distance.
float Paths::Estimate(int square, int goal) const {
  const int square_down = square / size_;
  const int goal_down = goal / size_;
  const auto across =
      static_cast<float>(std::abs(square % size_ - goal % size_));
  const auto down = static_cast<float>(std::abs(square_down - goal_down));
  return (std::max(across, down) +
          (kDiagonal - 1.0f) * std::min(across, down)) *
         kSquare;
}

std::vector<Place> Paths::Find(Place from, Place to, Swims swims,
                               std::span<const Shunned> shunned) {
  int start = SquareOf(from);
  const int goal = SquareOf(to);
  searched_ = 0;
  const bool swum = swims == Swims::kYes;
  if (start < 0 || goal < 0 ||
      !(open_[goal] || (swum && !lava_ && water_[goal]))) {
    return {};
  }
  if (Clear(from, to, shunned) ||
      (swum && water_[start] && water_[goal] && ClearAfloat(from, to))) {
    return {to};
  }
  const auto passes = [&](int square, int next) {
    return open_[next] || (swum && water_[next] && (!lava_ || water_[square]));
  };
  std::vector<Place> way;
  if (!open_[start] && !(swum && water_[start])) {
    way = OutOf(from);
    if (!way.empty()) {
      from = way.back();
      start = SquareOf(from);
    }
  }
  ++search_;
  // No decrease-key. Outdated entries are skipped when popped.
  using Entry = std::pair<float, int>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> frontier;
  stamp_[start] = search_;
  cost_[start] = 0.0f;
  came_from_[start] = -1;
  frontier.push({Estimate(start, goal), start});
  int nearest = start;
  float nearest_left = Estimate(start, goal);
  while (!frontier.empty() && searched_ < kMostSearched) {
    const auto [estimate, square] = frontier.top();
    frontier.pop();
    const float left = Estimate(square, goal);
    if (estimate > cost_[square] + left + 1e-3f) {
      continue;
    }
    ++searched_;
    if (left < nearest_left) {
      nearest = square;
      nearest_left = left;
    }
    if (square == goal) {
      break;
    }
    const int i = square % size_;
    const int j = square / size_;
    for (int dj = -1; dj <= 1; ++dj) {
      for (int di = -1; di <= 1; ++di) {
        const int ni = i + di;
        const int nj = j + dj;
        if ((di == 0 && dj == 0) || ni < 0 || nj < 0 || ni >= size_ ||
            nj >= size_) {
          continue;
        }
        const int next = nj * size_ + ni;
        // A diagonal step needs both adjacent squares open.
        const bool diagonal = di != 0 && dj != 0;
        if (!passes(square, next) ||
            (diagonal && (!passes(square, j * size_ + ni) ||
                          !passes(square, nj * size_ + i)))) {
          continue;
        }
        const float cost =
            cost_[square] +
            (diagonal ? kDiagonal : 1.0f) * kSquare *
                (open_[next] ? 1.0f : kSwimCost) *
                (Within(shunned, Middle(next)) ? kShunned : 1.0f);
        if (stamp_[next] != search_ || cost < cost_[next]) {
          stamp_[next] = search_;
          cost_[next] = cost;
          came_from_[next] = square;
          frontier.push({cost + Estimate(next, goal), next});
        }
      }
    }
  }
  std::vector<Place> squares;
  for (int square = nearest; square != start; square = came_from_[square]) {
    squares.push_back(Middle(square));
  }
  std::ranges::reverse(squares);
  if (nearest == goal) {
    squares.push_back(to);
  }
  std::ranges::move(Straighten(from, squares, shunned),
                    std::back_inserter(way));
  return way;
}

std::vector<Position> Paths::Route(const Terrain& terrain, Position from,
                                   Position to, Swims swims,
                                   std::span<const Shunned> shunned) {
  if (storeys_ == nullptr) {
    return Positions(Find(PlaceOf(from), PlaceOf(to), swims, shunned));
  }
  const bool from_among = Among(terrain, from);
  const bool to_among = Among(terrain, to);
  const bool on_ground = from.storey == 0 && to.storey == 0;
  std::vector<Position> way;
  if (from_among && to_among) {
    way = storeys_->Find(terrain, from, to);
    if (storeys_->arrived() || !on_ground) {
      return way;
    }
  }
  if (on_ground) {
    std::vector<Position> ground =
        Positions(Find(PlaceOf(from), PlaceOf(to), swims, shunned));
    if (from_among == to_among || (!ground.empty() && ground.back() == to)) {
      return ground;
    }
  }
  // One end is in the castle. Join two paths at the gate with the shortest sum.
  float shortest = std::numeric_limits<float>::max();
  for (const auto& [x, z] : terrain.storeys()->plan().ways_in) {
    const Place gate{.x = x, .z = z};
    const std::vector<Place> outside =
        from_among ? Find(gate, PlaceOf(to), swims, shunned)
                   : Find(PlaceOf(from), gate, swims, shunned);
    const Place last = from_among ? PlaceOf(to) : gate;
    if (outside.empty() || outside.back().x != last.x ||
        outside.back().z != last.z) {
      continue;
    }
    std::vector<Position> inside =
        from_among ? storeys_->Find(terrain, from, PositionOf(gate))
                   : storeys_->Find(terrain, PositionOf(gate), to);
    if (!storeys_->arrived()) {
      continue;
    }
    float length = storeys_->length();
    Place at = from_among ? gate : PlaceOf(from);
    for (const Place next : outside) {
      length += std::hypot(next.x - at.x, next.z - at.z);
      at = next;
    }
    if (length < shortest) {
      shortest = length;
      const std::vector<Position> there = Positions(outside);
      way = from_among ? inside : there;
      const std::vector<Position>& rest = from_among ? there : inside;
      way.insert(way.end(), rest.begin(), rest.end());
    }
  }
  return way;
}

bool Paths::Straight(const Terrain& terrain, Position from, Position to) const {
  if (storeys_ == nullptr || (!Among(terrain, from) && !Among(terrain, to))) {
    return Clear(PlaceOf(from), PlaceOf(to));
  }
  return StraightWalk(terrain, from, to);
}

bool Paths::Stands(const Terrain& terrain, Position at) const {
  if (storeys_ == nullptr || !Among(terrain, at)) {
    return at.storey == 0 && Open(PlaceOf(at));
  }
  return terrain.Walkable(at);
}

std::vector<Place> Paths::Straighten(Place from,
                                     const std::vector<Place>& squares,
                                     std::span<const Shunned> shunned) const {
  std::vector<Place> way;
  Place at = from;
  std::size_t next = 0;
  while (next < squares.size()) {
    std::size_t farthest = next;
    const bool wet = Wet(squares[next]);
    const auto sees = [&](Place place) {
      return Wet(place) == wet &&
             (wet ? ClearAfloat(at, place) : Clear(at, place, shunned));
    };
    while (farthest + 1 < squares.size() && sees(squares[farthest + 1])) {
      ++farthest;
    }
    way.push_back(squares[farthest]);
    at = squares[farthest];
    next = farthest + 1;
  }
  return way;
}

}  // namespace nanommo
