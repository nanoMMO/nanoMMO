#include "client/scenery/paving.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/content/crossing.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr uint32_t kSeed = 7300;

// Share of the width that a lane has lost where it ends.
constexpr float kNarrows = 0.6f;

Vector2 Bent(Vector2 before, Vector2 from, Vector2 to, Vector2 after,
             float share) {
  const float t = share;
  const auto axis = [t](float a, float b, float c, float d) {
    return 0.5f * (2.0f * b + (c - a) * t +
                   (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                   (3.0f * b - a - 3.0f * c + d) * t * t * t);
  };
  return {axis(before.x, from.x, to.x, after.x),
          axis(before.y, from.y, to.y, after.y)};
}

class TownBed : public CobbleBed {
 public:
  TownBed(const Terrain& terrain, float snow)
      : terrain_(terrain), snow_(snow) {}

  float Height(float x, float z) const override {
    return terrain_.Height(x, z);
  }

  // Under a building's footprint nobody sees it.
  bool Covered(Vector2 at) const override {
    return std::ranges::any_of(
        terrain_.footprints(), [&](const Footprint& footprint) {
          if (footprint.clear) {
            return false;
          }
          const float dx = at.x - footprint.x;
          const float dz = at.y - footprint.z;
          if (footprint.round) {
            return std::hypot(dx, dz) < footprint.half_x - 0.2f;
          }
          const float across =
              dx * std::cos(footprint.yaw) + dz * std::sin(footprint.yaw);
          const float ahead =
              dx * std::sin(footprint.yaw) - dz * std::cos(footprint.yaw);
          return std::abs(across) < footprint.half_x - 0.2f &&
                 std::abs(ahead) < footprint.half_z - 0.2f;
        });
  }

  bool Snowed(Vector2 at, float edge) const override {
    if (snow_ <= 0.0f) {
      return false;
    }
    const LocalPlace place = terrain_.Local(at.x, at.y);
    return Noise(kSeed + 5, 0.55f * place.x, 0.55f * place.z) >
           1.15f - 1.1f * snow_ + 0.55f * std::min(edge, 2.2f);
  }

 private:
  const Terrain& terrain_;
  float snow_;
};

class Mason {
 public:
  Mason(const CobbleBed& bed, const world::Paving& paving, const Paved& paved)
      : bed_(bed),
        paved_(paved),
        cobble_(paving.cobble()),
        stone_(ColorOf(paving.stone())),
        joint_(ColorOf(paving.joint())) {}

  std::vector<Raised> Lay() {
    for (std::size_t k = 0; k < paved_.squares().size(); ++k) {
      Rings(k);
    }
    for (std::size_t k = 0; k < paved_.lanes().size(); ++k) {
      Rows(k);
    }
    std::vector<Raised> laid;
    laid.reserve(patches_.size());
    for (auto& [cell, raised] : patches_) {
      laid.push_back(std::move(raised));
    }
    return laid;
  }

 private:
  BuiltParts& PatchAt(Vector2 at) {
    const std::pair<int, int> cell = {
        static_cast<int>(std::floor(at.x / kPatch)),
        static_cast<int>(std::floor(at.y / kPatch))};
    Raised& raised = patches_[cell];
    raised.at = {(static_cast<float>(cell.first) + 0.5f) * kPatch, 0.0f,
                 (static_cast<float>(cell.second) + 0.5f) * kPatch};
    raised.at.y = bed_.Height(raised.at.x, raised.at.z);
    return raised.parts;
  }

  Vector3 Over(Vector2 at, float lift) const {
    return {at.x, bed_.Height(at.x, at.y) + lift, at.y};
  }

  // A quarter of the way in from the corners it's as wide as it gets.
  void Cobble(const std::array<Vector2, 4>& corners, int i, float worn,
              float shade) {
    const Vector2 middle = {
        (corners[0].x + corners[1].x + corners[2].x + corners[3].x) / 4.0f,
        (corners[0].y + corners[1].y + corners[2].y + corners[3].y) / 4.0f};
    const float edge = paved_.Inside(middle.x, middle.y);
    const float frayed = paved_.Frayed(middle.x, middle.y);
    if ((edge < 0.45f && Roll(kSeed, i, 1) > 0.55f + edge) ||
        Roll(kSeed, i, 30) < 0.95f * frayed) {
      return;
    }
    if (bed_.Covered(middle)) {
      return;
    }
    constexpr int kCorners = 6;
    std::array<Vector3, kCorners> foot;
    std::array<Vector3, kCorners> rim;
    const float gap = 0.93f - 0.25f * frayed * Roll(kSeed, i, 31);
    const float tilt_x = 0.07f * (Roll(kSeed, i, 2) - 0.5f);
    const float tilt_z = 0.07f * (Roll(kSeed, i, 3) - 0.5f);
    // Meters. Some stones stand proud and some have settled.
    const float roll = Roll(kSeed, i, 4);
    const float high = roll > 0.86f   ? 0.024f
                       : roll < 0.18f ? -0.036f
                                      : -0.018f + 0.022f * roll;
    const float sunk = high - (edge < 0.4f ? 0.015f : 0.0f) + 0.02f * frayed;
    const CobbleCut cut = bed_.Cut();
    const std::array<Vector2, kCorners> shape = {
        Vector2{0.0f, 0.5f},        {cut.corners, 0.0f},
        {1.0f - cut.corners, 0.0f}, {1.0f, 0.5f},
        {1.0f - cut.corners, 1.0f}, {cut.corners, 1.0f}};
    for (int k = 0; k < kCorners; ++k) {
      const float u =
          shape[k].x + (shape[k].x > 0.3f && shape[k].x < 0.9f
                            ? 0.0f
                            : 0.12f * (Roll(kSeed, i, 10 + k) - 0.5f));
      const float v = shape[k].y;
      const Vector2 low = Vector2Lerp(corners[0], corners[1], u);
      const Vector2 far = Vector2Lerp(corners[3], corners[2], u);
      const Vector2 at = Vector2Lerp(low, far, v);
      const float lean = tilt_x * (u - 0.5f) + tilt_z * (v - 0.5f);
      foot[k] = Over(Vector2Lerp(middle, at, gap), sunk - 0.045f);
      rim[k] = Over(Vector2Lerp(middle, at, cut.top * gap), sunk + lean);
    }
    Color own = Shade(bed_.StoneAt(middle, stone_),
                      shade * (0.87f + 0.22f * Roll(kSeed, i, 5)));
    const float tint = Roll(kSeed, i, 6);
    if (tint < 0.16f) {
      own = ColorLerp(own, {148, 118, 92, 255}, 0.3f);
    } else if (tint > 0.88f) {
      own = ColorLerp(own, {96, 104, 122, 255}, 0.35f);
    }
    // Feet polish the middle of a street, and moss takes the edges.
    own = Shade(own, (1.0f + 0.1f * worn) * (1.0f + 3.0f * high));
    if (Roll(kSeed, i, 7) <
        std::max(0.5f - 0.6f * edge + 0.3f * frayed, bed_.Moss(middle))) {
      own = ColorLerp(own, {104, 122, 74, 255}, 0.45f);
    }
    if (Roll(kSeed, i, 8) < 0.8f && bed_.Snowed(middle, edge)) {
      own = Shade(kSnowWhite, 0.9f + 0.08f * Roll(kSeed, i, 9));
    }
    BuiltParts& parts = PatchAt(middle);
    const Vector3 up = {0.0f, 1.0f, 0.0f};
    for (int k = 1; k + 1 < kCorners; ++k) {
      Vector3 a = rim[0];
      Vector3 b = rim[k];
      Vector3 c = rim[k + 1];
      if (Vector3DotProduct(FaceNormal(a, b, c), up) < 0.0f) {
        std::swap(b, c);
      }
      parts.fine.push_back({a, b, c, own});
    }
    const Color side = Shade(own, 0.84f);
    for (int k = 0; k < kCorners; ++k) {
      const int next = (k + 1) % kCorners;
      Vector3 a = foot[k];
      Vector3 b = foot[next];
      if (Vector3DotProduct(FaceNormal(a, b, rim[k]), up) < 0.0f) {
        parts.fine.push_back({b, a, rim[k], side});
        parts.fine.push_back({b, rim[k], rim[next], side});
      } else {
        parts.fine.push_back({a, b, rim[k], side});
        parts.fine.push_back({b, rim[next], rim[k], side});
      }
    }
  }

  // A part of the bed, `under` meters below the tops of the cobbles.
  void Bed(const std::array<Vector2, 4>& corners, float under, int i) {
    const Vector2 middle = {(corners[0].x + corners[2].x) / 2.0f,
                            (corners[0].y + corners[2].y) / 2.0f};
    if (bed_.Covered(middle) || paved_.Frayed(middle.x, middle.y) > 0.0f) {
      return;
    }
    const Color own = Shade(joint_, 0.95f + 0.1f * Roll(kSeed, i, 20));
    AddPanel(PatchAt(middle).trim, Over(corners[0], -under),
             Over(corners[1], -under), Over(corners[2], -under),
             Over(corners[3], -under), {0.0f, 1.0f, 0.0f}, own);
  }

  void Rings(std::size_t index) {
    const Paved::Round& square = paved_.squares()[index];
    const auto at = [&](float radius, float turn) {
      return Vector2{square.at.x + radius * std::cos(turn),
                     square.at.y + radius * std::sin(turn)};
    };
    const auto elsewhere = [&](Vector2 middle) {
      for (std::size_t k = 0; k < index; ++k) {
        const Paved::Round& other = paved_.squares()[k];
        if (Vector2Distance(middle, other.at) < other.radius) {
          return true;
        }
      }
      return false;
    };
    const int rings = std::max(1, static_cast<int>(square.radius / cobble_));
    const float wide = square.radius / static_cast<float>(rings);
    int i = 100000 * static_cast<int>(index + 1);
    for (int ring = 0; ring < rings; ++ring) {
      const float inner = wide * static_cast<float>(ring);
      const float outer = inner + wide;
      const int count =
          std::max(6, static_cast<int>(2.0f * kPi * (inner + outer) / 2.0f /
                                       (1.25f * cobble_)));
      const float start = 6.0f * Roll(kSeed, i, 21);
      // Darker rings, as a mason would lay them out from the middle.
      const float shade = ring % 7 == 6 ? 0.74f : ring % 7 == 3 ? 1.12f : 1.0f;
      float from = 0.0f;
      for (int k = 0; k < count; ++k) {
        ++i;
        const float to = k + 1 == count
                             ? 1.0f
                             : (static_cast<float>(k + 1) +
                                0.35f * (Roll(kSeed, i, 22) - 0.5f)) /
                                   static_cast<float>(count);
        const float a = start + 2.0f * kPi * from;
        const float b = start + 2.0f * kPi * to;
        from = to;
        if (elsewhere(at((inner + outer) / 2.0f, (a + b) / 2.0f))) {
          continue;
        }
        Cobble({at(inner, a), at(inner, b), at(outer, b), at(outer, a)}, i,
               0.6f, shade);
      }
    }
    const int beds = std::max(1, static_cast<int>(square.radius / kBed));
    for (int ring = 0; ring < beds; ++ring) {
      const float inner =
          square.radius * static_cast<float>(ring) / static_cast<float>(beds);
      const float outer = square.radius * static_cast<float>(ring + 1) /
                          static_cast<float>(beds);
      const int count =
          std::max(8, static_cast<int>(2.0f * kPi * outer / kBed));
      // Neighboring rings share no corners. They overlap by twice the sag of a
      // chord, or the grass below shows through the gaps.
      const float from =
          std::max(inner - kBed * kBed / (4.0f * std::max(inner, kBed)), 0.0f);
      for (int k = 0; k < count; ++k) {
        const float a =
            2.0f * kPi * static_cast<float>(k) / static_cast<float>(count);
        const float b =
            2.0f * kPi * static_cast<float>(k + 1) / static_cast<float>(count);
        if (!elsewhere(at((inner + outer) / 2.0f, (a + b) / 2.0f))) {
          Bed({at(from, a), at(from, b), at(outer, b), at(outer, a)}, kUnder,
              ++i);
        }
      }
    }
  }

  // Whether an earlier lane or a square has a place in the pattern of the lane.
  bool Taken(std::size_t lane, Vector2 at) const {
    for (const Paved::Round& square : paved_.squares()) {
      if (Vector2Distance(at, square.at) < square.radius) {
        return true;
      }
    }
    for (std::size_t k = 0; k < lane; ++k) {
      if (Paved::InLane(paved_.lanes()[k], at) > 0.0f) {
        return true;
      }
    }
    return false;
  }

  void Rows(std::size_t index) {
    const Paved::Way& way = paved_.lanes()[index];
    std::vector<float> along = {0.0f};
    for (std::size_t k = 0; k + 1 < way.route.size(); ++k) {
      along.push_back(along.back() +
                      Vector2Distance(way.route[k], way.route[k + 1]));
    }
    const auto at = [&](float far, float across) {
      const auto after = std::ranges::upper_bound(along, far);
      const std::size_t k = std::clamp<std::size_t>(
          static_cast<std::size_t>(after - along.begin()), 1, along.size() - 1);
      const auto leg = [&](std::size_t from) {
        return Vector2Normalize(
            Vector2Subtract(way.route[from + 1], way.route[from]));
      };
      const float share =
          (far - along[k - 1]) / std::max(along[k] - along[k - 1], 1e-4f);
      const Vector2 middle = Vector2Lerp(way.route[k - 1], way.route[k], share);
      // Turns from one leg to the next, which keeps the rows from gaping.
      const Vector2 before = k >= 2 ? leg(k - 2) : leg(k - 1);
      const Vector2 next = k + 1 < way.route.size() ? leg(k) : leg(k - 1);
      const Vector2 own = leg(k - 1);
      const Vector2 ahead =
          Vector2Normalize(share < 0.5f ? Vector2Lerp(before, own, 0.5f + share)
                                        : Vector2Lerp(own, next, share - 0.5f));
      return Vector2{middle.x - ahead.y * across, middle.y + ahead.x * across};
    };
    const float length = along.back();
    const int rows = std::max(1, static_cast<int>(length / cobble_));
    int i = 100000 * static_cast<int>(index + 31);
    for (int row = 0; row < rows; ++row) {
      const float from =
          length * static_cast<float>(row) / static_cast<float>(rows);
      const float to =
          length * static_cast<float>(row + 1) / static_cast<float>(rows);
      const float off = 0.1f * (Roll(kSeed, i, 23) - 0.5f);
      const float shade = 0.95f + 0.1f * Roll(kSeed, i, 24);
      float left = -way.half - 0.3f * Roll(kSeed, i, 25);
      while (left < way.half) {
        ++i;
        const float right =
            left + cobble_ * (0.95f + 0.6f * Roll(kSeed, i, 26));
        const float middle = (left + right) / 2.0f;
        // Rows bow toward the way the street goes, for carts to climb.
        const auto bow = [&](float across) {
          return off + 0.22f * (1.0f - across * across / (way.half * way.half));
        };
        const Vector2 spot = at((from + to) / 2.0f, middle);
        if (!Taken(index, spot)) {
          Cobble({at(from + bow(left), left), at(from + bow(right), right),
                  at(to + bow(right), right), at(to + bow(left), left)},
                 i, 1.0f - std::abs(middle) / way.half, shade);
        }
        left = right;
      }
    }
    const int beds = std::max(1, static_cast<int>(length / kBed));
    const int lanes = std::max(1, static_cast<int>(2.0f * way.half / kBed));
    for (int row = 0; row < beds; ++row) {
      for (int k = 0; k < lanes; ++k) {
        const float from =
            length * static_cast<float>(row) / static_cast<float>(beds);
        const float to =
            length * static_cast<float>(row + 1) / static_cast<float>(beds);
        const float left =
            way.half *
            (2.0f * static_cast<float>(k) / static_cast<float>(lanes) - 1.0f);
        const float right = way.half * (2.0f * static_cast<float>(k + 1) /
                                            static_cast<float>(lanes) -
                                        1.0f);
        const std::array corners = {at(from, left), at(from, right),
                                    at(to, right), at(to, left)};
        // Reaches under what it meets, 5 mm lower to stay out of sight there.
        if (!std::ranges::all_of(corners, [&](Vector2 corner) {
              return Taken(index, corner);
            })) {
          Bed(corners, kUnder + 0.005f, ++i);
        }
      }
    }
  }

  // In meters, short enough to follow a bank without rising over the cobbles.
  static constexpr float kBed = 0.7f;
  static constexpr float kUnder = 0.055f;

  const CobbleBed& bed_;
  const Paved& paved_;
  float cobble_;
  Color stone_;
  Color joint_;
  std::map<std::pair<int, int>, Raised> patches_;
};

}  // namespace

