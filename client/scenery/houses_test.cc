#include "client/scenery/houses.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "client/scenery/buildings.h"
#include "common/content/buildings.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

nanommo::Placed Placed(const std::string& text) {
  nanommo::world::Building building;
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(text, &building));
  nanommo::Placed placed{.building = nanommo::Filled(building),
                         .frame = {.origin = {3.0f, 1.0f, -2.0f}},
                         .foot = -0.4f};
  const nanommo::world::Building& filled = placed.building;
  placed.quirks = nanommo::QuirksOf(filled, {});
  placed.half_x = (filled.has_house() ? filled.house().width()
                                      : filled.clock_tower().width()) /
                  2.0f;
  placed.half_z = (filled.has_house() ? filled.house().depth()
                                      : filled.clock_tower().depth()) /
                  2.0f;
  return placed;
}

nanommo::BuiltParts Build(const nanommo::Placed& placed, float snow) {
  std::vector<nanommo::ClockFace> clocks;
  return placed.building.has_house()
             ? nanommo::BuildHouse(placed, snow)
             : nanommo::BuildClockTower(placed, snow, clocks);
}

using Corner = std::tuple<int, int, int>;

Corner CornerOf(Vector3 at) {
  const auto round = [](float value) {
    return static_cast<int>(std::lround(value * 2000.0f));
  };
  return {round(at.x), round(at.y), round(at.z)};
}

using Edges = std::map<std::pair<Corner, Corner>, int>;

Edges EdgesOf(const std::vector<nanommo::Face>& faces) {
  Edges edges;
  for (const nanommo::Face& face : faces) {
    const std::array<Corner, 3> corners = {CornerOf(face.a), CornerOf(face.b),
                                           CornerOf(face.c)};
    for (std::size_t k = 0; k < 3; ++k) {
      const Corner& from = corners.at(k);
      const Corner& to = corners.at((k + 1) % 3);
      if (from < to) {
        ++edges[{from, to}];
      } else if (to < from) {
        --edges[{to, from}];
      }
    }
  }
  std::erase_if(edges, [](const auto& edge) { return edge.second == 0; });
  return edges;
}

int Open(const nanommo::BuiltParts& parts) {
  const Edges inside = EdgesOf(parts.inside);
  return static_cast<int>(
      std::ranges::count_if(EdgesOf(parts.solid), [&](const auto& edge) {
        const auto behind = inside.find(edge.first);
        return behind == inside.end() || behind->second != -edge.second;
      }));
}

const std::vector<std::string>& Kinds() {
  static const auto* kinds = new std::vector<std::string>{
      "house { storeys: 1 }",
      "house { storeys: 3 gabled: true shopfront: true dormers: 2 }",
      "house { storeys: 2 oriel: true turret: true chimneys: 3 }",
      "house { storeys: 3 hipped: true crooked: 1.5 timbered: false }",
      "house { width: 5.2 height: 2.9 storeys: 2 passage: 2.5 crooked: 1.2 }",
      "clock_tower {}",
      "clock_tower { passage: 0 crooked: 1.5 }",
  };
  return *kinds;
}

float Away(const nanommo::Placed& placed, Vector3 at,
           const nanommo::Footprint& part) {
  const Vector3 to = Vector3Subtract(at, placed.frame.origin);
  const float x = std::abs(to.x - part.x) - part.half_x;
  const float z = std::abs(to.z - part.z) - part.half_z;
  return std::max(x, z);
}

}  // namespace

TEST(Houses, CloseEachSolid) {
  for (const std::string& kind : Kinds()) {
    for (const uint32_t seed : {3u, 4u, 5u}) {
      nanommo::Placed placed = Placed(kind);
      if (placed.building.has_house()) {
        placed.building.mutable_house()->set_seed(seed);
        placed.quirks = seed;
      }
      const nanommo::BuiltParts parts = Build(placed, 0.6f);
      ASSERT_GT(parts.solid.size(), 100u) << kind;
      EXPECT_EQ(Open(parts), 0) << kind << " with a seed of " << seed;
      nanommo::BuiltParts holed = parts;
      holed.solid.pop_back();
      EXPECT_EQ(Open(holed), 3) << kind;
      holed.solid = parts.solid;
      holed.inside.clear();
      EXPECT_GT(Open(holed), 20) << kind;
    }
  }
}

