#include "client/scenery/room_walls.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// In meters. A line of corners this close to an opening would leave slivers.
constexpr float kApart = 0.07f;
constexpr float kSame = 1e-4f;

// In meters, the panels of a sheet.
constexpr float kPanel = 1.0f;
constexpr float kRow = 0.9f;

bool Meets(const WallOpening& opening, float u) {
  return u >= opening.hole.left - kSame && u <= opening.hole.right + kSame;
}

std::vector<float> Panels(float half) {
  const int count =
      std::max(1, static_cast<int>(std::ceil(2.0f * half / kPanel)));
  std::vector<float> across;
  across.reserve(count + 1);
  for (int k = 0; k < count; ++k) {
    across.push_back(-half + 2.0f * half * static_cast<float>(k) /
                                 static_cast<float>(count));
  }
  across.push_back(half);
  return across;
}

std::vector<float> Between(const std::vector<float>& stops, float low,
                           float high) {
  std::vector<float> between;
  std::ranges::copy_if(stops, std::back_inserter(between), [&](float y) {
    return y >= low - kSame && y <= high + kSame;
  });
  return between;
}

std::vector<Vector2> OutlineOf(const WallOpening& opening) {
  const std::vector<float> lines = opening.Lines();
  std::vector<Vector2> outline;
  outline.reserve(2 * lines.size());
  for (const float u : lines) {
    outline.push_back({u, opening.hole.low});
  }
  for (std::size_t k = lines.size(); k-- > 0;) {
    outline.push_back({lines[k], opening.Top(lines[k])});
  }
  return outline;
}

Vector2 MiddleOf(const WallOpening& opening) {
  return {(opening.hole.left + opening.hole.right) / 2.0f,
          (opening.hole.low + opening.hole.high) / 2.0f};
}

void AddLining(std::vector<Face>& faces, const RoomWall& wall,
               const WallOpening& opening, float deep) {
  const std::vector<Vector2> outline = OutlineOf(opening);
  const Vector2 middle = MiddleOf(opening);
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 a = outline[k];
    const Vector2 b = outline[(k + 1) % outline.size()];
    if (Vector2Distance(a, b) < kSame) {
      continue;
    }
    const Vector2 past = Vector2Subtract(Vector2Add(a, b), middle);
    const Vector3 behind = wall.at(past.x, past.y, -deep / 2.0f);
    const bool sill = a.y == opening.hole.low && b.y == opening.hole.low;
    const Color own = Shade(opening.lining, sill ? 1.12f : 0.94f);
    AddFacing(faces, wall.at(a.x, a.y, 0.0f), wall.at(b.x, b.y, 0.0f),
              wall.at(b.x, b.y, -deep), behind, own);
    AddFacing(faces, wall.at(a.x, a.y, 0.0f), wall.at(b.x, b.y, -deep),
              wall.at(a.x, a.y, -deep), behind, own);
  }
}

}  // namespace

float WallOpening::Top(float u) const {
  const float half = (hole.right - hole.left) / 2.0f;
  if (rise <= 0.0f || half <= 0.0f) {
    return hole.high;
  }
  const float share =
      std::clamp((u - (hole.left + hole.right) / 2.0f) / half, -1.0f, 1.0f);
  const float turn = std::acos(-share) / PI * static_cast<float>(segments);
  const float before = std::floor(turn + 1e-3f);
  const auto corner = [&](float k) {
    const float at = PI * std::min(k / static_cast<float>(segments), 1.0f);
    return Vector2{-std::cos(at), std::sin(at)};
  };
  const Vector2 a = corner(before);
  const Vector2 b = corner(before + 1.0f);
  const float along = b.x - a.x > 1e-5f
                          ? std::clamp((share - a.x) / (b.x - a.x), 0.0f, 1.0f)
                          : 0.0f;
  return hole.high + rise * std::lerp(a.y, b.y, along);
}

