#include "client/ui/map.h"

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/ui/game_menu.h"
#include "client/ui/theme.h"
#include "common/content/content.h"
#include "common/content/continent.h"
#include "common/content/world.h"
#include "common/terrain/bridges.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::LandMap;
using nanommo::MapSpot;
using nanommo::MapTile;
using nanommo::MapView;
using nanommo::Place;
using nanommo::SpotAt;

constexpr std::array<MapTile, 2> kTiles{
    {{.land = 0, .middle = {.x = 0.0f, .z = 0.0f}, .half = 256.0f},
     {.land = 3, .middle = {.x = 0.0f, .z = 512.0f}, .half = 256.0f}}};

TEST(MapSpot, IsCountedFromTheMiddleOfItsLand) {
  const std::optional<MapSpot> here = SpotAt({.x = 12.0f, .z = -40.0f}, kTiles);
  ASSERT_TRUE(here);
  EXPECT_EQ(here->land, 0);
  EXPECT_FLOAT_EQ(here->at.x, 12.0f);
  EXPECT_FLOAT_EQ(here->at.z, -40.0f);
  const std::optional<MapSpot> next = SpotAt({.x = 12.0f, .z = 472.0f}, kTiles);
  ASSERT_TRUE(next);
  EXPECT_EQ(next->land, 3);
  EXPECT_FLOAT_EQ(next->at.x, 12.0f);
  EXPECT_FLOAT_EQ(next->at.z, -40.0f);
}

TEST(MapSpot, IsUnsetPastTheEdgesOfTheLands) {
  EXPECT_FALSE(SpotAt({.x = 257.0f, .z = 0.0f}, kTiles));
  EXPECT_FALSE(SpotAt({.x = 0.0f, .z = -257.0f}, kTiles));
  EXPECT_FALSE(SpotAt({.x = 0.0f, .z = 769.0f}, kTiles));
  EXPECT_FALSE(SpotAt({}, {}));
}

TEST(MapView, FindsThePlaceUnderAPointOfATurnedMap) {
  const MapView view{.centre = {.x = 30.0f, .z = -12.0f},
                     .origin = {640.0f, 400.0f},
                     .scale = 2.5f,
                     .turn = 0.7f};
  const Place under = view.Under(view(81.0f, 44.0f));
  EXPECT_NEAR(under.x, 81.0f, 0.001f);
  EXPECT_NEAR(under.z, 44.0f, 0.001f);
}

constexpr ImVec2 kScreen{1280.0f, 800.0f};
constexpr nanommo::MenuPage kPage{.min = {300.0f, 60.0f},
                                  .max = {1240.0f, 760.0f}};

class MapPage : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = kScreen;
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());

    nanommo::JoinLands(true);
    terrains_ = nanommo::JoinedTerrainsOf(content_.world, 1);
    ASSERT_GT(terrains_.size(), 1u);
    map_ = std::make_unique<LandMap>();
    for (const nanommo::Terrain& terrain : terrains_) {
      const int land = terrain.shape().join.land;
      map_->Add(terrain, land,
                nanommo::LandAt(nanommo::JoinedLandOf(content_.world, land),
                                terrain.middle()));
    }
    const nanommo::Terrain& first = terrains_.front();
    map_->Show(first, first.shape().join.land);
    nanommo::Figure you;
    you.you = true;
    you.position = {first.middle().x, 0.0f, first.middle().z};
    figures_.push_back(you);
  }

  void TearDown() override {
    map_.reset();
    if (ImGui::GetCurrentContext() != nullptr) {
      ImGui::DestroyContext();
    }
    nanommo::JoinLands(false);
  }

  void Frame(ImVec2 mouse, bool down = false, float wheel = 0.0f) {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize(kScreen);
    ImGui::Begin("page", nullptr, ImGuiWindowFlags_NoDecoration);
    map_->BuildPage(kPage, figures_, wheel);
    ImGui::End();
    ImGui::Render();
  }

  std::optional<Place> Click(ImVec2 at) {
    Frame(at);
    Frame(at);
    Frame(at, true);
    Frame(at);
    return map_->TakeWalk();
  }

  const nanommo::Content content_ = *nanommo::ReadContent(NANOMMO_CONTENT);
  std::unique_ptr<nanommo::Window> window_;
  std::vector<nanommo::Terrain> terrains_;
  std::unique_ptr<LandMap> map_;
  std::vector<nanommo::Figure> figures_;
};

