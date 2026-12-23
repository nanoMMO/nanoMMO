#include "client/scenery/terminals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/cells.h"
#include "client/scenery/shapes.h"
#include "common/content/npcs.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr Color kCase{50, 52, 72, 255};
constexpr Color kPlate{44, 46, 64, 255};
constexpr Color kInside{22, 22, 30, 255};
constexpr Color kGlass{13, 13, 18, 255};
constexpr Color kCrack{112, 118, 122, 255};
constexpr std::array<Color, 4> kStrands = {
    Color{40, 41, 48, 255}, Color{122, 98, 52, 255}, Color{58, 74, 78, 255},
    Color{128, 122, 108, 255}};

constexpr float kPaneCell = 0.05f;
constexpr double kLitEach = 170.0;
constexpr double kLitFor = 0.7;

enum class Shape { kSlab, kDesk, kPosts };

/// Leaning frame. x to the right of the pane, y up and z out of the front.
class Leaning {
 public:
  Leaning(const Terrain& terrain, const world::Terminal& own) {
    const float yaw = own.facing() * DEG2RAD;
    const float lean = own.lean() * DEG2RAD;
    // Leans back a third as far as to the side.
    const float back = std::abs(lean) / 3.0f;
    const Vector3 right{std::cos(yaw), 0.0f, std::sin(yaw)};
    const Vector3 ahead{std::sin(yaw), 0.0f, -std::cos(yaw)};
    const Vector3 up{0.0f, 1.0f, 0.0f};
    up_ = Vector3Normalize(
        Vector3Add(up, Vector3Add(Vector3Scale(right, std::tan(lean)),
                                  Vector3Scale(ahead, -std::tan(back)))));
    out_ = Vector3Normalize(Vector3Subtract(
        ahead, Vector3Scale(up_, Vector3DotProduct(ahead, up_))));
    right_ = Vector3Normalize(Vector3CrossProduct(up_, out_));
    if (Vector3DotProduct(right_, right) < 0.0f) {
      right_ = Vector3Negate(right_);
    }
    foot_ = {own.x(), terrain.Height(own.x(), own.z()) - own.sunk(), own.z()};
  }

  Vector3 At(float x, float y, float z) const {
    return Vector3Add(foot_, Vector3Add(Vector3Scale(right_, x),
                                        Vector3Add(Vector3Scale(up_, y),
                                                   Vector3Scale(out_, z))));
  }

  Vector3 right() const { return right_; }
  Vector3 up() const { return up_; }
  Vector3 out() const { return out_; }

 private:
  Vector3 foot_{};
  Vector3 right_{};
  Vector3 up_{};
  Vector3 out_{};
};

/// The pane in the leaning frame. `tilt` turns it up from vertical.
struct Seat {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float wide = 0.0f;
  float high = 0.0f;
  float tilt = 0.0f;
};

Shape ShapeOf(const world::Terminal& own) {
  return static_cast<Shape>(own.seed() % 3);
}

Seat SeatOf(const world::Terminal& own) {
  switch (ShapeOf(own)) {
    case Shape::kSlab:
      return {.y = 1.2f, .z = 0.09f, .wide = 0.66f, .high = 1.12f};
    case Shape::kDesk:
      // On the slope of the head.
      return {.y = 1.389f,
              .z = 0.252f,
              .wide = 0.76f,
              .high = 0.56f,
              .tilt = 37.6f * DEG2RAD};
    case Shape::kPosts:
      break;
  }
  return {.y = 1.29f, .z = 0.05f, .wide = 0.76f, .high = 1.0f};
}

void AddBlock(std::vector<Face>& faces, const Leaning& leaning, Vector3 low,
              Vector3 high, Color color) {
  const auto ring = [&](float y) {
    return std::vector<Vector3>{
        leaning.At(low.x, y, low.z), leaning.At(high.x, y, low.z),
        leaning.At(high.x, y, high.z), leaning.At(low.x, y, high.z)};
  };
  AddSolid(faces, ring(low.y), ring(high.y), color, Shade(color, 1.08f));
}