std::vector<float> WallOpening::Lines() const {
  const float middle = (hole.left + hole.right) / 2.0f;
  const float half = (hole.right - hole.left) / 2.0f;
  const int count = rise > 0.0f
                        ? segments
                        : std::max(1, static_cast<int>(std::ceil(2.0f * half)));
  std::vector<float> lines = {hole.left};
  for (int k = 1; k < count; ++k) {
    const float share = static_cast<float>(k) / static_cast<float>(count);
    lines.push_back(rise > 0.0f ? middle - half * std::cos(PI * share)
                                : std::lerp(hole.left, hole.right, share));
  }
  lines.push_back(hole.right);
  return lines;
}

WallSheet::WallSheet(const RoomWall& wall, std::span<const float> across,
                     const Height& low, const Height& high, bool rows)
    : wall_(wall) {
  for (const WallOpening& opening : wall.openings) {
    const float middle = MiddleOf(opening).x;
    if (opening.hole.low >= low(middle) - kSame &&
        opening.Top(middle) <= high(middle) + kSame) {
      openings_.push_back(&opening);
    }
  }
  std::ranges::sort(openings_, {}, [](const WallOpening* opening) {
    return opening->hole.low;
  });
  std::vector<float> places;
  for (std::size_t k = 0; k < across.size(); ++k) {
    const bool end = k == 0 || k + 1 == across.size();
    if (end || std::ranges::none_of(openings_, [&](const WallOpening* opening) {
          return across[k] > opening->hole.left - kApart &&
                 across[k] < opening->hole.right + kApart;
        })) {
      places.push_back(across[k]);
    }
  }
  for (const WallOpening* opening : openings_) {
    std::ranges::copy(opening->Lines(), std::back_inserter(places));
  }
  std::ranges::sort(places);
  const auto twice = std::ranges::unique(
      places, [](float a, float b) { return std::abs(a - b) < kSame; });
  places.erase(twice.begin(), twice.end());
  lines_.reserve(places.size());
  for (const float u : places) {
    Line line{.u = u, .stops = {low(u), high(u)}};
    const float foot = line.stops[0];
    const float tall = line.stops[1] - foot;
    const int count =
        rows ? std::max(1, static_cast<int>(std::ceil(tall / kRow))) : 1;
    for (int row = 1; row < count; ++row) {
      const float y =
          foot + tall * static_cast<float>(row) / static_cast<float>(count);
      if (std::ranges::none_of(openings_, [&](const WallOpening* opening) {
            return Meets(*opening, u) && y > opening->hole.low - kApart &&
                   y < opening->Top(u) + kApart;
          })) {
        line.stops.push_back(y);
      }
    }
    for (const WallOpening* opening : openings_) {
      if (Meets(*opening, u)) {
        line.stops.push_back(opening->hole.low);
        line.stops.push_back(opening->Top(u));
      }
    }
    std::ranges::sort(line.stops);
    lines_.push_back(std::move(line));
  }
}

std::vector<float> WallSheet::Across() const {
  std::vector<float> across;
  across.reserve(lines_.size());
  for (const Line& line : lines_) {
    across.push_back(line.u);
  }
  return across;
}

void WallSheet::AddTo(std::vector<Face>& faces, float off, float facing,
                      const PanelPaint& paint) const {
  const float from = lines_.front().u;
  const float length = lines_.back().u - from;
  const float panel = length / std::max(1.0f, std::ceil(length / kPanel));
  const auto place = [&](Vector2 on) { return wall_.at(on.x, on.y, off); };
  const auto add = [&](Vector2 a, Vector2 b, Vector2 c) {
    const Vector2 middle =
        Vector2Scale(Vector2Add(Vector2Add(a, b), c), 1.0f / 3.0f);
    const float left = from + panel * std::floor((middle.x - from) / panel);
    AddFacing(faces, place(a), place(b), place(c),
              wall_.at(middle.x, middle.y, off - facing),
              paint(left, middle.y));
  };
  // Up between two lines, whose corners needn't be at the same heights.
  const auto fill = [&](const Line& left, float left_low, float left_high,
                        const Line& right, float right_low, float right_high) {
    const std::vector<float> a = Between(left.stops, left_low, left_high);
    const std::vector<float> b = Between(right.stops, right_low, right_high);
    std::size_t i = 0;
    std::size_t j = 0;
    while (i + 1 < a.size() || j + 1 < b.size()) {
      const bool by_left =
          j + 1 >= b.size() || (i + 1 < a.size() && a[i + 1] <= b[j + 1]);
      add({left.u, a[i]}, {right.u, b[j]},
          by_left ? Vector2{left.u, a[i + 1]} : Vector2{right.u, b[j + 1]});
      ++(by_left ? i : j);
    }
  };
  for (std::size_t k = 0; k + 1 < lines_.size(); ++k) {
    const Line& left = lines_[k];
    const Line& right = lines_[k + 1];
    float left_low = left.stops.front();
    float right_low = right.stops.front();
    for (const WallOpening* opening : openings_) {
      if (Meets(*opening, left.u) && Meets(*opening, right.u)) {
        fill(left, left_low, opening->hole.low, right, right_low,
             opening->hole.low);
        left_low = opening->Top(left.u);
        right_low = opening->Top(right.u);
      }
    }
    fill(left, left_low, left.stops.back(), right, right_low,
         right.stops.back());
  }
}

