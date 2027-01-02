#include "common/terrain/paths.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>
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

// A search for the way to another tile goes out along all the shores on it.
// Meters up to which it finds one.
constexpr float kOneSearch = 128.0f;

constexpr float kDiagonal = std::numbers::sqrt2_v<float>;

bool Among(const WorldGround& ground, Position at) {
  const Storeys* storeys = ground.At(at).storeys();
  return storeys != nullptr && storeys->Has(at.x.metres(), at.z.metres());
}

int SquaresIn(float metres) {
  return static_cast<int>(std::ceil(metres / Paths::kSquare));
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

}  // namespace

Paths::Paths(const WorldGround& ground)
    : across_(SquaresIn(2.0f * ground.tiles().front().half_size())),
      down_(static_cast<int>(ground.tiles().size()) * across_),
      corner_(ground.tiles().front().corner()),
      points_across_(2 * across_ + 1),
      points_down_(2 * down_ + 1) {
  const int squares = across_ * down_;
  walkable_.resize(points_across_ * points_down_);
  for (int point = 0; point < points_across_ * points_down_; ++point) {
    const Place at = Point(point);
    walkable_[point] = ground.At(at.x, at.z).Walkable(at.x, at.z);
  }
  // A square is open if the nine points on it are walkable.
  open_.resize(squares);
  water_.resize(squares);
  // Up to four squares share a point.
  std::vector<std::optional<bool>> afloat(walkable_.size());
  const auto floats = [&](int point) {
    if (!afloat[point]) {
      const Place at = Point(point);
      const Terrain& tile = ground.At(at.x, at.z);
      afloat[point] = tile.Passable(at.x, at.z, Terrain::kAnyDepth,
                                    tile.Rest({.x = at.x, .z = at.z}));
    }
    return *afloat[point];
  };
  const Place outer = ground.middle();
  for (int square = 0; square < squares; ++square) {
    const int corner =
        2 * (square / across_) * points_across_ + 2 * (square % across_);
    const auto all = [&](const auto& passes) {
      for (int down = 0; down < 3; ++down) {
        for (int across = 0; across < 3; ++across) {
          if (!passes(corner + down * points_across_ + across)) {
            return false;
          }
        }
      }
      return true;
    };
    open_[square] = all([&](int point) { return walkable_[point]; });
    const Place middle = Middle(square);
    const SwimRules& liquid = ground.At(middle.x, middle.z).shape().liquid;
    if (square % across_ == 0) {
      lava_.push_back(liquid.lava());
    }
    if (!open_[square] && liquid.floats > 0.0f &&
        std::abs(middle.x - outer.x) < ground.reach_x() - liquid.current_from &&
        std::abs(middle.z - outer.z) < ground.reach_z() - liquid.current_from) {
      water_[square] = all(floats);
    }
  }
  cost_.resize(squares);
  came_from_.resize(squares);
  stamp_.assign(squares, 0);
  for (std::size_t tile = 0; tile < ground.tiles().size(); ++tile) {
    LinkSites(ground.tiles()[tile], tile);
  }
  for (std::size_t tile = 1; tile < ground.tiles().size(); ++tile) {
    const Seam& seam = ground.tiles()[tile].shape().join.seams.front();
    crossings_.push_back(OpenBy(*std::ranges::min_element(
        seam.neck.line, {},
        [&seam](const Place& at) { return std::abs(at.z - seam.z); })));
  }
}

void Paths::LinkSites(const Terrain& terrain, std::size_t tile) {
  if (terrain.storeys() == nullptr) {
    return;
  }
  const std::vector<Storeys::Site>& sites = terrain.storeys()->sites();
  for (std::size_t k = 0; k < sites.size(); ++k) {
    StoreyPaths& site = storeys_.emplace_back(terrain, static_cast<int>(k));
    tile_of_.push_back(tile);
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
  if (i >= 0.0f && j >= 0.0f && i < static_cast<float>(across_) &&
      j < static_cast<float>(down_)) {
    return static_cast<int>(j) * across_ + static_cast<int>(i);
  }
  return -1;
}

Place Paths::Middle(int square) const {
  const int across = square % across_;
  const int down = square / across_;
  return {.x = corner_.x + (static_cast<float>(across) + 0.5f) * kSquare,
          .z = corner_.z + (static_cast<float>(down) + 0.5f) * kSquare};
}

Place Paths::Point(int point) const {
  constexpr float kStep = kSquare / 2.0f;
  const int across = point % points_across_;
  const int down = point / points_across_;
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
    const int point = (j + dj) * points_across_ + i + di;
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
      const int across = point % points_across_;
      const int down = point / points_across_;
      if (across % 2 == 1 && down % 2 == 1 &&
          open_[down / 2 * across_ + across / 2]) {
        std::vector<Place> way;
        for (int at = point; at != -1; at = came_from.at(at)) {
          way.push_back(Point(at));
        }
        std::ranges::reverse(way);
        return way;
      }
      for (const auto& [di, dj] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const int next = (down + dj) * points_across_ + across + di;
        if (across + di >= 0 && across + di < points_across_ &&
            down + dj >= 0 && down + dj < points_down_ && walkable_[next] &&
            came_from.try_emplace(next, point).second) {
          next_edge.push_back(next);
        }
      }
    }
    edge = std::move(next_edge);
  }
  return {};
}

