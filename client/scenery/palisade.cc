#include "client/scenery/palisade.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/content/buildings.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

constexpr int kSides = 6;
constexpr Color kBark = {112, 78, 48, kWood};
constexpr Color kCut = {196, 160, 110, kWood};
constexpr Color kRail = {86, 60, 38, kWood};

float Roll(int i, int die) {
  return static_cast<float>(Hash(4242, i, die) & 0xffff) / 65535.0f;
}

Color Shade(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(std::min(value * shade, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

// A log from its base to its top, with a point that far past the top, which
// is the colour of fresh wood, as it was cut.
void AddLog(std::vector<Face>& faces, Vector3 base, Vector3 top, float radius,
            float point, Color bark, Color cut) {
  const Vector3 axis = Vector3Normalize(Vector3Subtract(top, base));
  const Vector3 side = Vector3Normalize(Vector3CrossProduct(
      axis, std::abs(axis.y) < 0.9f ? Vector3{0.0f, 1.0f, 0.0f}
                                    : Vector3{1.0f, 0.0f, 0.0f}));
  const Vector3 other = Vector3CrossProduct(axis, side);
  const Vector3 middle = Vector3Scale(Vector3Add(base, top), 0.5f);
  const Vector3 tip = Vector3Add(top, Vector3Scale(axis, point));
  std::array<Vector3, kSides> low;
  std::array<Vector3, kSides> high;
  for (int k = 0; k < kSides; ++k) {
    const float turn = 2.0f * kPi * static_cast<float>(k) / kSides;
    const Vector3 out =
        Vector3Add(Vector3Scale(side, radius * std::cos(turn)),
                   Vector3Scale(other, radius * std::sin(turn)));
    low[k] = Vector3Add(base, out);
    high[k] = Vector3Add(top, out);
  }
  for (int k = 0; k < kSides; ++k) {
    const int next = (k + 1) % kSides;
    AddFacing(faces, low[k], low[next], high[next], middle, bark);
    AddFacing(faces, low[k], high[next], high[k], middle, bark);
    AddFacing(faces, high[k], high[next], tip, middle, cut);
  }
}

// In metres along the wall, from the angle to the middle of the nearest way
// in, of which there are four, at the quarters.
float FromWayIn(float angle, float wall) {
  const float quarter = kPi / 2.0f;
  const float off = std::remainder(angle, quarter);
  return std::abs(off) * wall;
}

// Whether the wall stands at the angle, past where it stops either side of
// the nearest way in, which at 0, east, is the second way from the north.
bool PastWayIn(const world::Town& town, float angle, float wall) {
  const int quarter = static_cast<int>(std::lround(angle / (kPi / 2.0f)));
  const int way = ((quarter + 1) % 4 + 4) % 4;
  return FromWayIn(angle, wall) >= WallStops(town, way);
}

// Where the wall is out the way at the angle, on the ground, uneven as the
// town's edge is.
Vector3 OnWall(const Terrain& terrain, float angle) {
  const float x = std::cos(angle);
  const float z = std::sin(angle);
  const float edge = terrain.TownEdge(x, z);
  return {edge * x, terrain.Height(edge * x, edge * z), edge * z};
}

}  // namespace

std::vector<Piece> Palisade(const Terrain& terrain, const world::Town& town) {
  std::vector<Piece> pieces;
  const float wall = terrain.town();
  if (wall <= 0.0f || !town.has_palisade()) {
    return pieces;
  }
  // How wide each way in is, how many logs stand in a bundle and how far
  // apart, and how far they lean out and fan apart, in radians.
  const world::Palisade& palisade = town.palisade();
  const float way_in = terrain.shape().town.way_in;
  const int bundle = palisade.bundle();
  const float stake_gap = palisade.stake_gap();
  // As many as fill the wall where it bulges furthest out, so the bundles
  // stand a little closer where it dips in.
  const int bundles =
      static_cast<int>(2.0f * kPi * 1.15f * wall / (bundle * stake_gap));
  const float step = 2.0f * kPi / static_cast<float>(bundles);
  const auto standing = [&](float angle) {
    const Vector3 at = OnWall(terrain, angle);
    // A building on the wall's line, such as a gatehouse's tower, hides the
    // wall's end, which runs into it.
    return PastWayIn(town, angle, wall) &&
           (terrain.GroundFree(at.x, at.z) || terrain.InABuilding(at.x, at.z));
  };
  // How far out a log that leans out is at a height, which the rails follow.
  const float out_by = std::tan(palisade.lean());
  for (int b = 0; b < bundles; ++b) {
    const float angle = step * (static_cast<float>(b) + 0.5f);
    if (!standing(angle)) {
      continue;
    }
    const Vector3 at = OnWall(terrain, angle);
    // Along the wall as it winds, and out from it, square to that.
    Vector3 along = Vector3Subtract(OnWall(terrain, angle + 0.02f),
                                    OnWall(terrain, angle - 0.02f));
    along.y = 0.0f;
    along = Vector3Normalize(along);
    const Vector3 outward = {along.z, 0.0f, -along.x};
    Piece piece{.at = at};
    // Beside a way in, a post stands straight up, taller and thicker.
    const float from_way = FromWayIn(angle, wall);
    if (from_way < way_in / 2.0f + step * wall) {
      const Vector3 post = Vector3Add(
          at, Vector3Scale(along, std::remainder(angle, kPi / 2.0f) > 0.0f
                                      ? -0.5f * step * wall
                                      : 0.5f * step * wall));
      AddLog(piece.faces, {post.x, post.y - 0.4f, post.z},
             {post.x, post.y + 3.8f, post.z}, 0.26f, 0.3f, kBark, kCut);
    }
    // The logs fan out from their feet, side by side, each leaning out.
    for (int k = 0; k < bundle; ++k) {
      const int i = b * bundle + k;
      const float spread =
          static_cast<float>(k) - 0.5f * static_cast<float>(bundle - 1);
      Vector3 foot =
          Vector3Add(at, Vector3Scale(along, 0.6f * spread * stake_gap));
      foot.y = terrain.Height(foot.x, foot.z);
      const float fan = palisade.fan() * spread + 0.05f * (Roll(i, 2) - 0.5f);
      const float lean = palisade.lean() + 0.08f * (Roll(i, 3) - 0.5f);
      const float height =
          palisade.stake().smallest() + palisade.stake().spread() * Roll(i, 0);
      const Vector3 way = Vector3Normalize(Vector3Add(
          Vector3Scale({0.0f, 1.0f, 0.0f}, std::cos(lean)),
          Vector3Scale(Vector3Add(Vector3Scale(outward, std::cos(fan)),
                                  Vector3Scale(along, std::sin(fan))),
                       std::sin(lean))));
      AddLog(piece.faces, {foot.x, foot.y - 0.4f, foot.z},
             Vector3Add(foot, Vector3Scale(way, height)),
             0.15f + 0.04f * Roll(i, 1), 0.45f,
             Shade(kBark, 0.85f + 0.3f * Roll(i, 4)), kCut);
    }
    // Two rails on the inside of the logs, to the next bundle, which hold the
    // wall together.
    if (standing(angle + step)) {
      for (const float rail : {1.0f, 2.0f}) {
        const float out = rail * out_by - 0.22f;
        const Vector3 next = OnWall(terrain, angle + step);
        Vector3 next_along =
            Vector3Subtract(OnWall(terrain, angle + step + 0.02f),
                            OnWall(terrain, angle + step - 0.02f));
        next_along.y = 0.0f;
        next_along = Vector3Normalize(next_along);
        const Vector3 next_out = {next_along.z, 0.0f, -next_along.x};
        Vector3 from = Vector3Add(at, Vector3Scale(outward, out));
        Vector3 to = Vector3Add(next, Vector3Scale(next_out, out));
        from.y = at.y + rail;
        to.y = next.y + rail;
        AddLog(piece.faces, from, to, 0.07f, 0.0f, kRail, kRail);
      }
    }
    pieces.push_back(std::move(piece));
  }
  return pieces;
}

}  // namespace nanommo