/// Upright outline in x and y, between two depths.
void AddCut(std::vector<Face>& faces, const Leaning& leaning,
            const std::vector<Vector2>& outline, float back, float front,
            Color color) {
  std::vector<Vector3> low;
  std::vector<Vector3> high;
  for (const Vector2& corner : outline) {
    low.push_back(leaning.At(corner.x, corner.y, back));
    high.push_back(leaning.At(corner.x, corner.y, front));
  }
  AddSolid(faces, low, high, Shade(color, 0.9f), color);
}

/// Flat bundle of strands side by side, from an opening to under the ground.
void AddRibbon(std::vector<Face>& faces, const Terrain& terrain, Vector3 from,
               Vector3 out, Vector3 right, float reach, uint32_t seed,
               int which) {
  constexpr int kBends = 9;
  const auto roll = [&](int die) { return Roll(seed, 400 + which, die); };
  const int strands = 2 + static_cast<int>(roll(1) * 2.99f);
  const float aside = 1.1f * (roll(2) - 0.5f) * reach;
  constexpr float kStrand = 0.021f;
  const auto at = [&](float t) {
    Vector3 spot =
        Vector3Add(from, Vector3Add(Vector3Scale(out, reach * t),
                                    Vector3Scale(right, aside * t * t)));
    const float ground = terrain.Height(spot.x, spot.z);
    // Hangs, then follows the ground and goes in at its end.
    const float hung =
        from.y -
        (from.y - ground) * std::sin(0.5f * PI * std::min(1.9f * t, 1.0f));
    const float lying =
        ground + 0.05f + 0.05f * std::sin(9.0f * t + 6.0f * roll(3));
    spot.y = std::max(hung, lying) - 0.35f * std::max(t - 0.78f, 0.0f) / 0.22f;
    return spot;
  };
  for (int strand = 0; strand < strands; ++strand) {
    const Color color =
        Shade(kStrands[Hash(seed, which, 30 + strand) % kStrands.size()],
              0.9f + 0.2f * roll(5 + strand));
    const float off =
        kStrand * 1.9f * (static_cast<float>(strand) - 0.5f * (strands - 1));
    for (int k = 0; k < kBends; ++k) {
      const float t = static_cast<float>(k) / kBends;
      const float next = static_cast<float>(k + 1) / kBends;
      const Vector3 a = at(t);
      const Vector3 b = at(next);
      const Vector3 way = Vector3Normalize(Vector3Subtract(b, a));
      Vector3 side = Vector3Subtract(
          right, Vector3Scale(way, Vector3DotProduct(right, way)));
      side = Vector3Normalize(side);
      const Vector3 shift = Vector3Scale(side, off);
      AddBar(faces, Vector3Add(a, shift), Vector3Add(b, shift), kStrand, color);
    }
  }
}

/// Lines across the pane from a point of impact, and shards out of a corner.
void AddCracks(std::vector<Face>& faces, const Pane& pane, uint32_t seed) {
  const auto at = [&](float x, float y, float over) {
    return Vector3Add(
        pane.middle,
        Vector3Add(Vector3Scale(pane.right, x * pane.wide / 2.0f),
                   Vector3Add(Vector3Scale(pane.up, y * pane.high / 2.0f),
                              Vector3Scale(pane.out, over))));
  };
  const auto roll = [&](int i, int die) { return Roll(seed, 500 + i, die); };
  const Vector2 hit{1.1f * roll(0, 1) - 0.55f, 1.1f * roll(0, 2) - 0.55f};
  constexpr int kRays = 5;
  for (int ray = 0; ray < kRays; ++ray) {
    float turn =
        2.0f * PI * (static_cast<float>(ray) + 0.7f * roll(ray, 3)) / kRays;
    Vector2 from = hit;
    for (int leg = 0; leg < 4; ++leg) {
      const float length = 0.24f + 0.3f * roll(ray, 10 + leg);
      Vector2 to{from.x + length * std::cos(turn),
                 from.y + length * std::sin(turn)};
      const bool ends = std::abs(to.x) > 0.97f || std::abs(to.y) > 0.97f;
      to = {std::clamp(to.x, -0.97f, 0.97f), std::clamp(to.y, -0.97f, 0.97f)};
      const Vector2 way = Vector2Normalize(Vector2Subtract(to, from));
      const float half = 0.011f - 0.002f * static_cast<float>(leg);
      const Vector2 side{-way.y * half, way.x * half};
      AddPanel(faces, at(from.x - side.x, from.y - side.y, 0.006f),
               at(to.x - side.x, to.y - side.y, 0.006f),
               at(to.x + side.x, to.y + side.y, 0.006f),
               at(from.x + side.x, from.y + side.y, 0.006f), pane.out, kCrack);
      if (ends) {
        break;
      }
      from = to;
      turn += 0.9f * (roll(ray, 20 + leg) - 0.5f);
    }
  }
  // Glass missing at one of the corners.
  const float x = roll(1, 40) < 0.5f ? -1.0f : 1.0f;
  const float y = roll(2, 40) < 0.5f ? -1.0f : 1.0f;
  const float along = 0.35f + 0.3f * roll(3, 40);
  const float down = 0.35f + 0.4f * roll(4, 40);
  AddFacing(faces, at(x, y, 0.004f), at(x * (1.0f - along), y, 0.004f),
            at(x, y * (1.0f - down), 0.004f),
            Vector3Subtract(pane.middle, pane.out), Shade(kPlate, 0.55f));
}