void Paths::LeadInto(End& goal) const {
  std::vector<Place> steps = OutOf(goal.at);
  if (steps.empty()) {
    return;
  }
  steps.insert(steps.begin(), goal.at);
  std::ranges::reverse(steps);
  goal.at = steps.front();
  goal.square = SquareOf(goal.at);
  goal.way.reserve(steps.size() - 1);
  for (std::size_t k = 1; k < steps.size(); ++k) {
    goal.length +=
        std::hypot(steps[k].x - steps[k - 1].x, steps[k].z - steps[k - 1].z);
    goal.way.push_back(PositionOf(steps[k]));
  }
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
  const int square_down = square / across_;
  const int goal_down = goal / across_;
  const auto across =
      static_cast<float>(std::abs(square % across_ - goal % across_));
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

template <typename Visit>
void Paths::EachNext(int square, bool swum, std::span<const Shunned> shunned,
                     const Visit& visit) const {
  const auto passes = [&](int next) {
    return open_[next] ||
           (swum && water_[next] && (!Burns(next) || water_[square]));
  };
  const int i = square % across_;
  const int j = square / across_;
  for (int dj = -1; dj <= 1; ++dj) {
    for (int di = -1; di <= 1; ++di) {
      const int ni = i + di;
      const int nj = j + dj;
      if ((di == 0 && dj == 0) || ni < 0 || nj < 0 || ni >= across_ ||
          nj >= down_) {
        continue;
      }
      const int next = nj * across_ + ni;
      // A diagonal step needs both adjacent squares open.
      const bool diagonal = di != 0 && dj != 0;
      if (!passes(next) || (diagonal && (!passes(j * across_ + ni) ||
                                         !passes(nj * across_ + i)))) {
        continue;
      }
      visit(next, (diagonal ? kDiagonal : 1.0f) * kSquare *
                      (open_[next] ? 1.0f : kSwimCost) *
                      (Within(shunned, Middle(next)) ? kShunned : 1.0f));
    }
  }
}

std::vector<int> Paths::SquaresTo(int square) const {
  std::vector<int> squares;
  for (; square >= 0; square = came_from_[square]) {
    squares.push_back(square);
  }
  std::ranges::reverse(squares);
  return squares;
}

std::vector<Position> Paths::WayOver(const std::vector<int>& squares,
                                     const End& start, const End* goal,
                                     const std::vector<Link>& links,
                                     std::span<const Shunned> shunned) const {
  std::vector<Position> way = start.way;
  Place at = start.at;
  // Squares on the ground since the last link.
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
  if (goal != nullptr) {
    run.push_back(goal->at);
  }
  walk();
  if (goal != nullptr) {
    way.insert(way.end(), goal->way.begin(), goal->way.end());
  }
  return way;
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
    if (end.square >= 0 && !open_[end.square] && !water_[end.square]) {
      LeadInto(end);
    }
  }
  std::erase_if(starts, [](const End& start) { return start.square < 0; });
  std::erase_if(goals, [&](const End& end) {
    return end.square < 0 ||
           !(open_[end.square] ||
             (swum && !Burns(end.square) && water_[end.square]));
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
    EachNext(square, swum, shunned,
             [&](int next, float cost) { reach(next, cost_[square] + cost); });
    for (const Link& link : links) {
      if (link.from == square) {
        reach(link.to, cost_[square] + link.length);
      }
    }
  }
  arrived_ = goal != nullptr;
  const std::vector<int> squares = SquaresTo(arrived_ ? goal->square : nearest);
  const End& start = *std::ranges::min_element(starts, {}, [&](const End& end) {
    return end.square == squares.front() ? end.length
                                         : std::numeric_limits<float>::max();
  });
  return WayOver(squares, start, goal, links, shunned);
}

std::vector<Paths::End> Paths::EndsOf(const WorldGround& ground, Position at,
                                      bool leaving) {
  std::vector<End> ends;
  if (leaving ? at.storey == 0 : EndsAt(ground, at)) {
    ends.push_back({.at = PlaceOf(at)});
  }
  for (std::size_t k = 0; k < storeys_.size(); ++k) {
    if (!storeys_[k].Has(at)) {
      continue;
    }
    const Terrain& terrain = ground.tiles()[tile_of_[k]];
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

bool Paths::EndsAt(const WorldGround& ground, Position at) const {
  const Place place = PlaceOf(at);
  return at.storey == 0 &&
         (Open(place) || Wet(place) || ground.At(at).Walkable(at));
}

bool Paths::StraightByAGap(const WorldGround& ground, Position from,
                           Position to,
                           std::span<const Shunned> shunned) const {
  const auto narrow = [this](Place at) { return !Open(at) && !Wet(at); };
  return (narrow(PlaceOf(from)) || narrow(PlaceOf(to))) &&
         StraightWalk(ground, from, to) &&
         Along(PlaceOf(from), PlaceOf(to),
               [shunned](Place at) { return !Within(shunned, at); });
}

std::vector<Position> Paths::Route(const WorldGround& ground, Position from,
                                   Position to, Swims swims,
                                   std::span<const Shunned> shunned) {
  const std::size_t first = ground.IndexAt(from.x.metres(), from.z.metres());
  const std::size_t last = ground.IndexAt(to.x.metres(), to.z.metres());
  if (first == last || std::hypot(to.x - from.x, to.z - from.z) <= kOneSearch) {
    std::vector<Position> way = Leg(ground, from, to, swims, shunned);
    if (arrived_ || first == last) {
      return way;
    }
  }
  std::vector<Position> way;
  Position at = from;
  const auto go = [&](Position next) {
    const std::vector<Position> leg = Leg(ground, at, next, swims, shunned);
    way.insert(way.end(), leg.begin(), leg.end());
    at = next;
    return arrived_;
  };
  std::size_t tile = first;
  while (tile < last && go(PositionOf(crossings_[tile]))) {
    ++tile;
  }
  while (tile > last && go(PositionOf(crossings_[tile - 1]))) {
    --tile;
  }
  if (tile == last) {
    go(to);
  }
  return way;
}

std::vector<Position> Paths::Leg(const WorldGround& ground, Position from,
                                 Position to, Swims swims,
                                 std::span<const Shunned> shunned) {
  if (StraightByAGap(ground, from, to, shunned)) {
    arrived_ = true;
    return {to};
  }
  std::vector<End> goals;
  if (EndsAt(ground, to)) {
    goals.push_back({.at = PlaceOf(to)});
  }
  if (storeys_.empty()) {
    return Search({{.at = PlaceOf(from)}}, std::move(goals), links_, swims,
                  shunned);
  }
  const bool afloat = (from.storey == 0 && Wet(PlaceOf(from))) ||
                      (to.storey == 0 && Wet(PlaceOf(to)));
  std::vector<Position> closest;
  for (std::size_t k = 0; k < storeys_.size(); ++k) {
    StoreyPaths& site = storeys_[k];
    if (!afloat && site.Has(from) && site.Has(to)) {
      std::vector<Position> way =
          site.Find(ground.tiles()[tile_of_[k]], from, to);
      if (site.arrived()) {
        arrived_ = true;
        return way;
      }
      if (closest.empty()) {
        closest = std::move(way);
      }
    }
  }
  const bool among = Among(ground, from) || Among(ground, to);
  if (from.storey == 0 && to.storey == 0) {
    std::vector<Position> way = Search(
        {{.at = PlaceOf(from)}}, std::move(goals), links_, swims, shunned);
    if (arrived_ || !among) {
      return way;
    }
    if (closest.empty()) {
      closest = std::move(way);
    }
  }
  std::vector<Position> way =
      Search(EndsOf(ground, from, true), EndsOf(ground, to, false), links_,
             swims, shunned);
  return arrived_ ? way : closest;
}

bool Paths::Straight(const WorldGround& ground, Position from,
                     Position to) const {
  if (storeys_.empty() || (!Among(ground, from) && !Among(ground, to))) {
    return Clear(PlaceOf(from), PlaceOf(to));
  }
  return StraightWalk(ground, from, to);
}

bool Paths::Stands(const WorldGround& ground, Position at) const {
  if (storeys_.empty() || !Among(ground, at)) {
    return at.storey == 0 && Open(PlaceOf(at));
  }
  return ground.At(at).Walkable(at);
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
