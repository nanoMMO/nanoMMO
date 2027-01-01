#include "client/scenery/sea.h"

#include <algorithm>
#include <memory>
#include <vector>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/territory.h"
#include "common/content/continent.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {
constexpr Camera3D kOutToSea{.position = {0.0f, 6.0f, -200.0f},
                             .target = {0.0f, 0.0f, -215.0f},
                             .up = {0.0f, 1.0f, 0.0f},
                             .fovy = 50.0f,
                             .projection = CAMERA_PERSPECTIVE};

std::vector<Color> Picture(const nanommo::Sea& sea, float seconds) {
  const RenderTexture2D target = LoadRenderTexture(64, 64);
  BeginTextureMode(target);
  ClearBackground(BLACK);
  BeginMode3D(kOutToSea);
  sea.Draw(kOutToSea, nanommo::LookOf(0).atmosphere, seconds);
  EndMode3D();
  EndTextureMode();
  Image image = LoadImageFromTexture(target.texture);
  Color* colors = LoadImageColors(image);
  std::vector<Color> picture(colors, colors + 64 * 64);
  UnloadImageColors(colors);
  UnloadImage(image);
  UnloadRenderTexture(target);
  return picture;
}

bool Match(const std::vector<Color>& a, const std::vector<Color>& b) {
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i].r != b[i].r || a[i].g != b[i].g || a[i].b != b[i].b) {
      return false;
    }
  }
  return true;
}

}  // namespace

TEST(Sea, MovesWithTheTime) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool programs;
  const nanommo::Sea sea(
      programs,
      nanommo::Terrain(
          1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT))),
      {.own = nanommo::LookOf(0).sea});

  const std::vector<Color> now = Picture(sea, 10.0f);

  EXPECT_TRUE(Match(now, Picture(sea, 10.0f)));
  EXPECT_FALSE(Match(now, Picture(sea, 10.5f)));
}

TEST(Sea, FoamsWhereAFallComesIn) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool programs;
  nanommo::Sea sea(
      programs,
      nanommo::Terrain(
          1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT))),
      {.own = nanommo::LookOf(0).sea});
  const std::vector<Color> calm = Picture(sea, 10.0f);
  const Vector3 across = {1.5f, 0.0f, 0.0f};

  sea.set_plunges({{{.at = {0.0f, 4.0f, -210.0f}, .across = across}}});
  EXPECT_TRUE(Match(calm, Picture(sea, 10.0f)));

  sea.set_plunges({{{.at = {0.0f, nanommo::Terrain::kSeaLevel, -210.0f},
                     .across = across}}});
  EXPECT_FALSE(Match(calm, Picture(sea, 10.0f)));
}

TEST(Sea, ShowsWhatStandsOverItUpsideDown) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool programs;
  const nanommo::Sea sea(programs, nanommo::Terrain(),
                         {.own = nanommo::LookOf(0).sea});
  const Vector3 eye = {0.0f, 4.0f, 0.0f};

  EXPECT_TRUE(sea.Shows({{-0.5f, 0.0f, 19.5f}, {0.5f, 2.0f, 20.5f}}, eye));
  EXPECT_FALSE(sea.Shows({{-0.5f, 0.0f, 2.5f}, {0.5f, 2.0f, 3.5f}}, eye));
  EXPECT_FALSE(sea.Shows({{-0.5f, -3.0f, 19.5f}, {0.5f, -1.0f, 20.5f}}, eye));
}

TEST(WaterAt, GoesDownToTheStillHeightAtABorder) {
  const nanommo::IslandShape shape =
      nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT));
  const nanommo::Terrain home(1, shape);
  const nanommo::Terrain next(2, shape, {.x = 0.0f, .z = 512.0f});
  const nanommo::SeaMix sea{.own = nanommo::LookOf(0).sea};
  const nanommo::Territory north{.south = 256.0f};
  const nanommo::Territory south{.north = 256.0f};
  float highest = 0.0f;
  for (float x = -200.0f; x <= 200.0f; x += 7.0f) {
    const auto at = [&](float z, const nanommo::Territory& territory) {
      return nanommo::WaterAt(home, sea, x, z, 5.0f, territory);
    };
    EXPECT_FLOAT_EQ(at(256.0f, north).y, 0.0f);
    EXPECT_FLOAT_EQ(nanommo::WaterAt(next, sea, x, 256.0f, 5.0f, south).y,
                    0.0f);
    const float inland = 256.0f - nanommo::kStills - 2.0f;
    EXPECT_EQ(at(inland, north).y, at(inland, {}).y);
    highest = std::max(highest, at(256.0f, {}).y);
  }
  EXPECT_GT(highest, 0.05f);
}

TEST(WaterAt, IsTheOpenSeasPastTheEndOfADyke) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain joined(1, nanommo::JoinedShapeOf(world, 0));
  const nanommo::Terrain alone(1, nanommo::PlainShape(world));
  ASSERT_GT(joined.Corner(joined.cells(), joined.cells()), 0.0f);
  const nanommo::SeaMix sea{.own = nanommo::LookOf(0).sea};
  float highest = 0.0f;
  for (float x = 262.0f; x <= 360.0f; x += 7.0f) {
    const float wave = nanommo::WaterAt(joined, sea, x, 256.0f, 5.0f).y;
    EXPECT_EQ(wave, nanommo::WaterAt(alone, sea, x, 256.0f, 5.0f).y);
    highest = std::max(highest, wave);
  }
  EXPECT_GT(highest, 0.05f);
}

TEST(SeaMixOf, CoolsLavaDownAtABorderWithWater) {
  const absl::StatusOr<nanommo::world::World> world =
      nanommo::ReadWorld(NANOMMO_CONTENT);
  ASSERT_TRUE(world.ok()) << world.status();
  nanommo::JoinLands(true);
  const auto mix = [&](const char* name) {
    const int land = nanommo::LandNamed(name);
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::JoinedShapeOf(*world, land),
                                   nanommo::Lands()[land].middle);
    return nanommo::SeaMixOf(nanommo::LookOf(land),
                             nanommo::Borderland(terrain, land, *world));
  };
  const nanommo::SeaMix lava = mix("Ashlands");
  const nanommo::SeaMix water = mix("Meadows");
  nanommo::JoinLands(false);

  EXPECT_FALSE(lava.mixed());
  ASSERT_TRUE(lava.cooling);
  EXPECT_EQ(lava.cooling->z, 256.0f);
  EXPECT_TRUE(lava.cooling->north);
  EXPECT_EQ(ColorToInt(lava.cooling->water), ColorToInt(water.own.deep));
  EXPECT_EQ(lava.cooling->glint, water.own.glint);
  EXPECT_TRUE(water.north);
  EXPECT_FALSE(water.cooling);
}

TEST(Waters, AreTheOpenSeaAndTheLandsOwn) {
  EXPECT_EQ(nanommo::Waters(nanommo::Terrain()).size(), 4u);

  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain meadows(1, nanommo::ShapeOf(world, 0));
  const std::vector<BoundingBox> waters = nanommo::Waters(meadows);
  const auto wet = [&waters](float x, float z) {
    return std::ranges::any_of(waters, [x, z](const BoundingBox& water) {
      return x >= water.min.x && x <= water.max.x && z >= water.min.z &&
             z <= water.max.z;
    });
  };
  for (float z = -250.0f; z <= 250.0f; z += 5.0f) {
    for (float x = -250.0f; x <= 250.0f; x += 5.0f) {
      if (meadows.Height(x, z) < nanommo::Terrain::kSeaLevel) {
        EXPECT_TRUE(wet(x, z)) << x << ", " << z;
      }
    }
  }
}