/// Whole cells across a pane, and up it.
std::pair<int, int> CellsOf(const Pane& pane) {
  return {static_cast<int>(pane.wide / kPaneCell),
          static_cast<int>(pane.high / kPaneCell)};
}

/// Middle of a cell in meters from the middle of the row.
float Off(int cell, int count) {
  return kPaneCell *
         (static_cast<float>(cell) + 0.5f - 0.5f * static_cast<float>(count));
}

struct Growth {
  Color color;
  /// Meters it hangs down from an edge.
  float hangs = 0.1f;
  float thick = 0.03f;
  /// Meters of the heap round the foot, 0 for none.
  float heap = 0.12f;
};

std::optional<Growth> GrowthOf(world::Cover cover) {
  switch (cover) {
    case world::COVER_MOSS:
    case world::COVER_IVY:
      return Growth{.color = {98, 124, 58, 255},
                    .hangs = 0.28f,
                    .thick = 0.035f,
                    .heap = 0.0f};
    case world::COVER_ASH:
      return Growth{.color = {116, 110, 112, 255},
                    .hangs = 0.05f,
                    .thick = 0.05f,
                    .heap = 0.42f};
    case world::COVER_SNOW:
      return Growth{.color = {236, 240, 246, 255},
                    .hangs = 0.09f,
                    .thick = 0.09f,
                    .heap = 0.3f};
    case world::COVER_DUST:
      return Growth{.color = {134, 126, 132, 255},
                    .hangs = 0.03f,
                    .thick = 0.02f,
                    .heap = 0.1f};
    default:
      return std::nullopt;
  }
}

/// Lies on a level edge between two x, and hangs down on both sides of it.
void AddDrape(std::vector<Face>& faces, const Leaning& leaning,
              const Growth& growth, Vector3 low, Vector3 high, uint32_t seed) {
  constexpr float kStep = 0.075f;
  const int count =
      std::max(static_cast<int>(std::round((high.x - low.x) / kStep)), 1);
  for (int k = 0; k < count; ++k) {
    // Bare in places.
    if (Roll(seed, k / 2, 1) < 0.16f) {
      continue;
    }
    const float left = std::lerp(low.x, high.x, static_cast<float>(k) / count);
    const float right =
        std::lerp(low.x, high.x, static_cast<float>(k + 1) / count);
    const Color color = Shade(growth.color, 0.88f + 0.22f * Roll(seed, k, 2));
    const float front = growth.hangs * std::pow(Roll(seed, k, 3), 1.6f) + 0.01f;
    const float thick = growth.thick * (0.6f + 0.6f * Roll(seed, k, 4));
    AddBlock(faces, leaning, {left, high.y - front, high.z - 0.002f},
             {right, high.y + thick, high.z + 0.018f}, color);
    AddBlock(faces, leaning, {left, high.y - 0.004f, low.z - 0.015f},
             {right, high.y + thick, high.z}, color);
  }
}

