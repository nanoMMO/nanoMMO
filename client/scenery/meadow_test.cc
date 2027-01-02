#include "client/scenery/meadow.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gtest/gtest.h"

#include "client/scenery/campfires.h"
#include "client/scenery/roads.h"
#include "common/content/plowed_fields.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

struct Sown {
  nanommo::Terrain terrain;
  nanommo::Meadow meadow;
};

Sown Sow(const nanommo::world::World& world, int land,
         const nanommo::world::Turf& turf) {
  const nanommo::Terrain terrain(
      1 + nanommo::Lands()[static_cast<std::size_t>(land)].seed,
      nanommo::ShapeOf(world, land));
  return {.terrain = terrain,
          .meadow = nanommo::Meadow(terrain, turf, nanommo::LandOf(world, land),
                                    land)};
}

Sown Sow(const nanommo::world::World& world, int land) {
  return Sow(world, land, nanommo::BiomeOf(land).turf());
}

template <typename Visit>
void Each(const nanommo::Meadow& meadow, const Visit& visit) {
  const float half =
      static_cast<float>(meadow.side()) * nanommo::Meadow::kCell / 2.0f;
  for (int j = 0; j < meadow.side(); ++j) {
    for (int i = 0; i < meadow.side(); ++i) {
      visit(meadow.spots()[static_cast<std::size_t>(j * meadow.side() + i)],
            (static_cast<float>(i) + 0.5f) * nanommo::Meadow::kCell - half,
            (static_cast<float>(j) + 0.5f) * nanommo::Meadow::kCell - half);
    }
  }
}

float Covered(const nanommo::Meadow& meadow) {
  float sum = 0.0f;
  for (const nanommo::Meadow::Spot& spot : meadow.spots()) {
    sum += spot.cover;
  }
  return sum;
}

}  // namespace

TEST(Meadow, ThinsUnderTreesAsItsShadeSays) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::world::Turf turf = nanommo::BiomeOf(0).turf();
  turf.set_shade(0.0f);
  const Sown sunny = Sow(world, 0, turf);
  turf.set_shade(1.0f);
  const Sown shady = Sow(world, 0, turf);
  EXPECT_LT(Covered(shady.meadow), Covered(sunny.meadow));
  for (const nanommo::Tree& tree : shady.terrain.trees()) {
    const float by = tree.x + nanommo::Terrain::TrunkReach(tree) + 1.5f;
    EXPECT_LE(shady.meadow.At(by, tree.z).cover, 0.55f);
    EXPECT_LE(shady.meadow.At(by, tree.z).tall, 0.05f);
  }
}

TEST(Meadow, KnowsHowFarTheNearestTreeOrStoneWallIs) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const Sown sown = Sow(world, 0);
  ASSERT_FALSE(sown.terrain.trees().empty());
  for (const nanommo::Tree& tree : sown.terrain.trees()) {
    EXPECT_LT(sown.meadow.At(tree.x, tree.z).wood, 0.24f);
  }
  Each(sown.meadow, [&](const nanommo::Meadow::Spot& spot, float x, float z) {
    float nearest = nanommo::Meadow::kNear;
    for (const nanommo::Tree& tree : sown.terrain.trees()) {
      nearest =
          std::min(nearest, std::hypot(x - tree.x, z - tree.z) -
                                0.75f * nanommo::Terrain::TrunkReach(tree));
    }
    const nanommo::Town& town = sown.terrain.shape().town;
    if (std::min(std::abs(x), std::abs(z)) > town.way_in / 2.0f) {
      const nanommo::LocalPlace at{x, z};
      const float past =
          (std::hypot(x, z) - sown.terrain.TownEdge(x, z)) * town.Square(at);
      nearest = std::min(
          nearest, past < 0.0f ? -town.wall_in - past : past - town.wall_out);
    }
    ASSERT_NEAR(spot.wood, std::max(nearest, 0.0f), 1e-3f) << x << " " << z;
  });
}

TEST(Meadow, GrowsUpToAStoneWall) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const Sown sown = Sow(world, 0);
  int beside = 0;
  Each(sown.meadow, [&](const nanommo::Meadow::Spot& spot, float x, float z) {
    const float past = std::hypot(x, z) - sown.terrain.TownEdge(x, z);
    beside += past > 0.7f && past < 1.2f && spot.cover > 0.3f;
  });
  EXPECT_GT(beside, 25);
}

TEST(Meadow, KeepsOffRoads) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land own = nanommo::LandOf(world, 0);
  const Sown sown = Sow(world, 0);
  ASSERT_FALSE(own.roads().empty());
  for (const nanommo::world::Road& road : own.roads()) {
    for (const nanommo::RoadStep& step : nanommo::RoadPath(road)) {
      EXPECT_LT(sown.meadow.At(step.at.x, step.at.y).cover, 0.3f)
          << step.at.x << " " << step.at.y;
    }
  }
}

