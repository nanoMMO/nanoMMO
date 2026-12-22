#include "common/terrain/paths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <queue>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// A square is open when a player can stand on these shares of it.
constexpr std::array<float, 3> kOver = {-0.5f, 0.0f, 0.5f};

// In meters, between the points checked along a straight walk.
constexpr float kLook = 0.25f;

constexpr float kDiagonal = std::numbers::sqrt2_v<float>;

bool Among(const Terrain& terrain, Position at) {
  return terrain.storeys()->bounds().Has(at.x.metres(), at.z.metres());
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
      half_(terrain.half_size()) {
  const int squares = size_ * size_;
  open_.resize(squares);
  for (int square = 0; square < squares; ++square) {
    const Place middle = Middle(square);
    bool open = true;
    for (const float down : kOver) {
      for (const float across : kOver) {
        open = open && terrain.Walkable(middle.x + across * kSquare,
                                        middle.z + down * kSquare);
      }
    }
    open_[square] = open;
  }
  cost_.resize(squares);
  came_from_.resize(squares);
  stamp_.assign(squares, 0);
  if (terrain.storeys() != nullptr) {
    storeys_ = std::make_unique<StoreyPaths>(terrain);
  }
}

int Paths::SquareOf(Place place) const {
  // Compared as floats, since a far place or a NaN doesn't fit in an int.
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

bool Paths::Open(Place place) const {
  const int square = SquareOf(place);
  return square >= 0 && open_[square];
}

bool Paths::Clear(Place from, Place to) const {
  const float length = std::hypot(to.x - from.x, to.z - from.z);
  const int points = static_cast<int>(std::ceil(length / kLook));
  for (int point = 1; point <= points; ++point) {
    const float share = static_cast<float>(point) / static_cast<float>(points);
    if (!Open({.x = from.x + (to.x - from.x) * share,
               .z = from.z + (to.z - from.z) * share})) {
      return false;
    }
  }
  return true;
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

std::vector<Place> Paths::Find(Place from, Place to) {
  const int start = SquareOf(from);
  const int goal = SquareOf(to);
  searched_ = 0;
  if (start < 0 || goal < 0 || !open_[goal]) {
    return {};
  }
  if (Clear(from, to)) {
    return {to};
  }
  ++search_;
  // A square can be in the queue twice, and its longer ways are skipped later.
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
        // Not past a square that's blocked, which would cut its corner.
        const bool diagonal = di != 0 && dj != 0;
        if (!open_[next] ||
            (diagonal && (!open_[j * size_ + ni] || !open_[nj * size_ + i]))) {
          continue;
        }
        const float cost =
            cost_[square] + (diagonal ? kDiagonal : 1.0f) * kSquare;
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
  return Straighten(from, squares);
}

std::vector<Position> Paths::Route(const Terrain& terrain, Position from,
                                   Position to) {
  if (storeys_ == nullptr) {
    return Positions(Find(PlaceOf(from), PlaceOf(to)));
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
    std::vector<Position> ground = Positions(Find(PlaceOf(from), PlaceOf(to)));
    if (from_among == to_among || (!ground.empty() && ground.back() == to)) {
      return ground;
    }
  }
  // Over the bridge, or by whichever way in is the shortest.
  float shortest = std::numeric_limits<float>::max();
  for (const auto& [x, z] : terrain.storeys()->plan().ways_in) {
    const Place gate{.x = x, .z = z};
    const std::vector<Place> outside =
        from_among ? Find(gate, PlaceOf(to)) : Find(PlaceOf(from), gate);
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
                                     const std::vector<Place>& squares) const {
  std::vector<Place> way;
  Place at = from;
  std::size_t next = 0;
  while (next < squares.size()) {
    std::size_t farthest = next;
    while (farthest + 1 < squares.size() && Clear(at, squares[farthest + 1])) {
      ++farthest;
    }
    way.push_back(squares[farthest]);
    at = squares[farthest];
    next = farthest + 1;
  }
  return way;
}

}  // namespace nanommo
