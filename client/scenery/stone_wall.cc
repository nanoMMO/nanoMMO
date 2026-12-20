#include "client/scenery/stone_wall.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "client/scenery/shapes.h"
#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr uint32_t kSeed = 4343;

// How far under the ground the lowest course starts.
constexpr float kSunk = 0.35f;
// The gap of mortar between two blocks, in metres.
constexpr float kJoint = 0.035f;

// Where the wall's line is out the way at the angle, uneven as the town's
// edge is, on the ground.
Vector3 OnWall(const Terrain& terrain, float angle) {
  const float x = std::cos(angle);
  const float z = std::sin(angle);
  const float edge = terrain.TownEdge(x, z);
  return {edge * x, terrain.Height(edge * x, edge * z), edge * z};
}

// Out of the wall at the angle, level and square to its line.
Vector3 Outward(const Terrain& terrain, float angle) {
  Vector3 along = Vector3Subtract(OnWall(terrain, angle + 0.02f),
                                  OnWall(terrain, angle - 0.02f));
  along.y = 0.0f;
  along = Vector3Normalize(along);
  return {along.z, 0.0f, -along.x};
}

// The ground along the wall at the angle, evened out over a few metres either
// side, which the courses and the top follow, so that they rise and fall
// with the bank in long slopes.
float Ground(const Terrain& terrain, float angle, float wall) {
  float sum = 0.0f;
  for (int k = -2; k <= 2; ++k) {
    sum += OnWall(terrain, angle + 0.9f * static_cast<float>(k) / wall).y;
  }
  return sum / 5.0f;
}

// The way in nearest the angle, from 0 for the north one, as at 0, east, is
// the second.
int WayNear(float angle) {
  const int quarter = static_cast<int>(std::lround(angle / (kPi / 2.0f)));
  return ((quarter + 1) % 4 + 4) % 4;
}

}  // namespace

