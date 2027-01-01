#include "common/content/castle.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/model.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Masonry;

constexpr nanommo::Skin kPlain{};

class CastleScenery : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    const auto land = std::ranges::find(world.lands(), "Candlemere",
                                        &nanommo::world::Land::name);
    ASSERT_NE(land, world.lands().end());
    castle_ = new nanommo::castle::Castle(land->castle());
    storeys_ = new nanommo::Storeys({nanommo::PlanOf(*castle_).walk});
    model_ = new nanommo::CastleModel(
        nanommo::ModelOf(*castle_, *storeys_, nanommo::Look{}));
  }

  static void TearDownTestSuite() {
    delete model_;
    delete storeys_;
    delete castle_;
  }

  template <typename Visit>
  static void EachMesh(const Visit& visit) {
    for (const nanommo::CastleModel::Part& part : model_->parts) {
      visit(part.works.main);
      visit(part.works.fine);
    }
  }

  static nanommo::castle::Castle* castle_;
  static nanommo::Storeys* storeys_;
  static nanommo::CastleModel* model_;
};

nanommo::castle::Castle* CastleScenery::castle_ = nullptr;
nanommo::Storeys* CastleScenery::storeys_ = nullptr;
nanommo::CastleModel* CastleScenery::model_ = nullptr;

TEST_F(CastleScenery, HasNormalsAMeterLongAtFinitePlaces) {
  int bad = 0;
  EachMesh([&](const Masonry& mesh) {
    for (int k = 0; k < mesh.corners(); ++k) {
      const Vector3 at = mesh.At(k);
      if (std::abs(Vector3Length(mesh.NormalAt(k)) - 1.0f) > 0.01f ||
          !std::isfinite(at.x + at.y + at.z)) {
        if (++bad <= 5) {
          ADD_FAILURE() << "at " << at.x - castle_->x() << ", " << at.y << ", "
                        << at.z - castle_->z();
        }
      }
    }
  });
  EXPECT_EQ(bad, 0);
}

TEST_F(CastleScenery, StaysWithinItsTriangles) {
  int seen = 0;
  int near = 0;
  for (const nanommo::CastleModel::Part& part : model_->parts) {
    const int all = part.works.main.triangles() + part.works.fine.triangles();
    (part.near > 0.0f ? near : seen) +=
        part.near > 0.0f ? all : part.works.main.triangles();
  }
  EXPECT_LT(seen, 260000);
  EXPECT_LT(near, 1400000);
  RecordProperty("seen", seen);
  RecordProperty("near", near);
}

bool Hits(const Masonry& mesh, const Ray& ray, float far) {
  for (int k = 0; k + 2 < mesh.corners(); k += 3) {
    const RayCollision hit = GetRayCollisionTriangle(
        ray, mesh.At(k), mesh.At(k + 1), mesh.At(k + 2));
    if (hit.hit && hit.distance < far) {
      return true;
    }
  }
  return false;
}

TEST_F(CastleScenery, LeavesTheMiddleOfItsDoorwaysOpen) {
  const nanommo::CastlePlan plan = nanommo::PlanOf(*castle_);
  for (std::size_t k = 0; k < plan.walk.doorways.size(); ++k) {
    const nanommo::Doorway& door = plan.walk.doorways[k];
    const Vector3 way = door.along_x ? Vector3{1, 0, 0} : Vector3{0, 0, 1};
    const Vector3 from{door.x - 0.9f * way.x, door.sill + 1.5f,
                       door.z - 0.9f * way.z};
    bool hit = false;
    EachMesh([&](const Masonry& mesh) {
      hit = hit || Hits(mesh, {from, way}, 1.8f);
    });
    EXPECT_FALSE(hit) << "door " << k << " at " << door.x - castle_->x() << ", "
                      << door.z - castle_->z() << " over " << door.sill;
  }
}

TEST_F(CastleScenery, HasAFloorUnderWalkersFeetWhereTheyWalk) {
  const nanommo::Storeys::Bounds& bounds = storeys_->sites().front().bounds();
  int walked = 0;
  int off = 0;
  for (const int storey : storeys_->storeys()) {
    for (int k = 0; k < 240; ++k) {
      const float x =
          std::lerp(bounds.x0, bounds.x1, nanommo::Dice(70, k, storey + 2));
      const float z =
          std::lerp(bounds.z0, bounds.z1, nanommo::Dice(71, k, storey + 2));
      const std::optional<float> height = storeys_->Height(storey, x, z);
      // The bridge's paving is cambered, and has a separate test.
      if (storey == 0 || !height || storeys_->Blocked(x, z, *height)) {
        continue;
      }
      ++walked;
      const Ray down{{x, *height + 1.0f, z}, {0.0f, -1.0f, 0.0f}};
      float nearest = 100.0f;
      EachMesh([&](const Masonry& mesh) {
        for (int corner = 0; corner + 2 < mesh.corners(); corner += 3) {
          const RayCollision hit = GetRayCollisionTriangle(
              down, mesh.At(corner), mesh.At(corner + 1), mesh.At(corner + 2));
          if (hit.hit && hit.normal.y > 0.3f) {
            nearest = std::min(nearest, hit.distance);
          }
        }
      });
      if (std::abs(nearest - 1.0f) > 0.16f && ++off <= 6) {
        ADD_FAILURE() << "storey " << storey << " at " << x - castle_->x()
                      << ", " << z - castle_->z() << " is off by "
                      << 1.0f - nearest;
      }
    }
  }
  EXPECT_GT(walked, 60);
  EXPECT_EQ(off, 0);
}