TEST_F(MapPage, PointsAtThePlaceThatAClickWalksToInEachLandAndZoom) {
  constexpr ImVec2 kMiddle{770.0f, 400.0f};
  std::set<int> lands;
  Frame(kMiddle);
  Frame(kMiddle, false, -20.0f);
  for (int zoom = 0; zoom < 6; ++zoom) {
    for (float y = 20.0f; y < kScreen.y; y += 95.0f) {
      for (const float x : {420.0f, 700.0f, 770.0f, 1100.0f}) {
        const std::optional<Place> walk = Click({x, y});
        ASSERT_TRUE(walk) << x << ", " << y;
        const std::optional<MapSpot> spot = map_->pointed();
        if (!spot) {
          continue;
        }
        lands.insert(spot->land);
        const Place middle = nanommo::Lands()[spot->land].middle;
        EXPECT_NEAR(middle.x + spot->at.x, walk->x, 0.01f);
        EXPECT_NEAR(middle.z + spot->at.z, walk->z, 0.01f);
      }
    }
    Frame(kMiddle, false, 2.0f);
  }
  EXPECT_EQ(lands.size(), terrains_.size());
}

TEST_F(MapPage, PointsNowhereOverTheTabsAndPastTheEdgeOfTheLands) {
  constexpr ImVec2 kMiddle{770.0f, 400.0f};
  Frame(kMiddle);
  Frame(kMiddle);
  EXPECT_TRUE(map_->pointed());
  Frame({40.0f, 400.0f});
  EXPECT_FALSE(map_->pointed());
  Frame(kMiddle, false, -20.0f);
  Frame({1270.0f, 400.0f});
  EXPECT_FALSE(map_->pointed());
}

TEST_F(MapPage, WalksOntoTheDeckOfABridgeItShows) {
  const nanommo::WorldGround ground(terrains_);
  const nanommo::Terrain& meadows = ground.Of(nanommo::LandNamed("Meadows"));
  ASSERT_FALSE(meadows.bridges().empty());
  for (const nanommo::Bridge& bridge : meadows.bridges()) {
    const auto standing = [&](float along, float across) {
      const auto [x, z] = bridge.At(along, across);
      return nanommo::StandingOnMap(ground, {.x = x, .z = z});
    };
    for (float along = 1.0f; along < bridge.length() - 1.0f; along += 1.0f) {
      for (const float across : {-1.8f, 0.0f, 1.8f}) {
        const std::optional<nanommo::Position> deck = standing(along, across);
        ASSERT_TRUE(deck) << along;
        EXPECT_EQ(deck->storey, nanommo::Bridge::kStorey) << along;
      }
    }
    const std::optional<nanommo::Position> bank = standing(1.0f, 4.0f);
    EXPECT_TRUE(!bank || bank->storey == 0);
  }
}

TEST_F(MapPage, WalksToEachOfTheJoinedLandsFromAnother) {
  const nanommo::WorldGround ground(terrains_);
  for (const nanommo::Terrain& land : ground.tiles()) {
    int found = 0;
    for (float aside = -60.0f; aside <= 60.0f; aside += 20.0f) {
      const nanommo::Position at{.x = land.middle().x + aside,
                                 .z = land.middle().z + 70.0f};
      found += nanommo::StandingOnMap(ground, at).has_value() ? 1 : 0;
    }
    EXPECT_GT(found, 0) << land.middle().z;
  }
}

TEST_F(MapPage, SwimsToTheDeepWaterOfEachJoinedLandInAFewClicks) {
  const nanommo::WorldGround ground(terrains_);
  nanommo::Paths paths(ground);
  const nanommo::Position from =
      nanommo::PositionOf(ground.Of(nanommo::LandNamed("Meadows")).middle());
  int seas = 0;
  for (const nanommo::Terrain& land : ground.tiles()) {
    if (land.shape().liquid.lava()) {
      continue;
    }
    SCOPED_TRACE(land.middle().z);
    int swum = 0;
    for (float aside = -248.0f; aside <= 248.0f; aside += 62.0f) {
      for (float ahead = -248.0f; ahead <= 248.0f; ahead += 62.0f) {
        const nanommo::Position at{.x = land.middle().x + aside,
                                   .z = land.middle().z + ahead};
        if (!land.Swimmable(at.x.metres(), at.z.metres())) {
          continue;
        }
        SCOPED_TRACE(testing::Message() << aside << ", " << ahead);
        const std::optional<nanommo::Position> to =
            nanommo::StandingOnMap(ground, at);
        ASSERT_TRUE(to);
        EXPECT_FALSE(land.OnSkyIsland(*to));
        if (to->storey != 0) {
          continue;
        }
        // A search ends as near as it got after Paths::kMostSearched squares.
        nanommo::Position here = from;
        for (int click = 0; click < 3 && here != *to; ++click) {
          const std::vector<nanommo::Position> way =
              paths.Route(ground, here, *to, nanommo::Paths::Swims::kYes);
          ASSERT_FALSE(way.empty());
          here = way.back();
        }
        EXPECT_NEAR(here.x.metres(), to->x.metres(), 1.0f);
        EXPECT_NEAR(here.z.metres(), to->z.metres(), 1.0f);
        ++swum;
      }
    }
    EXPECT_GT(swum, 0);
    ++seas;
  }
  EXPECT_EQ(seas, 2);
}