/// Heap round the foot, higher at the back and on one side.
void AddHeap(std::vector<Face>& faces, const Terrain& terrain,
             const world::Terminal& own, const Growth& growth) {
  constexpr int kSides = 11;
  std::array<Vector3, kSides> rim{};
  for (int k = 0; k < kSides; ++k) {
    const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
    const float out =
        0.62f + 0.4f * Roll(own.seed(), 600 + k, 1) + 0.8f * growth.heap;
    rim[k] = {own.x() + out * std::cos(turn), 0.0f,
              own.z() + out * std::sin(turn)};
    rim[k].y = terrain.Height(rim[k].x, rim[k].z) - 0.04f;
  }
  const float yaw = own.facing() * DEG2RAD;
  const Vector3 top{own.x() - 0.16f * std::sin(yaw),
                    terrain.Height(own.x(), own.z()) + growth.heap,
                    own.z() + 0.16f * std::cos(yaw)};
  const Vector3 under{own.x(), top.y - 3.0f, own.z()};
  for (int k = 0; k < kSides; ++k) {
    AddFacing(faces, rim[k], rim[(k + 1) % kSides], top, under,
              Shade(growth.color, 0.92f + 0.14f * Roll(own.seed(), k, 640)));
  }
}

/// Stems up the front and the sides, with leaves in pairs.
void AddIvy(std::vector<Face>& faces, const Leaning& leaning, float half_x,
            float front, float top, uint32_t seed) {
  constexpr int kStems = 5;
  constexpr Color kStem{78, 66, 46, 255};
  constexpr Color kLeaf{64, 104, 52, 255};
  for (int stem = 0; stem < kStems; ++stem) {
    const auto roll = [&](int die) { return Roll(seed, 700 + stem, die); };
    float x = half_x * (2.0f * roll(1) - 1.0f);
    float y = 0.1f;
    const float tall = top * (0.45f + 0.6f * roll(2));
    for (int k = 0; y < tall && k < 24; ++k) {
      const float to_x = std::clamp(
          x + 0.13f * (roll(10 + k) - 0.5f) + (x < 0.0f ? -0.015f : 0.015f),
          -half_x, half_x);
      const float to_y = std::min(y + 0.1f, top);
      AddBar(faces, leaning.At(x, y, front + 0.01f),
             leaning.At(to_x, to_y, front + 0.01f), 0.007f, kStem);
      for (const float side : {-1.0f, 1.0f}) {
        const float size = 0.035f + 0.035f * roll(40 + k);
        const float lx = to_x + side * 0.9f * size;
        const float lz = front + 0.03f + 0.03f * roll(70 + k);
        const Color color = Shade(kLeaf, 0.8f + 0.45f * roll(100 + k));
        AddPanel(faces, leaning.At(lx - size, to_y, lz),
                 leaning.At(lx, to_y - 1.2f * size, lz + 0.01f),
                 leaning.At(lx + size, to_y, lz),
                 leaning.At(lx, to_y + 0.8f * size, lz - 0.01f), leaning.out(),
                 color);
      }
      x = to_x;
      y = to_y;
    }
  }
}

}  // namespace

Pane PaneOf(const Terrain& terrain, const world::Terminal& terminal) {
  const Leaning leaning(terrain, terminal);
  const Seat seat = SeatOf(terminal);
  const float up = std::cos(seat.tilt);
  const float in = std::sin(seat.tilt);
  return {.middle = leaning.At(seat.x, seat.y, seat.z),
          .right = leaning.right(),
          .up = Vector3Subtract(Vector3Scale(leaning.up(), up),
                                Vector3Scale(leaning.out(), in)),
          .out = Vector3Add(Vector3Scale(leaning.out(), up),
                            Vector3Scale(leaning.up(), in)),
          .wide = seat.wide,
          .high = seat.high};
}