TEST(Masonry, LeavesAGapInAFace) {
  Masonry mesh;
  const nanommo::Gap gap{
      .middle = 5.0f, .half = 1.0f, .sill = 1.0f, .spring = 2.0f, .top = 3.0f};
  nanommo::AddFace(
      mesh, nanommo::WallFrame::Flat({0, 0, 0}, {1, 0, 0}, {0, 0, 1}),
      {.u0 = 0.0f, .u1 = 10.0f, .v0 = 0.0f, .v1 = 4.0f, .gaps = {gap}}, kPlain);
  const auto hit = [&](float u, float v) {
    return Hits(mesh, {{u, v, 1.0f}, {0.0f, 0.0f, -1.0f}}, 2.0f);
  };
  EXPECT_FALSE(hit(5.0f, 1.5f));
  EXPECT_FALSE(hit(5.0f, 2.8f));
  EXPECT_TRUE(hit(5.9f, 2.9f));
  EXPECT_TRUE(hit(5.0f, 0.5f));
  EXPECT_TRUE(hit(5.0f, 3.5f));
  EXPECT_TRUE(hit(3.5f, 1.5f));
}

TEST(Masonry, LaysStonesUpToAGapAndLeavesItOpen) {
  const nanommo::WallFrame frame =
      nanommo::WallFrame::Flat({0, 0, 0}, {1, 0, 0}, {0, 0, 1});
  const nanommo::Gap arch{
      .middle = 3.0f, .half = 0.8f, .sill = 1.0f, .spring = 2.6f, .top = 3.6f};
  Masonry mesh;
  nanommo::AddStones(
      mesh, frame,
      {.u0 = 0.0f, .u1 = 6.0f, .v0 = 0.0f, .v1 = 4.5f, .gaps = {arch}},
      nanommo::Dressed{}, kPlain, 9);
  int proud = 0;
  int walled = 0;
  for (int i = 0; i < 60; ++i) {
    for (int j = 0; j < 45; ++j) {
      const float u = 0.05f + 0.1f * static_cast<float>(i);
      const float v = 0.05f + 0.1f * static_cast<float>(j);
      const Ray ray{{u, v, 1.0f}, {0.0f, 0.0f, -1.0f}};
      const bool hit = Hits(mesh, ray, 1.5f);
      if (std::abs(u - arch.middle) < arch.Reach(v) - 0.02f) {
        EXPECT_FALSE(hit) << "at " << u << ", " << v;
      } else if (std::abs(u - arch.middle) > arch.Reach(v) + 0.02f) {
        EXPECT_TRUE(hit) << "at " << u << ", " << v;
        ++walled;
        proud += Hits(mesh, ray, 0.98f) ? 1 : 0;
      }
    }
  }
  EXPECT_GT(proud, 8 * walled / 10);
}

TEST_F(CastleScenery, BurnsOneFireInAFireplace) {
  const nanommo::CastlePlan plan = nanommo::PlanOf(*castle_);
  const auto hearths =
      std::ranges::count(plan.fittings, nanommo::castle::Fitting::FIREPLACE,
                         &nanommo::CastleFitting::kind);
  std::size_t fires = 0;
  for (const nanommo::CastleModel::Part& part : model_->parts) {
    fires += part.works.fires.size();
  }
  EXPECT_GT(hearths, 0);
  EXPECT_EQ(fires, static_cast<std::size_t>(hearths));
}

TEST(Masonry, TurnsItsTrianglesToTheirNormals) {
  Masonry mesh;
  for (const float up : {1.0f, -1.0f}) {
    mesh.AddFlat({0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, up, 0}, kPlain);
  }
  ASSERT_EQ(mesh.triangles(), 2);
  for (int k = 0; k < mesh.corners(); k += 3) {
    const Vector3 across =
        Vector3CrossProduct(Vector3Subtract(mesh.At(k + 1), mesh.At(k)),
                            Vector3Subtract(mesh.At(k + 2), mesh.At(k)));
    EXPECT_GT(Vector3DotProduct(across, mesh.NormalAt(k)), 0.0f);
  }
}