RoomShell::RoomShell(std::span<const RoomWall> walls, bool inside, float low,
                     float high)
    : walls_(walls), inside_(inside), low_(low), high_(high) {
  sheets_.reserve(walls.size());
  for (const RoomWall& wall : walls) {
    sheets_.emplace_back(
        wall, Panels(inside ? wall.inner : wall.half),
        [low](float) { return low; }, [high](float) { return high; }, true);
  }
}

void RoomShell::AddWall(std::vector<Face>& faces, int wall,
                        const PanelPaint& paint) const {
  const RoomWall& own = walls_[wall];
  sheets_[wall].AddTo(faces, inside_ ? -own.thick : 0.0f,
                      inside_ ? -1.0f : 1.0f, paint);
  if (!inside_) {
    return;
  }
  for (const WallOpening& opening : own.openings) {
    if (opening.hole.low >= low_ && opening.hole.high <= high_) {
      AddLining(faces, own, opening, own.thick);
    }
  }
}

void RoomShell::AddFloor(std::vector<Face>& faces, Color color) const {
  AddCap(faces, low_, color);
}

void RoomShell::AddCeiling(std::vector<Face>& faces, Color color) const {
  AddCap(faces, high_, color);
}

void RoomShell::AddCap(std::vector<Face>& faces, float y, Color color) const {
  std::vector<Vector3> round;
  for (std::size_t k = 0; k < walls_.size(); ++k) {
    const std::vector<float> across = sheets_[k].Across();
    for (std::size_t i = 0; i + 1 < across.size(); ++i) {
      round.push_back(
          walls_[k].at(across[i], y, inside_ ? -walls_[k].thick : 0.0f));
    }
  }
  Vector3 middle{};
  for (const Vector3& corner : round) {
    middle = Vector3Add(middle, corner);
  }
  middle = Vector3Scale(middle, 1.0f / static_cast<float>(round.size()));
  const bool up = (y == high_) != inside_;
  const Vector3 behind = Vector3Add(middle, {0.0f, up ? -10.0f : 10.0f, 0.0f});
  for (std::size_t k = 0; k < round.size(); ++k) {
    AddFacing(faces, middle, round[k], round[(k + 1) % round.size()], behind,
              color);
  }
}

void AddNiche(std::vector<Face>& faces, const RoomWall& wall,
              const WallOpening& opening, float deep, Color back) {
  AddLining(faces, wall, opening, deep);
  const std::vector<Vector2> outline = OutlineOf(opening);
  const Vector2 middle = MiddleOf(opening);
  const Vector3 behind = wall.at(middle.x, middle.y, -deep - 1.0f);
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 a = outline[k];
    const Vector2 b = outline[(k + 1) % outline.size()];
    if (Vector2Distance(a, b) >= kSame) {
      AddFacing(faces, wall.at(middle.x, middle.y, -deep),
                wall.at(a.x, a.y, -deep), wall.at(b.x, b.y, -deep), behind,
                back);
    }
  }
}

}  // namespace nanommo