std::vector<Face> BuildTerminal(const Terrain& terrain,
                                const world::Terminal& terminal) {
  std::vector<Face> faces;
  const Leaning leaning(terrain, terminal);
  const uint32_t seed = terminal.seed();
  const Pane pane = PaneOf(terrain, terminal);
  const std::optional<Growth> growth = GrowthOf(terminal.cover());
  const auto block = [&](Vector3 low, Vector3 high, Color color) {
    AddBlock(faces, leaning, low, high, color);
  };
  const auto lay = [&](Vector3 low, Vector3 high, int which) {
    if (growth) {
      AddDrape(faces, leaning, *growth, low, high, seed + 31 * which);
    }
  };
  float half_x = 0.42f;
  float front = 0.12f;
  float top = 1.95f;
  // Plates over the front below the pane, some of them missing.
  const auto plates = [&](float left, float right, float low, float high,
                          float z, int across, int up) {
    block({left, low, z - 0.09f}, {right, high, z - 0.06f}, kInside);
    const float wide = (right - left) / static_cast<float>(across);
    const float tall = (high - low) / static_cast<float>(up);
    // One is always missing.
    const int gone = static_cast<int>(Hash(seed, 9, 9) % (across * up));
    for (int k = 0; k < across * up; ++k) {
      const int column = k % across;
      const int row = k / across;
      const float x = left + wide * static_cast<float>(column);
      const float y = low + tall * static_cast<float>(row);
      if (k != gone && Roll(seed, k, 11) > 0.3f) {
        // A loose plate hangs lower and further out.
        const float loose = Roll(seed, k, 12) < 0.25f ? 0.035f : 0.0f;
        block({x + 0.012f, y + 0.012f - 1.3f * loose, z - 0.03f + loose},
              {x + wide - 0.012f, y + tall - 0.012f - 1.3f * loose, z + loose},
              Shade(kPlate, 0.93f + 0.13f * Roll(seed, k, 13)));
        continue;
      }
      block({x + 0.03f, y + 0.3f * tall, z - 0.06f},
            {x + wide - 0.05f, y + 0.4f * tall, z - 0.04f},
            Shade(kPlate, 0.6f));
      const int ribbons = k == gone ? 2 : 1;
      for (int ribbon = 0; ribbon < ribbons; ++ribbon) {
        const int which = 3 * k + ribbon;
        AddRibbon(faces, terrain,
                  leaning.At(x + wide * (0.25f + 0.5f * Roll(seed, which, 14)),
                             y + 0.65f * tall, z - 0.05f),
                  {leaning.out().x, 0.0f, leaning.out().z},
                  {leaning.right().x, 0.0f, leaning.right().z},
                  0.55f + 0.75f * Roll(seed, which, 15), seed, which);
      }
    }
  };
  switch (ShapeOf(terminal)) {
    case Shape::kSlab: {
      // One of the upper corners is cut off.
      const float cut = 0.24f;
      AddCut(faces, leaning,
             {{-0.42f, -0.1f},
              {0.42f, -0.1f},
              {0.42f, 1.95f - cut},
              {0.42f - cut, 1.95f},
              {-0.42f, 1.95f}},
             -0.12f, 0.02f, kCase);
      block({-0.42f, -0.1f, 0.02f}, {-0.34f, 1.95f, 0.12f}, kCase);
      block({0.34f, -0.1f, 0.02f}, {0.42f, 1.95f - cut, 0.12f}, kCase);
      block({-0.34f, 0.56f, 0.02f}, {0.34f, 0.64f, 0.12f}, kCase);
      block({-0.34f, 1.76f, 0.02f}, {0.2f, 1.95f, 0.12f}, kCase);
      block({-0.34f, 0.64f, 0.02f}, {0.34f, 1.76f, 0.05f}, kInside);
      plates(-0.34f, 0.34f, 0.06f, 0.56f, 0.12f, 2, 2);
      // An opening in the back.
      block({-0.3f, 0.3f, -0.13f}, {0.3f, 1.1f, -0.12f}, kInside);
      for (int rib = 0; rib < 4; ++rib) {
        const float y = 0.42f + 0.17f * static_cast<float>(rib);
        block({-0.3f, y, -0.15f}, {0.3f, y + 0.05f, -0.13f}, kPlate);
      }
      lay({-0.42f, 1.95f, -0.12f}, {0.18f, 1.95f, 0.12f}, 1);
      break;
    }
    case Shape::kDesk: {
      half_x = 0.24f;
      front = 0.15f;
      top = 1.1f;
      block({-0.24f, -0.1f, -0.16f}, {0.24f, 1.12f, 0.06f}, kCase);
      block({-0.24f, -0.1f, 0.06f}, {-0.19f, 1.12f, 0.15f}, kCase);
      block({0.19f, -0.1f, 0.06f}, {0.24f, 1.12f, 0.15f}, kCase);
      plates(-0.19f, 0.19f, 0.1f, 1.1f, 0.15f, 1, 3);
      // The head is a wedge that carries the pane.
      const auto rim = [&](float x) {
        return std::vector<Vector3>{
            leaning.At(x, 1.06f, 0.42f), leaning.At(x, 1.12f, 0.44f),
            leaning.At(x, 1.64f, 0.04f), leaning.At(x, 1.64f, -0.14f),
            leaning.At(x, 1.06f, -0.2f)};
      };
      AddSolid(faces, rim(-0.44f), rim(0.44f), Shade(kCase, 0.96f), kCase);
      for (int rib = 0; rib < 4; ++rib) {
        const float y = 1.16f + 0.11f * static_cast<float>(rib);
        block({-0.3f, y, -0.24f}, {0.3f, y + 0.045f, -0.1f}, kInside);
      }
      lay({-0.44f, 1.64f, -0.14f}, {0.44f, 1.64f, 0.02f}, 1);
      break;
    }
    case Shape::kPosts: {
      half_x = 0.5f;
      front = 0.1f;
      // The right post has broken off under the pane's upper edge.
      block({-0.52f, -0.1f, -0.1f}, {-0.4f, 2.05f, 0.1f}, kCase);
      block({0.4f, -0.1f, -0.1f}, {0.52f, 1.5f, 0.1f}, kCase);
      block({0.42f, 1.5f, -0.06f}, {0.48f, 1.6f, 0.04f}, Shade(kCase, 0.7f));
      block({-0.4f, 0.74f, -0.06f}, {0.4f, 1.84f, 0.03f}, kCase);
      block({-0.4f, 0.1f, -0.1f}, {0.4f, 0.56f, 0.03f}, kCase);
      plates(-0.4f, 0.4f, 0.1f, 0.56f, 0.12f, 3, 1);
      lay({-0.52f, 2.05f, -0.1f}, {-0.4f, 2.05f, 0.1f}, 1);
      lay({-0.4f, 1.84f, -0.06f}, {0.4f, 1.84f, 0.03f}, 2);
      lay({-0.4f, 0.56f, -0.1f}, {0.4f, 0.56f, 0.12f}, 3);
      break;
    }
  }
  const auto glass = [&](float x, float y, float over) {
    return Vector3Add(
        pane.middle,
        Vector3Add(Vector3Scale(pane.right, x * pane.wide / 2.0f),
                   Vector3Add(Vector3Scale(pane.up, y * pane.high / 2.0f),
                              Vector3Scale(pane.out, over))));
  };
  const auto sheet = [&](float over) {
    return std::vector<Vector3>{
        glass(-1.0f, -1.0f, over), glass(1.0f, -1.0f, over),
        glass(1.0f, 1.0f, over), glass(-1.0f, 1.0f, over)};
  };
  AddSolid(faces, sheet(-0.07f), sheet(0.0f), kInside, kGlass);
  AddCracks(faces, pane, seed);
  if (growth && growth->heap > 0.0f) {
    AddHeap(faces, terrain, terminal, *growth);
  }
  if (terminal.cover() == world::COVER_IVY) {
    AddIvy(faces, leaning, half_x, front, top, seed);
  }
  return faces;
}

