#include "common/terrain/house_rooms.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/storey_paths.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::HouseRoom;
using nanommo::Position;
using nanommo::Storeys;
using nanommo::Terrain;

const Terrain& Town() {
  static const Terrain* const kTown = [] {
    const auto world = nanommo::ReadWorld(NANOMMO_CONTENT);
    return new Terrain(1, nanommo::ShapeOf(*world, 0));
  }();
  return *kTown;
}

Position In(const HouseRoom& room, float across, float ahead,
            int storey = HouseRoom::kStorey) {
  const auto [x, z] = room.At(across, ahead);
  return {.x = x, .z = z, .storey = storey};
}

Position Before(const HouseRoom& room, float across = 0.0f) {
  return In(room, room.door + across, room.half_z + room.stoop_out + 0.4f, 0);
}

TEST(HouseRooms, AreInTheTown) { EXPECT_GE(Town().rooms().size(), 30u); }

TEST(HouseRooms, ConvertPlacesBothWays) {
  const HouseRoom room{.x = 3.0f, .z = -2.0f, .yaw = 0.7f};
  const auto [x, z] = room.At(1.5f, -0.5f);
  const auto [across, ahead] = room.From(x, z);
  EXPECT_NEAR(across, 1.5f, 1e-5f);
  EXPECT_NEAR(ahead, -0.5f, 1e-5f);
}

TEST(HouseRooms, LetABodyInThroughTheDoor) {
  for (const HouseRoom& room : Town().rooms()) {
    for (const float aside : {-0.2f, 0.0f, 0.2f}) {
      const Position out = Before(room, aside);
      const Position in = In(room, room.door + aside, 0.0f);
      EXPECT_TRUE(nanommo::StraightWalk(Town(), out, in))
          << room.x << ", " << room.z << ", " << aside;
      EXPECT_TRUE(nanommo::StraightWalk(Town(), in, out))
          << room.x << ", " << room.z << ", " << aside;
    }
  }
}

TEST(HouseRooms, KeepABodyBetweenTheWalls) {
  for (const HouseRoom& room : Town().rooms()) {
    for (int way = 0; way < 16; ++way) {
      const float turn = std::numbers::pi_v<float> * way / 8.0f;
      Position at = In(room, 0.0f, 0.0f);
      ASSERT_TRUE(Town().Walkable(at));
      for (int step = 0; step < 60; ++step) {
        const float x = at.x.metres() + 0.05f * std::cos(turn);
        const float z = at.z.metres() + 0.05f * std::sin(turn);
        const std::optional<int> storey = Town().Step(at, x, z);
        if (!storey) {
          break;
        }
        at = {.x = x, .z = z, .storey = *storey};
        const auto [across, ahead] = room.From(x, z);
        if (std::abs(across - room.door) < room.opening && ahead > 0.0f) {
          break;
        }
        EXPECT_TRUE(room.Has(x, z, -0.3f))
            << room.x << ", " << room.z << " turned by " << turn;
      }
    }
  }
}

TEST(HouseRooms, KeepABodyOutsideOffTheWalls) {
  for (const HouseRoom& room : Town().rooms()) {
    for (float along = -room.half_x; along <= room.half_x; along += 0.25f) {
      EXPECT_FALSE(Town().Walkable(In(room, along, -room.half_z - 0.2f, 0)));
    }
    for (float along = -room.half_z; along <= room.half_z; along += 0.25f) {
      EXPECT_FALSE(Town().Walkable(In(room, room.half_x + 0.2f, along, 0)));
      EXPECT_FALSE(Town().Walkable(In(room, -room.half_x - 0.2f, along, 0)));
    }
    for (float across = -room.half_x; across <= room.half_x; across += 0.25f) {
      for (float ahead = -room.half_z; ahead < room.half_z; ahead += 0.25f) {
        EXPECT_FALSE(Town().Walkable(In(room, across, ahead, 0)));
      }
    }
  }
}

TEST(HouseRooms, LeadUpByTheSteps) {
  for (const HouseRoom& room : Town().rooms()) {
    float last = Town().Height(Before(room));
    for (float ahead = room.half_z + room.stoop_out - 0.02f; ahead > 0.0f;
         ahead -= 0.05f) {
      const float height = Town().Height(In(room, room.door, ahead));
      EXPECT_LT(std::abs(height - last), 0.12f) << room.x << ", " << room.z;
      last = height;
    }
    EXPECT_NEAR(last, room.level, 1e-4f);
  }
}