Paved::Paved(const world::Paving& paving) {
  for (const world::Square& square : paving.squares()) {
    Add({.at = {square.x(), square.z()}, .radius = square.across() / 2.0f});
  }
  for (const world::Lane& lane : paving.lanes()) {
    Way way{.half = lane.width() / 2.0f};
    const int places = lane.route_size();
    const auto place = [&](int k) {
      const world::Place& at = lane.route(std::clamp(k, 0, places - 1));
      return Vector2{at.x(), at.z()};
    };
    constexpr int kPieces = 6;
    for (int k = 0; k + 1 < places; ++k) {
      for (int piece = 0; piece < kPieces; ++piece) {
        way.route.push_back(Bent(place(k - 1), place(k), place(k + 1),
                                 place(k + 2),
                                 static_cast<float>(piece) / kPieces));
      }
    }
    way.route.push_back(place(places - 1));
    way.wide.assign(way.route.size(), way.half);
    lanes_.push_back(std::move(way));
  }
  for (Way& way : lanes_) {
    Fray(way);
    for (const Vector2& at : way.route) {
      least_ = Vector2Min(least_, Vector2SubtractValue(at, way.half));
      most_ = Vector2Max(most_, Vector2AddValue(at, way.half));
    }
  }
}

Paved::Paved(const world::Land& own) : Paved(own.town().paving()) {
  if (own.has_crossing()) {
    const world::Crossing& crossing = own.crossing();
    Add({.at = {crossing.x(), crossing.z()},
         .radius = crossing.across() / 2.0f + kCrossingSteps});
  }
}