std::optional<int> PickTerminal(const Terrain& terrain, const world::Land& land,
                                const Ray& ray, Vector3 you) {
  for (int k = 0; k < land.terminals_size(); ++k) {
    const float x = land.terminals(k).x();
    const float z = land.terminals(k).z();
    if (std::hypot(x - you.x, z - you.z) > kTalkReach) {
      continue;
    }
    const float y = terrain.Height(x, z);
    if (GetRayCollisionBox(ray, {.min = {x - 0.6f, y, z - 0.6f},
                                 .max = {x + 0.6f, y + 2.0f, z + 0.6f}})
            .hit) {
      return k;
    }
  }
  return std::nullopt;
}

std::optional<int> TerminalNear(const world::Land& land, Vector3 you) {
  for (int k = 0; k < land.terminals_size(); ++k) {
    if (std::hypot(land.terminals(k).x() - you.x,
                   land.terminals(k).z() - you.z) <= kTalkReach) {
      return k;
    }
  }
  return std::nullopt;
}

std::optional<int> LitCell(const world::Terminal& terminal, double clock) {
  const uint32_t seed = terminal.seed();
  const double shifted = clock + kLitEach * Roll(seed, 800, 1);
  const auto slot = static_cast<int>(std::floor(shifted / kLitEach));
  const double starts =
      (kLitEach - kLitFor) * static_cast<double>(Roll(seed, slot, 801));
  const double since = shifted - kLitEach * slot - starts;
  if (since < 0.0 || since >= kLitFor) {
    return std::nullopt;
  }
  return static_cast<int>(Hash(seed, slot, 802) & 0xffff);
}

