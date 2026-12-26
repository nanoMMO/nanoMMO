#include "common/terrain/paths.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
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
  return terrain.storeys()->Has(at.x.metres(), at.z.metres());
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
      corner_(terrain.corner()),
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
    const LocalPlace own = terrain.Local(middle.x, middle.z);
    if (!open_[square] && liquid.floats > 0.0f && std::abs(own.x) < calm &&
        std::abs(own.z) < calm) {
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
  if (terrain.storeys() == nullptr) {
    return;
  }
  const std::vector<Storeys::Site>& sites = terrain.storeys()->sites();
  storeys_.reserve(sites.size());
  for (std::size_t k = 0; k < sites.size(); ++k) {
    StoreyPaths& site = storeys_.emplace_back(terrain, static_cast<int>(k));
    std::vector<Place>& gates = gates_.emplace_back();
    for (const auto& [x, z] : sites[k].plan().ways_in) {
      gates.push_back(OpenBy({.x = x, .z = z}));
    }
    for (const auto& [from_x, from_z] : gates) {
      for (const auto& [to_x, to_z] : gates) {
        const int from = SquareOf({.x = from_x, .z = from_z});
        const int to = SquareOf({.x = to_x, .z = to_z});
        if (from < 0 || to < 0 || from == to || !open_[from] || !open_[to]) {
          continue;
        }
        std::vector<Position> way = site.Find(
            terrain, {.x = from_x, .z = from_z}, {.x = to_x, .z = to_z});
        if (site.arrived()) {
          links_.push_back({.from = from,
                            .to = to,
                            .start = {.x = from_x, .z = from_z},
                            .length = site.length(),
                            .way = std::move(way)});
        }
      }
    }
  }
}

Place Paths::OpenBy(Place place) const {
  if (Open(place)) {
    return place;
  }
  Place closest = place;
  float least = std::numeric_limits<float>::max();
  for (const float down : {-kSquare, 0.0f, kSquare}) {
    for (const float across : {-kSquare, 0.0f, kSquare}) {
      const Place next{.x = place.x + across, .z = place.z + down};
      if (!Open(next)) {
        continue;
      }
      const Place middle = Middle(SquareOf(next));
      const float away = std::hypot(middle.x - place.x, middle.z - place.z);
      if (away < least) {
        least = away;
        closest = middle;
      }
    }
  }
  return closest;
}

int Paths::SquareOf(Place place) const {
  // Compare as floats, since a far position or NaN doesn't fit in an int.
  const float i = std::floor((place.x - corner_.x) / kSquare);
  const float j = std::floor((place.z - corner_.z) / kSquare);
  const auto size = static_cast<float>(size_);
  if (i >= 0.0f && j >= 0.0f && i < size && j < size) {
    return static_cast<int>(j) * size_ + static_cast<int>(i);
  }
  return -1;
}

Place Paths::Middle(int square) const {
  const int across = square % size_;
  const int down = square / size_;
  return {.x = corner_.x + (static_cast<float>(across) + 0.5f) * kSquare,
          .z = corner_.z + (static_cast<float>(down) + 0.5f) * kSquare};
}

Place Paths::Point(int point) const {
  constexpr float kStep = kSquare / 2.0f;
  const int across = point % points_;
  const int down = point / points_;
  return {.x = corner_.x + static_cast<float>(across) * kStep,
          .z = corner_.z + static_cast<float>(down) * kStep};
}