void Paved::Add(const Round& round) {
  squares_.push_back(round);
  least_ = Vector2Min(least_, Vector2SubtractValue(round.at, round.radius));
  most_ = Vector2Max(most_, Vector2AddValue(round.at, round.radius));
}

bool Paved::OnAnother(const Way& way, Vector2 at) const {
  return std::ranges::any_of(squares_,
                             [&](const Round& square) {
                               return Vector2Distance(at, square.at) <
                                      square.radius + way.half;
                             }) ||
         std::ranges::any_of(lanes_, [&](const Way& other) {
           return &other != &way && InLane(other, at) > 0.0f;
         });
}

void Paved::Fray(Way& way) const {
  const auto go_on = [&] {
    const Vector2 end = way.route.back();
    if (way.route.size() < 2 || OnAnother(way, end)) {
      return;
    }
    const Vector2 ahead =
        Vector2Normalize(Vector2Subtract(end, way.route[way.route.size() - 2]));
    constexpr int kSteps = 8;
    for (int step = 1; step <= kSteps; ++step) {
      const float share = static_cast<float>(step) / kSteps;
      way.route.push_back(Vector2Add(end, Vector2Scale(ahead, share * kFrays)));
      way.wide.push_back(way.half * (1.0f - kNarrows * share));
    }
  };
  go_on();
  std::ranges::reverse(way.route);
  std::ranges::reverse(way.wide);
  go_on();
  std::ranges::reverse(way.route);
  std::ranges::reverse(way.wide);
}