std::vector<Piece> StoneWall(const Terrain& terrain, const world::Town& town) {
  std::vector<Piece> pieces;
  const float wall = terrain.town();
  if (wall <= 0.0f || !town.has_stone_wall()) {
    return pieces;
  }
  const world::StoneWall stones = Filled(town.stone_wall());
  const float height = stones.height();
  const float half = stones.thickness() / 2.0f;
  const float course = stones.course();
  const Color stone = ColorOf(stones.stone());
  const Color mortar = ColorOf(stones.mortar());
  const Color moss = ColorOf(stones.moss());
  // How far either side of each way in, in radians round the middle, the
  // wall stops.
  std::array<float, 4> stops{};
  for (int way = 0; way < 4; ++way) {
    stops.at(way) = WallStops(town, way) / wall;
  }
  // The angles along the wall are cut short where they run into a way in,
  // and a stretch that lies wholly in a way in is left out.
  const auto clip = [&](float& from, float& to) {
    for (int quarter = static_cast<int>(std::floor(from / (kPi / 2.0f)));
         quarter <= static_cast<int>(std::ceil(to / (kPi / 2.0f))); ++quarter) {
      const float middle = kPi / 2.0f * static_cast<float>(quarter);
      const float gap = stops.at(WayNear(middle));
      if (gap <= 0.0f) {
        continue;
      }
      const float low = middle - gap;
      const float high = middle + gap;
      if (from >= low && to <= high) {
        return false;
      }
      if (from < low && to > high) {
        return false;
      }
      if (from >= low && from < high) {
        from = high;
      }
      if (to > low && to <= high) {
        to = low;
      }
    }
    return to - from > 0.05f / wall;
  };
  const auto standing = [&](float angle) {
    const Vector3 at = OnWall(terrain, angle);
    return terrain.GroundFree(at.x, at.z) || terrain.InABuilding(at.x, at.z);
  };
  const int blocks =
      std::max(8, static_cast<int>(2.0f * kPi * 1.15f * wall / stones.block()));
  const float step = 2.0f * kPi / static_cast<float>(blocks);
  const int courses =
      std::max(1, static_cast<int>(std::ceil((height + kSunk) / course)));
  const float joint = kJoint / wall;
  // A corner of a block at the angle, `out` of the wall's line, `up` over
  // the wall's evened-out ground, which the lowest course reaches under where
  // the ground falls away.
  const auto corner = [&](float angle, float out, float up) {
    const Vector3 line = OnWall(terrain, angle);
    const Vector3 outward = Outward(terrain, angle);
    const Vector3 at = Vector3Add(line, Vector3Scale(outward, out));
    return Vector3{at.x, Ground(terrain, angle, wall) + up, at.z};
  };
  for (int b = 0; b < blocks; ++b) {
    const float middle = step * (static_cast<float>(b) + 0.5f);
    if (!standing(middle)) {
      continue;
    }
    Piece piece{.at = OnWall(terrain, middle)};
    // The core of mortar behind the blocks, which shows between them.
    float from = step * static_cast<float>(b);
    float to = from + step;
    if (!clip(from, to)) {
      continue;
    }
    const auto core = [&](float y) {
      return std::vector<Vector3>{
          corner(from, -half + 0.05f, y), corner(from, half - 0.05f, y),
          corner(to, half - 0.05f, y), corner(to, -half + 0.05f, y)};
    };
    std::vector<Vector3> low = core(-kSunk);
    for (Vector3& point : low) {
      point.y = std::min(point.y, terrain.Height(point.x, point.z) - 0.3f);
    }
    std::vector<Vector3> high = core(height - 0.03f);
    AddSolid(piece.faces, low, high, mortar, mortar);
    for (int c = 0; c < courses; ++c) {
      // Each course half a block on from the one under it.
      float start = step * (static_cast<float>(b) + (c % 2 == 0 ? 0.0f : 0.5f));
      float end = start + step;
      if (!clip(start, end)) {
        continue;
      }
      start += joint;
      end -= joint;
      const int i = c * blocks + b;
      const float bottom = -kSunk + course * static_cast<float>(c);
      if (bottom >= height - 0.02f) {
        continue;
      }
      const float top = std::min(bottom + course, height);
      // Each block stands out of the wall a little more or less, and moss
      // grows on some, more of them near the foot.
      const float proud = 0.035f * Roll(kSeed, i, 1);
      const float share =
          stones.moss_share() *
          (1.6f - 1.2f * static_cast<float>(c) / static_cast<float>(courses));
      Color color = Stone(stone, kSeed, i);
      if (Roll(kSeed, i, 2) < share) {
        color = ColorLerp(color, moss, 0.45f + 0.3f * Roll(kSeed, i, 3));
      }
      const auto face = [&](float y_from, bool lowest) {
        std::vector<Vector3> ring = {corner(start, -half - proud, y_from),
                                     corner(start, half + proud, y_from),
                                     corner(end, half + proud, y_from),
                                     corner(end, -half - proud, y_from)};
        if (lowest) {
          for (Vector3& point : ring) {
            point.y =
                std::min(point.y, terrain.Height(point.x, point.z) - 0.3f);
          }
        }
        return ring;
      };
      const std::vector<Vector3> below = face(bottom + 0.5f * kJoint, c == 0);
      const std::vector<Vector3> above =
          face(top - (top >= height ? 0.0f : 0.5f * kJoint), false);
      // The top course follows the wall's top, and its top is the walkway,
      // mossier than the sides.
      const bool topmost = top >= height;
      const Color walk =
          topmost && Roll(kSeed, i, 4) < 2.0f * stones.moss_share()
              ? ColorLerp(color, moss, 0.6f)
              : Shade(color, 1.06f);
      AddSolid(piece.faces, below, above, color, walk);
    }
    // Merlons along the outer side of the top, over the blocks' columns
    // that their spacing falls on.
    if (stones.merlon() > 0.0f) {
      const float length = stones.merlon_length() / wall;
      const float every = (stones.merlon_length() + stones.crenel()) / wall;
      const int first = static_cast<int>(std::ceil(from / every));
      for (int m = first; every * static_cast<float>(m) < to; ++m) {
        float start = every * static_cast<float>(m);
        float end = start + length;
        if (!clip(start, end)) {
          continue;
        }
        const int i = 100000 + m;
        const auto ring = [&](float y) {
          return std::vector<Vector3>{
              corner(start, half - 0.45f * 2.0f * half, y),
              corner(start, half + 0.02f, y), corner(end, half + 0.02f, y),
              corner(end, half - 0.45f * 2.0f * half, y)};
        };
        AddSolid(piece.faces, ring(height - 0.05f),
                 ring(height + stones.merlon()), Stone(stone, kSeed, i),
                 Shade(Stone(stone, kSeed, i), 1.05f));
      }
    }
    pieces.push_back(std::move(piece));
  }
  // A pier, a square tower taller than the wall with a cap of stone, at each
  // side of each way in where the wall stops.
  if (stones.piers() > 0.0f) {
    for (int way = 0; way < 4; ++way) {
      const float middle = kPi / 2.0f * static_cast<float>((way + 3) % 4);
      for (const float side : {-1.0f, 1.0f}) {
        const float angle = middle + side * (stops.at(way) + 0.7f / wall);
        if (!standing(angle) || terrain.InABuilding(OnWall(terrain, angle).x,
                                                    OnWall(terrain, angle).z)) {
          continue;
        }
        const Vector3 line = OnWall(terrain, angle);
        Piece piece{.at = line};
        const Vector3 outward = Outward(terrain, angle);
        const float yaw = std::atan2(outward.x, -outward.z);
        const float ground = Ground(terrain, angle, wall);
        const Frame frame = FrameAt({line.x, ground, line.z}, yaw);
        const float tall = height + stones.piers();
        const float wide = half + 0.25f;
        const int rows =
            std::max(2, static_cast<int>(std::lround(tall / 0.55f)));
        for (int row = 0; row < rows; ++row) {
          const float low = row == 0 ? std::min(-kSunk, line.y - ground - 0.4f)
                                     : tall * static_cast<float>(row) / rows;
          const float high = tall * static_cast<float>(row + 1) / rows;
          const float in = row % 2 == 0 ? 0.0f : 0.03f;
          AddBox(piece.faces, frame, {-0.7f + in, low, -wide + in},
                 {0.7f - in, high, wide - in},
                 Stone(stone, kSeed,
                       200000 + way * 64 + row * 2 + (side > 0.0f ? 1 : 0)),
                 Shade(stone, 0.95f));
        }
        const float cap = std::max(0.82f, wide + 0.12f);
        AddBox(piece.faces, frame, {-cap, tall, -cap}, {cap, tall + 0.16f, cap},
               Shade(stone, 1.1f));
        AddCone(piece.faces, frame, {0.0f, tall + 0.16f, 0.0f},
                cap * std::numbers::sqrt2_v<float>, 0.7f, 4, kPi / 4.0f,
                Shade(stone, 0.92f), Shade(stone, 0.8f));
        pieces.push_back(std::move(piece));
      }
    }
  }
  return pieces;
}

}  // namespace nanommo