TEST(Houses, BuildAlikeFromTheSameNumbers) {
  for (const std::string& kind : Kinds()) {
    const nanommo::BuiltParts once = Build(Placed(kind), 0.6f);
    const nanommo::BuiltParts again = Build(Placed(kind), 0.6f);
    ASSERT_EQ(once.solid.size(), again.solid.size()) << kind;
    ASSERT_EQ(once.fine.size(), again.fine.size()) << kind;
    for (std::size_t k = 0; k < once.solid.size(); ++k) {
      ASSERT_TRUE(Vector3Equals(once.solid[k].a, again.solid[k].a)) << kind;
      ASSERT_TRUE(ColorIsEqual(once.solid[k].color, again.solid[k].color));
    }
  }
}

TEST(Houses, StandOnTheirFootprintsUpToAPlayersHead) {
  constexpr float kHead = 1.8f;
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  std::vector<nanommo::Placed> houses;
  for (const std::string& kind : Kinds()) {
    houses.push_back(Placed(kind));
  }
  for (const nanommo::world::Building& building :
       nanommo::LandOf(world, 0).town().buildings()) {
    if (building.has_house()) {
      std::string text;
      ASSERT_TRUE(google::protobuf::TextFormat::PrintToString(building, &text));
      nanommo::Placed placed = Placed(text);
      placed.building.set_x(0.0f);
      placed.building.set_z(0.0f);
      placed.building.set_facing(0.0f);
      houses.push_back(placed);
    }
  }
  ASSERT_GT(houses.size(), 20u);
  for (const nanommo::Placed& placed : houses) {
    const std::vector<nanommo::Footprint> footprints = nanommo::FootprintsOf(
        placed.building, nanommo::LandOf(world, 0).town());
    const nanommo::BuiltParts parts = Build(placed, 0.6f);
    std::vector<float> reached(footprints.size(), -10.0f);
    for (const nanommo::Face& face : parts.solid) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        if (at.y > placed.frame.origin.y + kHead) {
          continue;
        }
        float away = 10.0f;
        for (std::size_t k = 0; k < footprints.size(); ++k) {
          const float out = Away(placed, at, footprints[k]);
          away = std::min(away, out);
          if (out < 0.2f) {
            reached[k] = std::max(reached[k], out);
          }
        }
        ASSERT_LT(away, nanommo::Terrain::kBuildingRoom)
            << placed.building.DebugString() << at.x << ", " << at.y << ", "
            << at.z;
      }
    }
    // The steps up to a door may be shorter than the ground they take.
    EXPECT_GT(reached[0], -0.1f) << placed.building.DebugString();
  }
}

TEST(Houses, LeaveAPassageClearForARider) {
  const nanommo::Placed placed = Placed(
      "house { width: 5.2 height: 2.9 storeys: 2 passage: 2.5 crooked: 1.2 }");
  const nanommo::BuiltParts parts = Build(placed, 0.6f);
  for (const std::vector<nanommo::Face>* faces : {&parts.solid, &parts.trim}) {
    for (const nanommo::Face& face : *faces) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        const Vector3 to = Vector3Subtract(at, placed.frame.origin);
        EXPECT_FALSE(std::abs(to.x) < 0.8f && to.y > 0.05f && to.y < 2.2f)
            << to.x << ", " << to.y << ", " << to.z;
      }
    }
  }
}

TEST(Houses, HangTheLanternsOfAPassageBesideACamera) {
  for (const char* kind :
       {"house { width: 5.2 height: 2.9 storeys: 2 passage: 2.5 }",
        "clock_tower { crooked: 1.2 }"}) {
    const nanommo::Placed placed = Placed(kind);
    const nanommo::BuiltParts parts = Build(placed, 0.6f);
    int within = 0;
    for (const nanommo::Hung& lamp : parts.lamps) {
      const Vector3 hook = Vector3Subtract(lamp.at, placed.frame.origin);
      within += std::abs(hook.z) < 0.5f ? 1 : 0;
      for (const nanommo::Face& face : lamp.faces) {
        for (const Vector3& at : {face.a, face.b, face.c}) {
          const Vector3 to = Vector3Subtract(at, placed.frame.origin);
          EXPECT_TRUE(std::abs(to.x) > 0.7f) << kind << ", " << to.x;
        }
      }
    }
    EXPECT_EQ(within, 2) << kind;
  }
}

TEST(Houses, LightTheRoomThatPlayersWalkInto) {
  constexpr int kLamps = 2;
  constexpr int kHearths = 1;
  for (const std::string& kind : Kinds()) {
    nanommo::Placed placed = Placed(kind);
    if (!placed.building.has_house()) {
      continue;
    }
    for (const uint32_t seed : {3u, 4u, 5u, 6u}) {
      placed.building.mutable_house()->set_seed(seed);
      placed.quirks = seed;
      const nanommo::BuiltParts parts = Build(placed, 0.0f);
      const auto lamps = std::ranges::count_if(
          parts.lights, [](const nanommo::StillLight& light) {
            return light.indoors && !light.walls_alone;
          });
      if (placed.building.house().passage() > 0.0f) {
        EXPECT_EQ(lamps, 0) << kind;
      } else {
        EXPECT_GE(lamps, 1) << kind;
        EXPECT_LE(lamps, kLamps + kHearths) << kind;
      }
    }
  }
}