float Paved::InLane(const Way& way, Vector2 at) {
  float inside = -1e9f;
  for (std::size_t k = 0; k + 1 < way.route.size(); ++k) {
    const Vector2 leg = Vector2Subtract(way.route[k + 1], way.route[k]);
    const Vector2 to = Vector2Subtract(at, way.route[k]);
    const float share =
        std::clamp(Vector2DotProduct(to, leg) /
                       std::max(Vector2DotProduct(leg, leg), 1e-6f),
                   0.0f, 1.0f);
    inside =
        std::max(inside, std::lerp(way.wide[k], way.wide[k + 1], share) -
                             Vector2Distance(to, Vector2Scale(leg, share)));
  }
  return inside;
}

float Paved::Frayed(float x, float z) const {
  const Vector2 at{x, z};
  if (std::ranges::any_of(squares_, [&](const Round& square) {
        return Vector2Distance(at, square.at) < square.radius;
      })) {
    return 0.0f;
  }
  float nearest = 1e9f;
  float frayed = 0.0f;
  for (const Way& way : lanes_) {
    for (std::size_t k = 0; k + 1 < way.route.size(); ++k) {
      const Vector2 leg = Vector2Subtract(way.route[k + 1], way.route[k]);
      const Vector2 to = Vector2Subtract(at, way.route[k]);
      const float share =
          std::clamp(Vector2DotProduct(to, leg) /
                         std::max(Vector2DotProduct(leg, leg), 1e-6f),
                     0.0f, 1.0f);
      const float away = Vector2Distance(to, Vector2Scale(leg, share));
      if (away < nearest) {
        nearest = away;
        frayed =
            (1.0f - std::lerp(way.wide[k], way.wide[k + 1], share) / way.half) /
            kNarrows;
      }
    }
  }
  return std::clamp(frayed, 0.0f, 1.0f);
}