TEST(Meadow, IsBareOnPlowedGround) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land own = nanommo::LandOf(world, 0);
  const Sown sown = Sow(world, 0);
  ASSERT_FALSE(own.plowed_fields().empty());
  for (const nanommo::world::PlowedField& field : own.plowed_fields()) {
    const nanommo::FieldPlan plan(field);
    Each(sown.meadow, [&](const nanommo::Meadow::Spot& spot, float x, float z) {
      if (plan.FromFurrows(x, z) < -1.0f) {
        EXPECT_EQ(spot.cover, 0.0f) << x << " " << z;
      }
    });
  }
}

TEST(Meadow, GrowsAlikeFromOneSeed) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const Sown once = Sow(world, 0);
  const Sown again = Sow(world, 0);
  ASSERT_EQ(once.meadow.spots().size(), again.meadow.spots().size());
  for (std::size_t k = 0; k < once.meadow.spots().size(); ++k) {
    EXPECT_EQ(once.meadow.spots()[k].cover, again.meadow.spots()[k].cover);
    EXPECT_EQ(once.meadow.spots()[k].tall, again.meadow.spots()[k].tall);
  }
}

TEST(Meadow, KeepsOffWaterBuildingsGatesAndFires) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  for (int land = 0; land < world.lands_size(); ++land) {
    SCOPED_TRACE(world.lands(land).name());
    const nanommo::world::Turf& turf = nanommo::BiomeOf(land).turf();
    const Sown sown = Sow(world, land);
    const std::vector<Vector3> fires = nanommo::CampfireSpots(
        sown.terrain, nanommo::LandOf(world, land).town());
    int grown = 0;
    Each(sown.meadow, [&](const nanommo::Meadow::Spot& spot, float x, float z) {
      if (spot.cover <= 0.02f) {
        return;
      }
      ++grown;
      const float height = sown.terrain.Height(x, z);
      EXPECT_GT(height, turf.lowest());
      EXPECT_LT(height, turf.highest());
      EXPECT_FALSE(sown.terrain.InABuilding(x, z)) << x << ", " << z;
      EXPECT_FALSE(sown.terrain.InTheWall(x, z)) << x << ", " << z;
      for (const nanommo::Gate& gate : nanommo::Gates()) {
        if (gate.land == land) {
          EXPECT_GT(std::hypot(gate.place.x - x, gate.place.z - z), 5.5f);
        }
      }
      for (const Vector3& fire : fires) {
        EXPECT_GT(std::hypot(fire.x - x, fire.z - z), 1.5f);
      }
    });
    if (nanommo::BiomeOf(land).has_turf()) {
      EXPECT_GT(grown, 100);
    } else {
      EXPECT_EQ(grown, 0);
    }
  }
}

TEST(Meadow, GrowsThickInTheMeadowsAndThinInTheOtherLands) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const float meadows = Covered(Sow(world, 0).meadow);
  EXPECT_GT(meadows, 1.9f * Covered(Sow(world, 1).meadow));
  EXPECT_GT(meadows, 5.0f * Covered(Sow(world, 2).meadow));
}

TEST(Meadow, GrowsTallOnTheShareTheTurfGives) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::world::Turf turf = nanommo::BiomeOf(1).turf();
  turf.set_cover(1.0f);
  for (const float share : {0.0f, 0.4f, 1.0f}) {
    turf.set_tall(share);
    float tall = 0.0f;
    float all = 0.0f;
    const Sown sown = Sow(world, 1, turf);
    Each(sown.meadow, [&](const nanommo::Meadow::Spot& spot, float x, float z) {
      if (spot.cover > 0.99f && std::hypot(x, z) > 30.0f) {
        tall += spot.tall;
        all += 1.0f;
      }
    });
    EXPECT_NEAR(tall / all, share, 0.1f);
  }
}

TEST(Meadow, FollowsThePastures) {
  nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::world::Land& land = *world.mutable_lands(1);
  const auto fence = [&land](float x, nanommo::world::Pasture::Grass grass) {
    nanommo::world::Pasture& pasture = *land.add_pastures();
    pasture.set_x(x);
    pasture.set_z(20.0f);
    pasture.set_across(20.0f);
    pasture.set_grass(grass);
  };
  nanommo::world::Turf turf = nanommo::BiomeOf(1).turf();
  turf.set_cover(1.0f);
  const Sown before = Sow(world, 1, turf);
  fence(-30.0f, nanommo::world::Pasture::TALL);
  fence(0.0f, nanommo::world::Pasture::BARE);
  fence(30.0f, nanommo::world::Pasture::LOW);
  const Sown after = Sow(world, 1, turf);
  for (const float x : {-32.0f, -30.0f, -28.0f}) {
    const float cover = before.meadow.At(x, 20.0f).cover;
    EXPECT_FLOAT_EQ(after.meadow.At(x, 20.0f).cover, cover);
    if (cover > 0.0f) {
      EXPECT_FLOAT_EQ(after.meadow.At(x, 20.0f).tall, 1.0f);
    }
  }
  EXPECT_FLOAT_EQ(after.meadow.At(0.0f, 20.0f).cover, 0.0f);
  EXPECT_FLOAT_EQ(after.meadow.At(30.0f, 20.0f).tall, 0.0f);
}

TEST(Meadow, IsBareWithoutATurf) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  EXPECT_EQ(Covered(Sow(world, 0, nanommo::world::Turf()).meadow), 0.0f);
}