std::vector<Place> Paths::OutOf(Place from) const {
  constexpr float kStep = kSquare / 2.0f;
  const int i = static_cast<int>(std::floor((from.x - corner_.x) / kStep));
  const int j = static_cast<int>(std::floor((from.z - corner_.z) / kStep));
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

float Paths::Estimate(int square, const std::vector<End>& goals) const {
  float least = std::numeric_limits<float>::max();
  for (const End& goal : goals) {
    least = std::min(least, Estimate(square, goal.square) + goal.length);
  }
  return least;
}

std::vector<Place> Paths::Find(Place from, Place to, Swims swims,
                               std::span<const Shunned> shunned) {
  const std::vector<Position> way =
      Search({{.at = from}}, {{.at = to}}, {}, swims, shunned);
  std::vector<Place> places;
  places.reserve(way.size());
  for (const Position next : way) {
    places.push_back(PlaceOf(next));
  }
  // Without the rounding of a Position.
  if (arrived_) {
    places.back() = to;
  }
  return places;
}

std::vector<Position> Paths::Search(std::vector<End> starts,
                                    std::vector<End> goals,
                                    const std::vector<Link>& links, Swims swims,
                                    std::span<const Shunned> shunned) {
  const bool swum = swims == Swims::kYes;
  searched_ = 0;
  arrived_ = false;
  for (End& start : starts) {
    start.square = SquareOf(start.at);
  }
  for (End& end : goals) {
    end.square = SquareOf(end.at);
  }
  std::erase_if(starts, [](const End& start) { return start.square < 0; });
  std::erase_if(goals, [&](const End& end) {
    return end.square < 0 ||
           !(open_[end.square] || (swum && !lava_ && water_[end.square]));
  });
  if (starts.empty() || goals.empty()) {
    return {};
  }
  if (starts.size() == 1 && goals.size() == 1 &&
      (Clear(starts[0].at, goals[0].at, shunned) ||
       (swum && water_[starts[0].square] && water_[goals[0].square] &&
        ClearAfloat(starts[0].at, goals[0].at)))) {
    arrived_ = true;
    std::vector<Position> way = std::move(starts[0].way);
    way.push_back(PositionOf(goals[0].at));
    way.insert(way.end(), goals[0].way.begin(), goals[0].way.end());
    return way;
  }
  const auto passes = [&](int square, int next) {
    return open_[next] || (swum && water_[next] && (!lava_ || water_[square]));
  };
  ++search_;
  // No decrease-key. Outdated entries are skipped when popped.
  using Entry = std::pair<float, int>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> frontier;
  int nearest = -1;
  float nearest_left = std::numeric_limits<float>::max();
  for (End& start : starts) {
    if (!open_[start.square] && !(swum && water_[start.square])) {
      for (const Place step : OutOf(start.at)) {
        start.way.push_back(PositionOf(step));
        start.at = step;
      }
      start.square = SquareOf(start.at);
    }
    const int square = start.square;
    if (stamp_[square] == search_ && cost_[square] <= start.length) {
      continue;
    }
    stamp_[square] = search_;
    cost_[square] = start.length;
    came_from_[square] = -1;
    const float left = Estimate(square, goals);
    frontier.push({start.length + left, square});
    if (left < nearest_left) {
      nearest = square;
      nearest_left = left;
    }
  }
  const End* goal = nullptr;
  float shortest = std::numeric_limits<float>::max();
  while (!frontier.empty() && searched_ < kMostSearched) {
    const auto [estimate, square] = frontier.top();
    frontier.pop();
    if (estimate >= shortest) {
      break;
    }
    const float left = Estimate(square, goals);
    if (estimate > cost_[square] + left + 1e-3f) {
      continue;
    }
    ++searched_;
    if (left < nearest_left) {
      nearest = square;
      nearest_left = left;
    }
    for (const End& end : goals) {
      if (end.square == square && cost_[square] + end.length < shortest) {
        goal = &end;
        shortest = cost_[square] + end.length;
      }
    }
    if (goal != nullptr && goals.size() == 1) {
      break;
    }
    const auto reach = [&](int next, float cost) {
      if (stamp_[next] != search_ || cost < cost_[next]) {
        stamp_[next] = search_;
        cost_[next] = cost;
        came_from_[next] = square;
        frontier.push({cost + Estimate(next, goals), next});
      }
    };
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
        reach(next, cost_[square] +
                        (diagonal ? kDiagonal : 1.0f) * kSquare *
                            (open_[next] ? 1.0f : kSwimCost) *
                            (Within(shunned, Middle(next)) ? kShunned : 1.0f));
      }
    }
    for (const Link& link : links) {
      if (link.from == square) {
        reach(link.to, cost_[square] + link.length);
      }
    }
  }
  arrived_ = goal != nullptr;
  // Runs on the ground, back from the goal, with the links between them.
  std::vector<int> squares;
  for (int square = arrived_ ? goal->square : nearest; square >= 0;
       square = came_from_[square]) {
    squares.push_back(square);
  }
  std::ranges::reverse(squares);
  const End& start = *std::ranges::min_element(starts, {}, [&](const End& end) {
    return end.square == squares.front() ? end.length
                                         : std::numeric_limits<float>::max();
  });
  std::vector<Position> way = start.way;
  Place at = start.at;
  std::vector<Place> run;
  const auto walk = [&] {
    for (const Place next : Straighten(at, run, shunned)) {
      way.push_back(PositionOf(next));
    }
    run.clear();
  };
  for (std::size_t k = 1; k < squares.size(); ++k) {
    const auto link = std::ranges::find_if(links, [&](const Link& over) {
      return over.from == squares[k - 1] && over.to == squares[k];
    });
    if (link == links.end()) {
      run.push_back(Middle(squares[k]));
      continue;
    }
    if (run.empty()) {
      run.push_back(link->start);
    }
    run.back() = link->start;
    walk();
    way.insert(way.end(), link->way.begin(), link->way.end());
    at = PlaceOf(way.back());
  }
  if (arrived_) {
    run.push_back(goal->at);
  }
  walk();
  if (arrived_) {
    way.insert(way.end(), goal->way.begin(), goal->way.end());
  }
  return way;
}

