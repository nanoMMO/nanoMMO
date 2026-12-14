#include "client/palisade.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// In metres, how wide each way in is, and how far apart its logs stand.
constexpr float kWayIn = 6.0f;
constexpr float kStakeGap = 0.36f;

// The logs stand in bundles of this many, which lean out by this much from
// upright and fan out from each other by this much, in radians.
constexpr int kBundle = 4;
constexpr float kLean = 0.4f;
constexpr float kFan = 0.12f;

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
    const Vector3 out = Vector3Add(Vector3Scale(side, radius * std::cos(turn)),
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

Vector3 OnWall(float angle, float radius) {
  return {radius * std::cos(angle), 0.0f, radius * std::sin(angle)};
}

}  // namespace

std::vector<Piece> Palisade(const Terrain& terrain) {
  std::vector<Piece> pieces;
  const float wall = terrain.town();
  if (wall <= 0.0f) {
    return pieces;
  }
  const int bundles =
      static_cast<int>(2.0f * kPi * wall / (kBundle * kStakeGap));
  const float step = 2.0f * kPi / static_cast<float>(bundles);
  const auto standing = [&](float angle) {
    const Vector3 at = OnWall(angle, wall);
    return FromWayIn(angle, wall) >= kWayIn / 2.0f && terrain.Walkable(at.x, at.z);
  };
  // How far out a log that leans out is at a height, which the rails follow.
  const float out_by = std::tan(kLean);
  for (int b = 0; b < bundles; ++b) {
    const float angle = step * (static_cast<float>(b) + 0.5f);
    if (!standing(angle)) {
      continue;
    }
    Vector3 at = OnWall(angle, wall);
    at.y = terrain.Height(at.x, at.z);
    const Vector3 outward = {std::cos(angle), 0.0f, std::sin(angle)};
    const Vector3 along = {-std::sin(angle), 0.0f, std::cos(angle)};
    Piece piece{.at = at};
    // Beside a way in, a post stands straight up, taller and thicker.
    const float from_way = FromWayIn(angle, wall);
    if (from_way < kWayIn / 2.0f + step * wall) {
      const Vector3 post = Vector3Add(
          at, Vector3Scale(along, std::remainder(angle, kPi / 2.0f) > 0.0f
                                      ? -0.5f * step * wall
                                      : 0.5f * step * wall));
      AddLog(piece.faces, {post.x, post.y - 0.4f, post.z},
             {post.x, post.y + 3.8f, post.z}, 0.26f, 0.3f, kBark, kCut);
    }
    // The logs fan out from their feet, side by side, each leaning out.
    for (int k = 0; k < kBundle; ++k) {
      const int i = b * kBundle + k;
      const float spread = static_cast<float>(k) -
                           0.5f * static_cast<float>(kBundle - 1);
      const Vector3 foot =
          Vector3Add(at, Vector3Scale(along, 0.6f * spread * kStakeGap));
      const float fan = kFan * spread + 0.05f * (Roll(i, 2) - 0.5f);
      const float lean = kLean + 0.08f * (Roll(i, 3) - 0.5f);
      const float height = 2.5f + 0.6f * Roll(i, 0);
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
        const float radius = wall + rail * out_by - 0.22f;
        Vector3 from = OnWall(angle, radius);
        Vector3 to = OnWall(angle + step, radius);
        from.y = at.y + rail;
        to.y = terrain.Height(to.x, to.z) + rail;
        AddLog(piece.faces, from, to, 0.07f, 0.0f, kRail, kRail);
      }
    }
    pieces.push_back(std::move(piece));
  }
  return pieces;
}

}  // namespace nanommo