float Paved::Inside(float x, float z) const {
  constexpr float kFar = 8.0f;
  if (x < least_.x - kFar || z < least_.y - kFar || x > most_.x + kFar ||
      z > most_.y + kFar) {
    return -kFar;
  }
  float inside = -kFar;
  for (const Round& square : squares_) {
    inside =
        std::max(inside, square.radius - Vector2Distance({x, z}, square.at));
  }
  for (const Way& way : lanes_) {
    inside = std::max(inside, InLane(way, {x, z}));
  }
  return inside;
}

float SunkFor(const Paved& paved, float x, float z) {
  // The cells of the ground are 2 m, whose far corners are up to a cell away.
  constexpr float kNear = 2.9f;
  // Fully up a third of the way into the frayed part.
  return paved.Inside(x, z) > -kNear
             ? kBedDepth * std::max(1.0f - 3.0f * paved.Frayed(x, z), 0.0f)
             : 0.0f;
}

std::vector<Raised> LayCobbles(const CobbleBed& bed,
                               const world::Paving& paving,
                               const Paved& paved) {
  if (paved.empty()) {
    return {};
  }
  return Mason(bed, paving, paved).Lay();
}

std::vector<Raised> LayCobbles(const Terrain& terrain,
                               const world::Paving& paving, const Paved& paved,
                               float snow) {
  return LayCobbles(TownBed(terrain, snow), paving, paved);
}

}  // namespace nanommo