TEST_F(MapPage, StaysOutOfTheCurrentAtTheEdgeOfTheSea) {
  const nanommo::WorldGround ground(terrains_);
  const nanommo::Terrain& meadows = ground.Of(nanommo::LandNamed("Meadows"));
  const nanommo::Position at{.x = 250.0f, .z = meadows.middle().z};
  ASSERT_TRUE(meadows.Swimmable(at.x.metres(), at.z.metres()));
  const std::optional<nanommo::Position> to =
      nanommo::StandingOnMap(ground, at);
  ASSERT_TRUE(to);
  EXPECT_LT(to->x.metres(),
            ground.reach_x() - meadows.shape().liquid.current_from);
  EXPECT_GT(to->x.metres(), 200.0f);
  EXPECT_EQ(to->z, at.z);
}

TEST_F(MapPage, StaysOutOfLava) {
  const nanommo::WorldGround ground(terrains_);
  const nanommo::Terrain& ashlands = ground.Of(nanommo::LandNamed("Ashlands"));
  int lava = 0;
  for (float aside = -240.0f; aside <= 240.0f; aside += 8.0f) {
    for (float ahead = -240.0f; ahead <= 240.0f; ahead += 8.0f) {
      const nanommo::Position at{.x = ashlands.middle().x + aside,
                                 .z = ashlands.middle().z + ahead};
      if (!ashlands.Swimmable(at.x.metres(), at.z.metres())) {
        continue;
      }
      ++lava;
      const std::optional<nanommo::Position> to =
          nanommo::StandingOnMap(ground, at);
      EXPECT_TRUE(!to || ground.At(*to).Walkable(*to))
          << aside << ", " << ahead;
    }
  }
  EXPECT_GT(lava, 0);
}

TEST_F(MapPage, AsksForThePersonWhoseMarkIsClicked) {
  constexpr ImVec2 kMiddle{770.0f, 400.0f};
  Frame(kMiddle);
  const std::optional<Place> ground = Click(kMiddle);
  ASSERT_TRUE(ground);
  EXPECT_EQ(map_->TakeNpc(), 0u);

  nanommo::Figure guard;
  guard.id = 9;
  guard.npc = true;
  guard.name = "Guard";
  guard.position = {ground->x, 0.0f, ground->z};
  figures_.push_back(guard);
  EXPECT_TRUE(Click(kMiddle));
  EXPECT_EQ(map_->TakeNpc(), 0u);

  figures_.back().talks = true;
  EXPECT_FALSE(Click(kMiddle));
  EXPECT_EQ(map_->TakeNpc(), 9u);
  EXPECT_TRUE(Click({kMiddle.x + 11.0f, kMiddle.y}));

  figures_.back().mark = '!';
  for (const ImVec2 off : {ImVec2{9.0f, 0.0f}, ImVec2{8.0f, -8.0f},
                           ImVec2{12.0f, 18.0f}, ImVec2{0.0f, 22.0f}}) {
    EXPECT_FALSE(Click({kMiddle.x + off.x, kMiddle.y + off.y})) << off.x;
    EXPECT_EQ(map_->TakeNpc(), 9u) << off.x;
  }
  EXPECT_TRUE(Click({kMiddle.x, kMiddle.y - 20.0f}));
  EXPECT_EQ(map_->TakeNpc(), 0u);

  figures_.back().mark = 0;
  figures_.back().animal = true;
  EXPECT_TRUE(Click(kMiddle));
  EXPECT_EQ(map_->TakeNpc(), 0u);
}