std::vector<Paths::End> Paths::EndsOf(const Terrain& terrain, Position at,
                                      bool leaving, Swims swims) {
  std::vector<End> ends;
  const bool afloat = swims == Swims::kYes && !lava_ && Wet(PlaceOf(at));
  if (at.storey == 0 && (leaving || afloat || Open(PlaceOf(at)))) {
    ends.push_back({.at = PlaceOf(at)});
  }
  for (std::size_t k = 0; k < storeys_.size(); ++k) {
    if (!storeys_[k].Has(at)) {
      continue;
    }
    for (const Place& gate : gates_[k]) {
      if (!Open(gate)) {
        continue;
      }
      std::vector<Position> way =
          leaving ? storeys_[k].Find(terrain, at, PositionOf(gate))
                  : storeys_[k].Find(terrain, PositionOf(gate), at);
      if (storeys_[k].arrived()) {
        ends.push_back({.at = gate,
                        .length = storeys_[k].length(),
                        .way = std::move(way)});
      }
    }
  }
  return ends;
}

std::vector<Position> Paths::Route(const Terrain& terrain, Position from,
                                   Position to, Swims swims,
                                   std::span<const Shunned> shunned) {
  if (storeys_.empty()) {
    return Positions(Find(PlaceOf(from), PlaceOf(to), swims, shunned));
  }
  const bool afloat = (from.storey == 0 && Wet(PlaceOf(from))) ||
                      (to.storey == 0 && Wet(PlaceOf(to)));
  std::vector<Position> closest;
  for (StoreyPaths& site : storeys_) {
    if (!afloat && site.Has(from) && site.Has(to)) {
      std::vector<Position> way = site.Find(terrain, from, to);
      if (site.arrived()) {
        return way;
      }
      if (closest.empty()) {
        closest = std::move(way);
      }
    }
  }
  const bool among = Among(terrain, from) || Among(terrain, to);
  if (from.storey == 0 && to.storey == 0) {
    std::vector<Position> way = Search(
        {{.at = PlaceOf(from)}}, {{.at = PlaceOf(to)}}, links_, swims, shunned);
    if (arrived_ || !among) {
      return way;
    }
    if (closest.empty()) {
      closest = std::move(way);
    }
  }
  std::vector<Position> way =
      Search(EndsOf(terrain, from, true, swims),
             EndsOf(terrain, to, false, swims), links_, swims, shunned);
  return arrived_ ? way : closest;
}

bool Paths::Straight(const Terrain& terrain, Position from, Position to) const {
  if (storeys_.empty() || (!Among(terrain, from) && !Among(terrain, to))) {
    return Clear(PlaceOf(from), PlaceOf(to));
  }
  return StraightWalk(terrain, from, to);
}

bool Paths::Stands(const Terrain& terrain, Position at) const {
  if (storeys_.empty() || !Among(terrain, at)) {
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