TEST(Houses, CountTheFacesOfTheirPartsInOrder) {
  for (const std::string& kind : Kinds()) {
    const nanommo::Placed placed = Placed(kind);
    const nanommo::BuiltParts parts = Build(placed, 0.6f);
    ASSERT_EQ(parts.cuts.empty(), !placed.building.has_house()) << kind;
    if (parts.cuts.empty()) {
      continue;
    }
    EXPECT_EQ(parts.cuts.front().solid, 0u);
    EXPECT_EQ(parts.cuts.front().inside, 0u);
    for (std::size_t k = 1; k < parts.cuts.size(); ++k) {
      const auto& before = parts.cuts[k - 1];
      const auto& cut = parts.cuts[k];
      EXPECT_LE(before.solid, cut.solid);
      EXPECT_LE(before.trim, cut.trim);
      EXPECT_LE(before.fine, cut.fine);
      EXPECT_LE(before.inside, cut.inside);
      EXPECT_LE(before.glass, cut.glass);
    }
    EXPECT_LE(parts.cuts.back().solid, parts.solid.size());
  }
}

TEST(Houses, InTheFileAreEachOfTheirOwn) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  std::set<std::size_t> sizes;
  std::set<int> trades;
  int houses = 0;
  for (const nanommo::Placed& placed :
       nanommo::PlaceBuildings(terrain, nanommo::LandOf(world, 0).town())) {
    if (placed.building.has_house()) {
      ++houses;
      const nanommo::BuiltParts parts = nanommo::BuildHouse(placed, 0.0f);
      sizes.insert(parts.solid.size() + parts.trim.size() + parts.fine.size());
      if (placed.building.house().sign() != nanommo::world::TRADE_NONE) {
        EXPECT_EQ(parts.signs.size(), 1u);
        trades.insert(placed.building.house().sign());
      }
    }
  }
  EXPECT_GE(houses, 18);
  EXPECT_EQ(sizes.size(), static_cast<std::size_t>(houses));
  EXPECT_EQ(trades.size(), 9u) << "one trade a sign";
}

TEST(Houses, WearSnowWhereTheresSnow) {
  const auto white = [](float snow) {
    const nanommo::BuiltParts parts = Build(Placed(Kinds()[1]), snow);
    int count = 0;
    for (const std::vector<nanommo::Face>* faces :
         {&parts.solid, &parts.trim, &parts.fine}) {
      count += static_cast<int>(
          std::ranges::count_if(*faces, [](const nanommo::Face& face) {
            return face.color.r > 175 && face.color.b >= face.color.r &&
                   face.color.a == 255;
          }));
    }
    return count;
  };
  EXPECT_EQ(white(0.0f), 0);
  EXPECT_GT(white(0.6f), 200);
}

TEST(Houses, AClockShowsItsHandsOnEachSide) {
  std::vector<nanommo::ClockFace> clocks;
  const nanommo::Placed placed = Placed("clock_tower {}");
  nanommo::BuildClockTower(placed, 0.0f, clocks);
  ASSERT_EQ(clocks.size(), 4u);
  for (const nanommo::ClockFace& clock : clocks) {
    EXPECT_GT(clock.at.y, placed.frame.origin.y + 8.0f);
    const Vector3 out = Vector3Subtract(clock.at, placed.frame.origin);
    EXPECT_GT(Vector3DotProduct(out, clock.out), 1.5f);
  }
}

TEST(Houses, ABentSpireHasItsTipOverItsHighestTiles) {
  std::vector<nanommo::ClockFace> clocks;
  const nanommo::Placed placed = Placed("clock_tower { crooked: 1.5 }");
  const nanommo::BuiltParts parts =
      nanommo::BuildClockTower(placed, 0.0f, clocks);
  Vector3 highest = placed.frame.origin;
  for (const nanommo::Face& face : parts.solid) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      highest = corner.y > highest.y ? corner : highest;
    }
  }
  ASSERT_TRUE(parts.tip.has_value());
  EXPECT_GT(parts.tip->y, highest.y);
  EXPECT_NEAR(parts.tip->x, highest.x, 0.3f);
  EXPECT_NEAR(parts.tip->z, highest.z, 0.3f);
  EXPECT_GT(std::hypot(parts.tip->x - placed.frame.origin.x,
                       parts.tip->z - placed.frame.origin.z),
            0.3f);
}
