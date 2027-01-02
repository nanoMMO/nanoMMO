#include "common/content/furniture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

#include "gtest/gtest.h"

namespace {

using nanommo::Furniture;
using nanommo::FurnitureOf;
using nanommo::Home;
using nanommo::HouseRoom;
using nanommo::world::Trade;

HouseRoom RoomFor(float wide, float deep, float door) {
  return {.half_x = wide / 2.0f, .half_z = deep / 2.0f, .door = door};
}

std::vector<HouseRoom> Rooms() {
  std::vector<HouseRoom> rooms;
  for (const float wide : {4.2f, 4.8f, 5.4f, 6.6f}) {
    for (const float deep : {4.0f, 4.4f, 5.0f}) {
      for (const float door : {-0.4f, 0.0f, 0.4f, 0.65f}) {
        rooms.push_back(RoomFor(wide, deep, door * wide / 2.0f));
      }
    }
  }
  return rooms;
}

template <typename Check>
void ForEachRoom(const Check& check) {
  for (int trade = 0; trade < nanommo::world::Trade_ARRAYSIZE; ++trade) {
    for (const HouseRoom& room : Rooms()) {
      const uint32_t homes = trade == nanommo::world::TRADE_NONE ? 24 : 3;
      for (uint32_t quirks = 0; quirks < homes; ++quirks) {
        check(room, FurnitureOf(room, static_cast<Trade>(trade), quirks));
      }
    }
  }
}

bool Stands(const Furniture& piece) {
  return piece.kind != Furniture::Kind::kRug;
}

TEST(Furniture, StandsAtItsWallInTheRoom) {
  ForEachRoom([](const HouseRoom& room, const std::vector<Furniture>& pieces) {
    ASSERT_GE(std::ranges::count_if(pieces, Stands), 2);
    for (const Furniture& piece : pieces) {
      const auto [half_x, half_z] = piece.Half();
      const float beside =
          room.half_x - HouseRoom::kWall - std::abs(piece.across) - half_x;
      const float behind =
          room.half_z - HouseRoom::kWall - std::abs(piece.ahead) - half_z;
      EXPECT_GE(beside, 0.0f);
      EXPECT_GE(behind, 0.0f);
      if (Stands(piece)) {
        const bool along_x = piece.wall == Furniture::Wall::kBack ||
                             piece.wall == Furniture::Wall::kFront;
        EXPECT_NEAR(along_x ? behind : beside, 0.02f, 1e-4f);
      }
    }
  });
}

TEST(Furniture, LeavesTheFloorOfOtherPiecesAlone) {
  ForEachRoom([](const HouseRoom&, const std::vector<Furniture>& pieces) {
    for (const Furniture& piece : pieces) {
      EXPECT_EQ(std::ranges::count_if(pieces,
                                      [&](const Furniture& other) {
                                        return Stands(piece) && Stands(other) &&
                                               piece.Overlaps(other);
                                      }),
                Stands(piece) ? 1 : 0);
    }
  });
}

TEST(Furniture, LeavesTheMiddleAndTheDoorFree) {
  ForEachRoom([](const HouseRoom& room, const std::vector<Furniture>& pieces) {
    const auto away = [&](float across, float ahead) {
      float least = 10.0f;
      for (const Furniture& piece : pieces) {
        const auto [half_x, half_z] = piece.Half();
        if (Stands(piece)) {
          least = std::min(
              least,
              std::hypot(
                  std::max(0.0f, std::abs(across - piece.across) - half_x),
                  std::max(0.0f, std::abs(ahead - piece.ahead) - half_z)));
        }
      }
      return least;
    };
    EXPECT_GE(away(0.0f, 0.0f), 0.9f);
    for (float ahead = 0.0f; ahead < room.half_z; ahead += 0.2f) {
      EXPECT_GE(away(room.door, ahead), 0.44f);
    }
  });
}

TEST(Furniture, FitsTheTrade) {
  const HouseRoom room = RoomFor(5.4f, 4.8f, 1.8f);
  const auto count = [&](Trade trade, Furniture::Kind kind) {
    return std::ranges::count(FurnitureOf(room, trade, 23), kind,
                              &Furniture::kind);
  };
  EXPECT_GE(count(nanommo::world::TRADE_BOOK, Furniture::Kind::kShelf), 4);
  EXPECT_EQ(count(nanommo::world::TRADE_HAMMER, Furniture::Kind::kAnvil), 1);
  EXPECT_GE(count(nanommo::world::TRADE_TANKARD, Furniture::Kind::kTable), 1);
  EXPECT_GE(count(nanommo::world::TRADE_SWORD, Furniture::Kind::kRack), 1);
}

TEST(Furniture, ComesInManyKindsOfHomes) {
  // The seeds of a town are often a dozen apart.
  std::map<Home, int> homes;
  for (uint32_t quirks = 11; quirks < 11 + 12 * 40; quirks += 12) {
    ++homes[nanommo::HomeOf(quirks, 0)];
  }
  EXPECT_EQ(homes.size(), 7u);
  for (const auto& [home, count] : homes) {
    EXPECT_LT(count, 14);
  }
}

TEST(Furniture, HasItsHearthInACornerOnTheGround) {
  int hearths = 0;
  ForEachRoom([&](const HouseRoom& room, const std::vector<Furniture>& pieces) {
    for (const Furniture& piece : pieces) {
      if (piece.kind == Furniture::Kind::kHearth) {
        ++hearths;
        // A side wall has a window in the middle, at most 0.95 m wide.
        EXPECT_LT(piece.ahead + piece.half_wide, -0.475f)
            << "in a room " << 2.0f * room.half_z << " m deep";
      }
    }
  });
  EXPECT_GT(hearths, 0);
}

TEST(Furniture, FillsTheStoreysAboveWithoutADoor) {
  for (const HouseRoom& room : Rooms()) {
    for (uint32_t quirks = 0; quirks < 12; ++quirks) {
      for (const int storey : {1, 2}) {
        const std::vector<Furniture> pieces =
            nanommo::UpstairsOf(room, quirks, storey);
        EXPECT_GE(std::ranges::count_if(pieces, Stands), 4);
        for (const Furniture& piece : pieces) {
          EXPECT_NE(piece.kind, Furniture::Kind::kHearth);
        }
      }
    }
  }
}

}  // namespace
