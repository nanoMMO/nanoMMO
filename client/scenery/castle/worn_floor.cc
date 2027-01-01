#include "client/scenery/castle/worn_floor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/cobbles.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "client/scenery/paving.h"
#include "common/content/world.pb.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr uint32_t kSeed = 9100;

// In meters, how much deeper the highest flags lie.
constexpr float kUnderCarpet = 0.05f;

constexpr Color kOchre = {146, 120, 84, 255};
constexpr Color kUmber = {84, 66, 52, 255};

float FromWall(const Rectangle& room, Vector2 at) {
  return std::min({at.x - room.x, room.x + room.width - at.x, at.y - room.y,
                   room.y + room.height - at.y});
}

class WornBed : public CobbleBed {
 public:
  explicit WornBed(const WornFloor& floor) : floor_(floor) {}

  float Height(float x, float z) const override {
    return floor_.height - (floor_.carpet(x, z) ? kUnderCarpet : 0.0f);
  }

  CobbleCut Cut() const override { return {.corners = 0.03f, .top = 0.8f}; }

  bool Covered(Vector2 at) const override {
    // Meters, for the flags along a wall to go on under it.
    constexpr float kUnder = 0.35f;
    const float from_wall = FromWall(floor_.room, at);
    if (from_wall < -kUnder || FlagsGone(at.x, at.y, from_wall)) {
      return true;
    }
    return std::ranges::none_of(
        std::array<Vector2, 5>{Vector2{0.0f, 0.0f},
                               {kUnder, 0.0f},
                               {-kUnder, 0.0f},
                               {0.0f, kUnder},
                               {0.0f, -kUnder}},
        [&](Vector2 off) { return floor_.open(at.x + off.x, at.y + off.y); });
  }

  Color StoneAt(Vector2 at, Color usual) const override {
    const float drift = Noise(kSeed + 1, 0.22f * at.x, 0.22f * at.y);
    const float own = Noise(kSeed + 2, 1.9f * at.x, 1.9f * at.y);
    const float share = std::clamp(0.7f * drift + 0.5f * own, -1.0f, 1.0f);
    return share > 0.0f ? ColorLerp(usual, kOchre, 0.75f * share)
                        : ColorLerp(usual, kUmber, -0.75f * share);
  }

 private:
  const WornFloor& floor_;
};

class FloorLayer {
 public:
  FloorLayer(Works& works, const Quarry& quarry, const WornFloor& floor,
             uint32_t seed)
      : works_(works),
        flag_(quarry.flags.tint),
        dirt_(ColorLerp(Shade(quarry.stones.mortar, 0.55f), kUmber, 0.4f)),
        floor_(floor),
        seed_(seed) {}

  void Build() {
    Dirt();
    Flags();
    Gravel();
    Slabs();
  }

 private:
  float Roll(int k, int die) const { return Dice(seed_, k, die); }

  static Masonry::Corner CornerAt(Vector3 at, Vector3 normal, Color tint) {
    return {at, normal, {at.x, at.z}, tint};
  }

  void Face(Vector3 a, Vector3 b, Vector3 c, Vector3 out, Color tint) {
    works_.fine.Add(CornerAt(a, out, tint), CornerAt(b, out, tint),
                    CornerAt(c, out, tint), Stuff::kStone);
  }