TEST_F(CastleScenery, KeepsGrassOutOfTheWayInAndTheRooms) {
  const nanommo::Courts courts(*castle_);
  const float x = castle_->x();
  const float z = castle_->z();
  EXPECT_FALSE(courts.Grass(x, z + 50.0f));
  EXPECT_TRUE(courts.Built(x - 5.0f, z - 34.0f, 0.5f));
  EXPECT_TRUE(courts.Grass(x + 48.0f, z));
  EXPECT_TRUE(courts.Grass(x - 24.0f, z - 4.0f));
}

TEST_F(CastleScenery, PavesTheCourtsInCobblesUpToTheLawns) {
  const nanommo::Courts courts(*castle_);
  int stones = 0;
  int stray = 0;
  for (const nanommo::CastleModel::Part& part : model_->parts) {
    if (!part.flat) {
      continue;
    }
    EXPECT_EQ(part.works.main.triangles(), part.works.shut.triangles());
    const Masonry& cobbles = part.works.fine;
    for (int k = 0; k + 2 < cobbles.corners(); k += 3) {
      const Vector3 at =
          Vector3Scale(Vector3Add(Vector3Add(cobbles.At(k), cobbles.At(k + 1)),
                                  cobbles.At(k + 2)),
                       1.0f / 3.0f);
      if (at.z > courts.ground().y + courts.ground().height) {
        continue;
      }
      ++stones;
      stray +=
          (courts.Grass(at.x, at.z) && courts.Grass(at.x + 0.3f, at.z) &&
           courts.Grass(at.x - 0.3f, at.z) && courts.Grass(at.x, at.z + 0.3f) &&
           courts.Grass(at.x, at.z - 0.3f)) ||
          std::abs(at.y - courts.height()) > 0.12f;
    }
  }
  EXPECT_GT(stones, 50000);
  EXPECT_EQ(stray, 0);
}

TEST(Masonry, BuildsAShaftOfStonesWithinItsProfile) {
  Masonry mesh;
  const std::vector<Vector2> profile{{1.0f, 0.5f}, {0.8f, 6.0f}};
  nanommo::AddShaft(mesh, {2.0f, 1.0f, 3.0f}, profile, nanommo::Dressed(), 4);
  ASSERT_GT(mesh.triangles(), 500);
  for (int k = 0; k < mesh.corners(); ++k) {
    const Vector3 at = mesh.At(k);
    const float from_axis = std::hypot(at.x - 2.0f, at.z - 3.0f);
    EXPECT_GT(from_axis, 0.7f);
    EXPECT_LT(from_axis, 1.03f);
    EXPECT_GT(at.y, 1.49f);
    EXPECT_LT(at.y, 7.01f);
  }
}

TEST(CastleLights, ShowTheStoreyYouAreOnAndTheLanternsFromOutside) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed("Candlemere");
  nanommo::ProgramPool programs;
  const nanommo::Castle castle(programs, nanommo::LandOf(world, land).castle(),
                               {}, nanommo::Look{});
  const auto lamp =
      std::ranges::find_if(castle.lamps(), [&](const nanommo::Lamp& torch) {
        return castle.StoreyAt(torch.at).has_value();
      });
  ASSERT_NE(lamp, castle.lamps().end());
  const Vector3 you = Vector3Add(lamp->at, {0.0f, -1.0f, 0.0f});
  const Vector2 storey = *castle.StoreyAt(lamp->at);

  std::vector<nanommo::PointLight> inside = {
      {.at = you, .color = {1.0f, 1.0f, 1.0f}, .reach = 5.0f},
      {.at = {you.x, storey.x - 3.0f, you.z},
       .color = {1.0f, 1.0f, 1.0f},
       .reach = 5.0f}};
  castle.Lights(you, 1.0f, storey, 1.0f, 0.0f, inside);
  EXPECT_EQ(inside[0].color[0], 1.0f);
  EXPECT_EQ(inside[1].color[0], 0.0f);
  EXPECT_TRUE(std::ranges::any_of(inside, [&](const auto& light) {
    return light.painted && Vector3Distance(light.at, lamp->at) < 0.01f;
  }));
  for (const nanommo::PointLight& light : inside) {
    if (light.painted) {
      EXPECT_GT(light.at.y, storey.x - 1.0f);
      EXPECT_LT(light.at.y, storey.y + 1.0f);
    }
  }

  const Vector3 near_lantern = castle.lanterns().front().at;
  std::vector<nanommo::PointLight> by_day;
  castle.Lights(near_lantern, 0.0f, storey, 0.0f, 0.0f, by_day);
  EXPECT_TRUE(by_day.empty());
  std::vector<nanommo::PointLight> by_night;
  castle.Lights(near_lantern, 0.0f, storey, 1.0f, 0.0f, by_night);
  EXPECT_FALSE(by_night.empty());
}

}  // namespace