Panes::Panes(const Terrain& terrain, const world::Land& land)
    : terminals_(land.terminals().begin(), land.terminals().end()) {
  if (terminals_.empty()) {
    return;
  }
  const auto cell = [](float x, float y, Color color, float from) {
    return Cuboid{.kind = Cuboid::Kind::kLit,
                  .middle = {x, y, 0.0f},
                  .half = {0.42f * kPaneCell, 0.42f * kPaneCell, 0.0f},
                  .axis = 2,
                  .color = color,
                  .pitch = 0.0f,
                  .rise = 0.0f,
                  .dice = 1.0f,
                  .from = from};
  };
  for (const world::Terminal& terminal : terminals_) {
    const Pane& pane = panes_.emplace_back(PaneOf(terrain, terminal));
    const auto [across, down] = CellsOf(pane);
    std::vector<Cuboid> cells;
    for (int k = 0; k < across * down; ++k) {
      const float level = Roll(terminal.seed(), k, 803);
      cells.push_back(cell(Off(k % across, across), Off(k / across, down),
                           Shade(WHITE, 0.07f + 0.2f * level * level),
                           Roll(terminal.seed(), k, 804)));
    }
    cells_.push_back(MeshOf(cells));
  }
  cell_ = MeshOf(std::array{cell(0.0f, 0.0f, WHITE, 0.0f)});
}

Panes::~Panes() {
  for (const Mesh& mesh : cells_) {
    UnloadMesh(mesh);
  }
  if (cell_.vertexCount > 0) {
    UnloadMesh(cell_);
  }
}

void Panes::Light(int terminal, float share) {
  lit_ = terminal;
  share_ = share;
}

int Panes::Draw(Shader shader, double clock,
                const std::function<bool(const BoundingBox&)>& shown) const {
  int draws = 0;
  const auto draw = [&](const Mesh& mesh, const Pane& pane, float x, float y,
                        float share) {
    // In front of the glass, and behind its cracks.
    const Vector3 at = Vector3Add(
        pane.middle, Vector3Add(Vector3Scale(pane.right, x),
                                Vector3Add(Vector3Scale(pane.up, y),
                                           Vector3Scale(pane.out, 0.003f))));
    const Matrix placed{pane.right.x, pane.up.x, pane.out.x, at.x,
                        pane.right.y, pane.up.y, pane.out.y, at.y,
                        pane.right.z, pane.up.z, pane.out.z, at.z,
                        0.0f,         0.0f,      0.0f,       1.0f};
    SetShaderValue(shader, GetShaderLocation(shader, "grown"), &share,
                   SHADER_UNIFORM_FLOAT);
    Material material = LoadMaterialDefault();
    material.shader = shader;
    DrawMesh(mesh, material, placed);
    MemFree(material.maps);
    ++draws;
  };
  for (std::size_t k = 0; k < panes_.size(); ++k) {
    const Pane& pane = panes_[k];
    const bool awake = share_ > 0.0f && static_cast<int>(k) == lit_;
    const std::optional<int> lit = LitCell(terminals_[k], clock);
    const Vector3 room{0.5f, 0.5f, 0.5f};
    if ((!lit && !awake) || !shown({Vector3Subtract(pane.middle, room),
                                    Vector3Add(pane.middle, room)})) {
      continue;
    }
    if (awake) {
      draw(cells_[k], pane, 0.0f, 0.0f, share_);
      continue;
    }
    const auto [across, down] = CellsOf(pane);
    draw(cell_, pane, Off(*lit % across, across),
         Off(*lit / across % down, down), 1.0f);
  }
  return draws;
}

}  // namespace nanommo