TEST_F(MapPage, PutsANameOverItsMarkWhenAnotherMarkIsBelow) {
  constexpr ImVec2 kMiddle{770.0f, 470.0f};
  constexpr ImVec2 kOver{kMiddle.x, kMiddle.y - 24.0f};
  Frame(kMiddle);
  const std::optional<Place> ground = Click(kMiddle);
  const std::optional<Place> below = Click({kMiddle.x, kMiddle.y + 26.0f});
  ASSERT_TRUE(ground && below);
  const auto add = [this](uint32_t id, const Place& at) {
    nanommo::Figure npc;
    npc.id = id;
    npc.npc = true;
    npc.talks = true;
    npc.mark = '!';
    npc.name = "Storyteller";
    npc.position = {at.x, 0.0f, at.z};
    figures_.push_back(npc);
  };
  add(9, *ground);
  EXPECT_TRUE(Click(kOver));
  EXPECT_EQ(map_->TakeNpc(), 0u);

  add(10, *below);
  EXPECT_FALSE(Click(kOver));
  EXPECT_EQ(map_->TakeNpc(), 9u);
}

TEST_F(MapPage, TakesAClickOnTheNameOfATraderOnceTheMapIsClose) {
  constexpr ImVec2 kMiddle{770.0f, 400.0f};
  constexpr ImVec2 kName{kMiddle.x + 14.0f, kMiddle.y + 22.0f};
  Frame(kMiddle);
  const std::optional<Place> ground = Click(kMiddle);
  ASSERT_TRUE(ground);
  nanommo::Figure merchant;
  merchant.id = 9;
  merchant.npc = true;
  merchant.name = "Merchant";
  merchant.position = {ground->x, 0.0f, ground->z};
  merchant.sells.emplace_back();
  figures_.push_back(merchant);
  EXPECT_FALSE(Click({kMiddle.x + 15.0f, kMiddle.y}));
  EXPECT_EQ(map_->TakeNpc(), 9u);
  EXPECT_TRUE(Click(kName));
  EXPECT_EQ(map_->TakeNpc(), 0u);

  Frame(kMiddle, false, 20.0f);
  EXPECT_FALSE(Click(kName));
  EXPECT_EQ(map_->TakeNpc(), 9u);
}

TEST_F(MapPage, WalksBesideAHouseThatIsClicked) {
  const nanommo::WorldGround ground(terrains_);
  const nanommo::Terrain& meadows = ground.Of(nanommo::LandNamed("Meadows"));
  ASSERT_FALSE(meadows.footprints().empty());
  for (const nanommo::Footprint& house : meadows.footprints()) {
    const nanommo::Position at{.x = house.x, .z = house.z};
    const std::optional<nanommo::Position> to =
        nanommo::StandingOnMap(ground, at);
    ASSERT_TRUE(to) << house.x << ", " << house.z;
    EXPECT_TRUE(meadows.Walkable(*to));
  }
}

TEST_F(MapPage, OpensOnAllRoomsOfADungeonUnderTheGround) {
  nanommo::JoinLands(false);
  const int land = nanommo::LandNamed("Crypt");
  const nanommo::world::Land& entry = content_.world.lands(land);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                 nanommo::ShapeOf(content_.world, land));
  map_ = std::make_unique<LandMap>();
  map_->Add(terrain, land, entry);
  map_->Show(terrain, land);
  figures_.front().position = {0.0f, 0.0f, 0.0f};
  const std::optional<Place> first = Click({500.0f, 30.0f});
  const std::optional<Place> last = Click({1200.0f, 770.0f});
  ASSERT_TRUE(first && last);
  for (const nanommo::castle::Wing& wing : entry.castle().wings()) {
    EXPECT_LT(first->x, wing.in().x0()) << wing.name();
    EXPECT_LT(first->z, wing.in().z0()) << wing.name();
    EXPECT_GT(last->x, wing.in().x1()) << wing.name();
    EXPECT_GT(last->z, wing.in().z1()) << wing.name();
  }
}

TEST_F(MapPage, FollowsADragWithThePlaceUnderThePointer) {
  constexpr ImVec2 kFrom{770.0f, 400.0f};
  constexpr ImVec2 kTo{770.0f, 340.0f};
  Frame(kFrom);
  Frame(kFrom, false, 4.0f);
  Frame(kFrom);
  const std::optional<MapSpot> before = map_->pointed();
  ASSERT_TRUE(before);
  Frame(kFrom, true);
  Frame(kTo, true);
  const std::optional<MapSpot> after = map_->pointed();
  ASSERT_TRUE(after);
  EXPECT_EQ(after->land, before->land);
  EXPECT_NEAR(after->at.x, before->at.x, 0.01f);
  EXPECT_NEAR(after->at.z, before->at.z, 0.01f);
}

}  // namespace