TEST(HouseRooms, AreReachedByPaths) {
  nanommo::Paths paths(Town());
  const Position square{.x = 0.0f, .z = 6.0f};
  for (const HouseRoom& room : Town().rooms()) {
    const Position in = In(room, -0.5f * room.door, -0.3f);
    for (const auto& [from, to] : {std::pair{square, in}, {in, square}}) {
      const std::vector<Position> way = paths.Route(Town(), from, to);
      ASSERT_FALSE(way.empty()) << room.x << ", " << room.z;
      EXPECT_EQ(way.back(), to) << room.x << ", " << room.z;
      Position at = from;
      for (const Position& next : way) {
        EXPECT_TRUE(nanommo::StraightWalk(Town(), at, next))
            << room.x << ", " << room.z;
        at = next;
      }
    }
  }
}

TEST(HouseRooms, KeepTheRainOut) {
  for (const HouseRoom& room : Town().rooms()) {
    const auto [x, z] = room.At(0.3f, -0.3f);
    EXPECT_NEAR(Town().Top(x, z, room.level + 2.0f),
                room.level - room.floor + room.top, 0.01f);
    const auto [out_x, out_z] = room.At(0.0f, room.half_z + 1.5f);
    EXPECT_FLOAT_EQ(Town().Top(out_x, out_z, room.level + 2.0f),
                    Town().Height(out_x, out_z));
  }
}

TEST(HouseRooms, HideFightersBehindTheirWalls) {
  for (const HouseRoom& room : Town().rooms()) {
    const Position in = In(room, room.door, 0.0f);
    EXPECT_TRUE(Town().Sees(in, Before(room)));
    EXPECT_TRUE(Town().Sees(in, In(room, 0.0f, -0.8f)));
    EXPECT_FALSE(Town().Sees(in, In(room, room.door, -room.half_z - 0.8f, 0)));
    EXPECT_FALSE(Town().Sees(in, In(room, room.half_x + 0.8f, 0.0f, 0)));
    EXPECT_FALSE(Town().Sees(in, In(room, -room.half_x - 0.8f, 0.0f, 0)));
  }
}

TEST(HouseRooms, LeaveTheCameraASightThroughTheirWalls) {
  const HouseRoom& room = Town().rooms().front();
  const auto [x, z] = room.At(0.0f, 0.0f);
  const auto [far_x, far_z] = room.At(0.0f, room.half_z + 1.0f);
  const float y = room.level + 1.3f;
  EXPECT_LT(Town().storeys()->Clear({x, y, z}, {far_x, y, far_z}, 0.2f), 1.0f);
  EXPECT_EQ(Town().storeys()->Clear({x, y, z}, {far_x, y, far_z}, 0.2f, true),
            1.0f);
}

TEST(HouseRooms, HaveTheirCeilingOverAJump) {
  for (const HouseRoom& room : Town().rooms()) {
    const Position at = In(room, 0.0f, 0.0f);
    const auto inside = Town().RoomAt(at.storey, at.x, at.z, room.level + 0.2f);
    ASSERT_TRUE(inside.has_value());
    EXPECT_FLOAT_EQ(inside->rest, room.level);
    EXPECT_NEAR(inside->over, room.level + room.ceiling - Storeys::kHead,
                0.01f);
  }
}

TEST(HouseRooms, LetWhatFliesOverTheRoofSlideOff) {
  for (const HouseRoom& room : Town().rooms()) {
    const Position at = In(room, 0.4f, 0.4f, 0);
    const float roof = room.level - room.floor + room.top;
    const auto over = Town().RoomAt(0, at.x, at.z, roof + 1.0f);
    ASSERT_TRUE(over.has_value());
    EXPECT_NEAR(over->under, roof, 0.01f);
    EXPECT_FALSE(over->carries);
    EXPECT_FALSE(Town().RoomAt(0, at.x, at.z, roof - 1.0f).has_value());
  }
}

TEST(HouseRooms, AreFoundByPlace) {
  const std::vector<HouseRoom>& rooms = Town().rooms();
  for (std::size_t k = 0; k < rooms.size(); ++k) {
    const auto [x, z] = rooms[k].At(0.5f, -0.5f);
    EXPECT_EQ(Town().RoomWith(x, z), static_cast<int>(k));
    const auto [out_x, out_z] = rooms[k].At(0.0f, rooms[k].half_z - 0.1f);
    EXPECT_EQ(Town().RoomWith(out_x, out_z), -1);
    EXPECT_EQ(Town().RoomWith(out_x, out_z, 0.1f), static_cast<int>(k));
  }
}

}  // namespace