  // In tiles, whose corners take the light of the torches.
  void Dirt() {
    constexpr float kTile = 1.5f;
    // Under the walls, whose feet end over it.
    constexpr float kUnder = 0.3f;
    const Rectangle& in = floor_.room;
    const float y = floor_.height - kBedUnder;
    const int columns =
        static_cast<int>(std::ceil((in.width + 2.0f * kUnder) / kTile));
    const int rows =
        static_cast<int>(std::ceil((in.height + 2.0f * kUnder) / kTile));
    const auto at = [&](int i, int j) {
      const Vector3 corner{
          in.x - kUnder +
              (in.width + 2.0f * kUnder) * static_cast<float>(i) /
                  static_cast<float>(columns),
          y,
          in.y - kUnder +
              (in.height + 2.0f * kUnder) * static_cast<float>(j) /
                  static_cast<float>(rows)};
      const float shade =
          1.0f + 0.25f * Noise(kSeed + 3, 0.6f * corner.x, 0.6f * corner.z);
      return CornerAt(corner, {0.0f, 1.0f, 0.0f}, Shade(dirt_, shade));
    };
    for (int j = 0; j < rows; ++j) {
      for (int i = 0; i < columns; ++i) {
        works_.main.Add(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1),
                        Stuff::kStone);
      }
    }
  }

  void Flags() {
    constexpr float kFlag = 0.8f;
    // Meters past the walls, where the rows of a lane fray.
    constexpr float kPast = 1.5f;
    constexpr float kLeg = 9.0f;
    const Rectangle& in = floor_.room;
    const bool north = in.height >= in.width;
    const float across = north ? in.width : in.height;
    const float length = (north ? in.height : in.width) + 2.0f * kPast;
    // A wide row turns less, for its ends to stay as far apart.
    const float sways = std::min(0.4f, 2.2f / across);
    world::Paving paving;
    paving.set_cobble(kFlag);
    paving.set_stone(static_cast<uint32_t>(ColorToInt(flag_)));
    paving.set_joint(static_cast<uint32_t>(ColorToInt(dirt_)));
    world::Lane& lane = *paving.add_lanes();
    lane.set_width(across + 2.0f * kPast);
    const int legs = std::max(2, static_cast<int>(std::round(length / kLeg)));
    for (int k = 0; k <= legs; ++k) {
      const float along =
          length * static_cast<float>(k) / static_cast<float>(legs) - kPast;
      const float aside = across / 2.0f + (k % 2 == 0 ? sways : -sways);
      world::Place& place = *lane.add_route();
      place.set_x(in.x + (north ? aside : along));
      place.set_z(in.y + (north ? along : aside));
    }
    AddCobbles(works_.fine, WornBed(floor_), paving);
  }

  void Gravel() {
    constexpr float kApart = 0.24f;
    const Rectangle& in = floor_.room;
    const int columns = static_cast<int>(in.width / kApart);
    const int rows = static_cast<int>(in.height / kApart);
    for (int k = 0; k < columns * rows; ++k) {
      const int column = k % columns;
      const int row = k / columns;
      const Vector2 at{
          in.x + kApart * (static_cast<float>(column) + Roll(k, 1)),
          in.y + kApart * (static_cast<float>(row) + Roll(k, 2))};
      if (FlagsGone(at.x, at.y, FromWall(in, at)) && Roll(k, 3) < 0.7f &&
          floor_.open(at.x, at.y)) {
        Pebble(at, 0.04f + 0.08f * Roll(k, 4) * Roll(k, 5), k);
      }
    }
  }

  void Pebble(Vector2 at, float size, int k) {
    constexpr int kSides = 5;
    const float foot = floor_.height - kBedUnder - 0.01f;
    const Color tint = Shade(ColorLerp(flag_, kOchre, 0.7f * Roll(k, 6)),
                             0.55f + 0.35f * Roll(k, 7));
    const Vector3 top{at.x, foot + 0.01f + 1.1f * size, at.y};
    const auto rim = [&](int side) {
      const float turn = 2.0f * std::numbers::pi_v<float> *
                         (static_cast<float>(side) / kSides + Roll(k, 8));
      const float out = size * (0.8f + 0.5f * Roll(k, 10 + side % kSides));
      return Vector3{at.x + out * std::cos(turn), foot,
                     at.y + out * std::sin(turn)};
    };
    for (int side = 0; side < kSides; ++side) {
      const Vector3 a = rim(side);
      const Vector3 b = rim(side + 1);
      const Vector3 out{(a.x + b.x) / 2.0f - at.x, 0.7f * size,
                        (a.z + b.z) / 2.0f - at.y};
      Face(a, b, top, Vector3Normalize(out), tint);
    }
  }

  void Slabs() {
    constexpr float kLeast = 0.9f;
    constexpr float kMost = 2.3f;
    const Rectangle& in = floor_.room;
    const int tries = static_cast<int>(in.width * in.height / 14.0f);
    for (int k = 0; k < tries; ++k) {
      const Vector2 at{in.x + in.width * Roll(k, 21),
                       in.y + in.height * Roll(k, 22)};
      const float size = 0.55f + 0.4f * Roll(k, 23);
      const float from_wall = FromWall(in, at);
      const bool open =
          std::ranges::all_of(std::array<Vector2, 4>{Vector2{size, size},
                                                     {size, -size},
                                                     {-size, size},
                                                     {-size, -size}},
                              [&](Vector2 off) {
                                const Vector2 corner = Vector2Add(at, off);
                                return floor_.open(corner.x, corner.y) &&
                                       !floor_.carpet(corner.x, corner.y);
                              });
      if (open && from_wall > kLeast && from_wall < kMost) {
        Slab(at, size, k);
      }
    }
  }

  // Cracked in two, which lie a few centimeters apart.
  void Slab(Vector2 at, float size, int k) {
    constexpr int kCorners = 8;
    const float yaw = 2.0f * std::numbers::pi_v<float> * Roll(k, 24);
    std::array<Vector2, kCorners> outline;
    for (int corner = 0; corner < kCorners; ++corner) {
      const float turn =
          2.0f * std::numbers::pi_v<float> *
          (static_cast<float>(corner) + 0.5f * (Roll(k, 30 + corner) - 0.5f)) /
          kCorners;
      // Out at the corners of a square.
      const float square =
          std::max(std::abs(std::cos(turn)), std::abs(std::sin(turn)));
      const float out = size * (0.86f + 0.2f * Roll(k, 40 + corner)) /
                        std::lerp(1.0f, square, 0.8f);
      outline[corner] = {out * std::cos(turn), out * std::sin(turn)};
    }
    const int split = 3 + static_cast<int>(2.9f * Roll(k, 25));
    const Color tint = Shade(ColorLerp(flag_, kOchre, 0.4f * Roll(k, 26)),
                             0.78f + 0.2f * Roll(k, 27));
    Shard(at, yaw, std::span(outline).first(split + 1), tint, 2 * k);
    std::array<Vector2, kCorners + 1> rest;
    int count = 0;
    for (int corner = split; corner <= kCorners; ++corner) {
      rest[count++] = outline[corner % kCorners];
    }
    Shard(at, yaw, std::span(rest).first(count), tint, 2 * k + 1);
  }

  void Shard(Vector2 at, float yaw, std::span<const Vector2> outline,
             Color tint, int k) {
    constexpr float kRim = 0.88f;
    const float high = floor_.height + 0.035f + 0.015f * Roll(k, 51);
    const float lean_x = 0.04f * (Roll(k, 52) - 0.5f);
    const float lean_z = 0.04f * (Roll(k, 53) - 0.5f);
    Vector2 middle{};
    for (const Vector2& corner : outline) {
      middle = Vector2Add(
          middle,
          Vector2Scale(corner, 1.0f / static_cast<float>(outline.size())));
    }
    const Vector2 apart = Vector2Scale(Vector2Normalize(middle), 0.03f);
    const auto place = [&](Vector2 own, float up) {
      const Vector2 turned = Vector2Rotate(Vector2Add(own, apart), yaw);
      return Vector3{at.x + turned.x,
                     high + up + lean_x * turned.x + lean_z * turned.y,
                     at.y + turned.y};
    };
    const Vector3 top = place(middle, 0.0f);
    for (std::size_t corner = 0; corner < outline.size(); ++corner) {
      const Vector2 from = outline[corner];
      const Vector2 to = outline[(corner + 1) % outline.size()];
      const Vector3 a = place(Vector2Lerp(middle, from, kRim), 0.0f);
      const Vector3 b = place(Vector2Lerp(middle, to, kRim), 0.0f);
      const Vector3 c = place(to, -0.1f);
      const Vector3 d = place(from, -0.1f);
      Face(top, a, b, {0.0f, 1.0f, 0.0f}, tint);
      const Vector3 way =
          Vector3Subtract(Vector3Scale(Vector3Add(a, b), 0.5f), top);
      const Vector3 out = Vector3Normalize({way.x, 0.25f, way.z});
      const Color side = Shade(tint, 0.8f);
      Face(a, b, c, out, side);
      Face(a, c, d, out, side);
    }
  }

  Works& works_;
  Color flag_;
  Color dirt_;
  const WornFloor& floor_;
  uint32_t seed_;
};

}  // namespace

void AddWornFloor(Works& works, const Quarry& quarry, const WornFloor& floor,
                  uint32_t seed) {
  FloorLayer(works, quarry, floor, seed).Build();
}

bool FlagsGone(float x, float z, float from_wall) {
  const float patch = Noise(kSeed, 0.31f * x, 0.31f * z) +
                      0.25f * Noise(kSeed + 4, 1.3f * x, 1.3f * z);
  return patch >
         std::lerp(0.42f, 0.8f, std::clamp(from_wall / 3.0f, 0.0f, 1.0f));
}

}  // namespace nanommo
