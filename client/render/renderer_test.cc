#include "client/render/renderer.h"

#include <algorithm>
#include <array>
#include <memory>
#include <set>
#include <vector>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/limbs.h"
#include "client/platform/window.h"
#include "client/render/offscreen.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"

TEST(Renderer, ClearsToTheBackgroundColor) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});

  target.Render(renderer);

  const nanommo::Pixel expected{30, 144, 255, 255};
  EXPECT_EQ(target.ReadPixel(0, 0), expected);
  EXPECT_EQ(target.ReadPixel(63, 63), expected);
}

TEST(Renderer, DrawsACubeInTheMiddle) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_cubes({{.color = Color{255, 0, 0, 255}}});

  target.Render(renderer);

  const nanommo::Pixel middle = target.ReadPixel(32, 32);
  EXPECT_GT(middle.r, 20);
  EXPECT_EQ(middle.g, 0);
  EXPECT_EQ(middle.b, 0);
  EXPECT_EQ(target.ReadPixel(0, 0), (nanommo::Pixel{30, 144, 255, 255}));
}

TEST(Renderer, DrawsTheSameAfterADryRun) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_cubes({{.color = Color{255, 0, 0, 255}}});
  const auto pixels = [&] {
    target.Render(renderer);
    std::vector<nanommo::Pixel> all;
    all.reserve(64 * 64);
    for (int k = 0; k < 64 * 64; ++k) {
      all.push_back(target.ReadPixel(k % 64, k / 64));
    }
    return all;
  };
  const std::vector<nanommo::Pixel> before = pixels();

  renderer.DrawAhead();

  EXPECT_EQ(pixels(), before);
}

TEST(Renderer, DrawsTheTerrainBelowTheSky) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_camera({.position = {0.0f, 10.0f, 0.0f},
                       .target = {0.0f, 10.0f, 100.0f},
                       .up = {0.0f, 1.0f, 0.0f},
                       .fovy = 50.0f,
                       .projection = CAMERA_PERSPECTIVE});

  target.Render(renderer);

  nanommo::Pixel sky = target.ReadPixel(0, 2);
  for (int x = 1; x < 64; ++x) {
    const nanommo::Pixel beside = target.ReadPixel(x, 2);
    if (beside.b - beside.r > sky.b - sky.r) {
      sky = beside;
    }
  }
  EXPECT_GT(sky.b, sky.r + 50);
  EXPECT_NE(sky, (nanommo::Pixel{30, 144, 255, 255}));
  EXPECT_NE(target.ReadPixel(32, 48), sky);
  EXPECT_GT(renderer.work().draws, 1);
  EXPECT_LT(renderer.work().draws, 192);
}

TEST(Renderer, FormsAMountUnderItsRiderAndLeavesItBehind) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto mount = std::ranges::find_if(
      content.items.by_id,
      [](const auto& item) { return item.second.has_mount(); });
  ASSERT_NE(mount, content.items.by_id.end());
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  nanommo::Figure you;
  you.id = 1;
  you.you = true;
  nanommo::Figure rider = you;
  rider.id = 2;
  rider.you = false;
  rider.wearing = {mount->first};
  const auto step = [&renderer](const std::vector<nanommo::Figure>& figures) {
    renderer.set_figures(figures);
    renderer.Animate(0.05f);
  };

  step({you, rider});
  ASSERT_EQ(renderer.mounts().all().size(), 1u);
  EXPECT_EQ(renderer.mounts().all()[0].second.dissolve, 0.0f);
  EXPECT_EQ(renderer.figures()[1].seated, 1.0f);
  const float ground = renderer.figures()[0].position.y;
  const float saddle = renderer.figures()[1].position.y;
  EXPECT_GT(saddle, ground + 0.2f);

  you.wearing = {mount->first};
  step({you, rider});
  EXPECT_FALSE(renderer.figures()[0].riding);
  EXPECT_EQ(renderer.mounts().all().size(), 1u);
  float formed = 1.0f;
  for (int frame = 0; frame < 40; ++frame) {
    step({you, rider});
    if (renderer.mounts().all().size() > 1) {
      EXPECT_LE(renderer.mounts().all()[0].second.dissolve, formed);
      formed = renderer.mounts().all()[0].second.dissolve;
    }
  }
  EXPECT_EQ(formed, 0.0f);
  EXPECT_NEAR(renderer.figures()[0].position.y, saddle, 0.05f);

  you.wearing.clear();
  step({you, rider});
  EXPECT_TRUE(renderer.figures()[0].riding);
  for (int frame = 0; frame < 10; ++frame) {
    you.position.x += 0.3f;
    step({you, rider});
  }
  EXPECT_FALSE(renderer.figures()[0].riding);
  EXPECT_NEAR(renderer.figures()[0].position.y, ground, 0.3f);
  ASSERT_EQ(renderer.mounts().all().size(), 2u);
  EXPECT_NEAR(renderer.mounts().all()[1].second.position.x, 0.0f, 1e-4f);
  EXPECT_GT(renderer.mounts().all()[1].second.dissolve, 0.3f);
  for (int frame = 0; frame < 20; ++frame) {
    step({you, rider});
  }
  EXPECT_EQ(renderer.mounts().all().size(), 1u);
}

TEST(Renderer, HidesThePetOfARiderUntilTheyAreOnTheGround) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto pet = std::ranges::find_if(
      content.items.by_id,
      [](const auto& item) { return item.second.look().has_pet(); });
  ASSERT_NE(pet, content.items.by_id.end());
  const auto mount = std::ranges::find_if(
      content.items.by_id,
      [](const auto& item) { return item.second.has_mount(); });
  ASSERT_NE(mount, content.items.by_id.end());
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  nanommo::Figure you;
  you.id = 1;
  you.you = true;
  nanommo::Figure other;
  other.id = 2;
  other.wearing = {pet->first};
  const auto step = [&](int frames) {
    for (int frame = 0; frame < frames; ++frame) {
      renderer.set_figures({you, other});
      renderer.Animate(0.05f);
    }
  };

  step(1);
  EXPECT_EQ(renderer.pets().Of(1), nullptr);
  ASSERT_NE(renderer.pets().Of(2), nullptr);
  EXPECT_EQ(renderer.pets().Of(2)->dissolve, 0.0f);

  you.wearing = {pet->first};
  step(1);
  EXPECT_EQ(renderer.pets().Of(1), nullptr);
  step(12);
  ASSERT_NE(renderer.pets().Of(1), nullptr);
  EXPECT_GT(renderer.pets().Of(1)->dissolve, 0.0f);
  step(30);
  EXPECT_EQ(renderer.pets().Of(1)->dissolve, 0.0f);

  you.leap.aloft = true;
  you.elevation = 0.5f;
  step(2);
  EXPECT_EQ(renderer.pets().Of(1)->dissolve, 0.0f);
  you.leap = {};
  you.elevation = 0.0f;

  you.wearing = {pet->first, mount->first};
  step(1);
  const float left_at = renderer.pets().Of(1)->position.x;
  for (int frame = 0; frame < 10; ++frame) {
    you.position.x += 0.5f;
    step(1);
  }
  ASSERT_NE(renderer.pets().Of(1), nullptr);
  EXPECT_GT(renderer.pets().Of(1)->dissolve, 0.3f);
  EXPECT_EQ(renderer.pets().Of(1)->position.x, left_at);
  step(40);
  EXPECT_TRUE(renderer.figures()[0].riding);
  EXPECT_EQ(renderer.pets().Of(1), nullptr);
  EXPECT_NE(renderer.pets().Of(2), nullptr);

  you.wearing = {pet->first};
  you.leap.aloft = true;
  you.elevation = 3.0f;
  step(40);
  EXPECT_FALSE(renderer.figures()[0].riding);
  EXPECT_EQ(renderer.pets().Of(1), nullptr);
  you.leap = {};
  you.elevation = 0.0f;
  step(40);
  ASSERT_NE(renderer.pets().Of(1), nullptr);
  EXPECT_EQ(renderer.pets().Of(1)->dissolve, 0.0f);
  EXPECT_NEAR(renderer.pets().Of(1)->position.x, you.position.x, 2.0f);

  you.wearing.clear();
  step(10);
  ASSERT_NE(renderer.pets().Of(1), nullptr);
  EXPECT_GT(renderer.pets().Of(1)->dissolve, 0.3f);
  step(20);
  EXPECT_EQ(renderer.pets().Of(1), nullptr);
}

TEST(Renderer, HasThoseWhoComeInFormOnceTheLoadingScreenLifts) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_arrivals(true);
  nanommo::Figure you;
  you.id = 1;
  you.you = true;
  nanommo::Figure neighbor;
  neighbor.id = 2;
  nanommo::Figure late;
  late.id = 3;
  nanommo::Figure far_off;
  far_off.id = 4;
  far_off.position = {80.0f, 0.0f, 0.0f};
  Camera3D camera = nanommo::GameCamera();
  camera.target = {0.0f, 0.0f, 0.0f};
  renderer.set_camera(camera);

  renderer.set_clear(0.0f);
  for (int frame = 0; frame < 5; ++frame) {
    renderer.set_figures({you, neighbor});
    renderer.Animate(0.5f);
  }
  EXPECT_EQ(renderer.figures()[0].dissolve, 1.0f);
  EXPECT_EQ(renderer.figures()[1].dissolve, 0.0f);

  renderer.set_clear(1.0f);
  float before = 1.0f;
  for (int frame = 0; frame < 40; ++frame) {
    renderer.set_figures({you, neighbor, late, far_off});
    renderer.Animate(0.05f);
    EXPECT_LE(renderer.figures()[0].dissolve, before);
    before = renderer.figures()[0].dissolve;
    if (frame == 0) {
      EXPECT_EQ(renderer.figures()[2].dissolve, 1.0f);
      EXPECT_EQ(renderer.figures()[3].dissolve, 0.0f);
    }
  }
  EXPECT_EQ(renderer.figures()[0].dissolve, 0.0f);
  EXPECT_EQ(renderer.figures()[2].dissolve, 0.0f);

  you.dissolve = 1.0f;
  renderer.set_figures({you});
  you.dissolve = 0.0f;
  renderer.set_figures({you});
  EXPECT_EQ(renderer.figures()[0].dissolve, 1.0f);
}

TEST(Renderer, RendersAPreviewIntoATexture) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  const Camera3D camera{
      .position = {0.0f, 0.9f, 4.0f},
      .target = {0.0f, 0.9f, 0.0f},
      .up = {0.0f, 1.0f, 0.0f},
      .fovy = 35.0f,
      .projection = CAMERA_PERSPECTIVE,
  };

  target.RenderPreview(renderer, nanommo::Figure{}, camera);

  EXPECT_NE(target.ReadPixel(32, 32), target.ReadPixel(0, 0));
}

namespace {

class Wired : public testing::Test {
 protected:
  static constexpr int kSide = 96;

  Wired()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    renderer_ = std::make_unique<nanommo::Renderer>(content_);
    renderer_->set_terrain(
        nanommo::Terrain(1, nanommo::PlainShape(content_.world)), 0);
    renderer_->set_camera({.position = {0.0f, 6.0f, 0.0f},
                           .target = {0.0f, 0.0f, 9.0f},
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE});
  }

  float Dark() {
    nanommo::ResetTally();
    target_.Render(*renderer_);
    int dark = 0;
    for (int y = kSide / 2; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        const nanommo::Pixel pixel = target_.ReadPixel(x, y);
        dark += pixel.r + pixel.g + pixel.b < 90 ? 1 : 0;
      }
    }
    return static_cast<float>(dark) / (kSide * kSide / 2);
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  nanommo::Offscreen target_;
  nanommo::Content content_;
  std::unique_ptr<nanommo::Renderer> renderer_;
};

TEST_F(Wired, TheGroundIsDarkBetweenItsWiresOnceTheWaveHasGoneBy) {
  const float picture = Dark();

  renderer_->wires().Turn(nanommo::WireLook::kAlone, {0.0f, 0.0f});
  renderer_->wires().Update(60.0f);
  const float alone = Dark();

  EXPECT_LT(picture, 0.2f);
  EXPECT_GT(alone, 0.6f);
  EXPECT_LT(alone, 1.0f);
}

TEST_F(Wired, TheWaveHasntReachedTheGroundAheadOfIt) {
  const float picture = Dark();

  renderer_->wires().Turn(nanommo::WireLook::kAlone, {0.0f, -300.0f});
  renderer_->wires().Update(0.1f);

  EXPECT_FLOAT_EQ(Dark(), picture);
}

TEST_F(Wired, ThePictureWithItsWiresKeepsTheGroundLit) {
  renderer_->wires().Turn(nanommo::WireLook::kOver, {0.0f, 0.0f});
  renderer_->wires().Update(60.0f);

  EXPECT_LT(Dark(), 0.2f);
}

TEST_F(Wired, APartThatIsTurnedOffIsntDrawn) {
  Dark();
  const nanommo::Tally whole = renderer_->work().world;

  renderer_->set_parts({.land = false, .grass = false});
  Dark();
  const nanommo::Tally without = renderer_->work().world;

  EXPECT_GT(whole.draws, 0);
  EXPECT_GT(whole.triangles, 0);
  EXPECT_LT(without.draws, whole.draws);
  EXPECT_LT(without.triangles, whole.triangles);
}

class Above : public testing::Test {
 protected:
  static constexpr int kSide = 96;

  Above()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    renderer_ = std::make_unique<nanommo::Renderer>(content_);
  }

  void Load(bool islands) {
    nanommo::IslandShape shape = nanommo::ShapeOf(content_.world, 0);
    if (!islands) {
      shape.sky_islands.clear();
    }
    terrain_ =
        std::make_unique<nanommo::Terrain>(1 + nanommo::Lands()[0].seed, shape);
    renderer_->set_terrain(*terrain_, 0);
  }

  void Draw(Vector3 from, Vector3 to) {
    renderer_->set_camera({.position = from,
                           .target = to,
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE});
    renderer_->Animate(0.1f);
    nanommo::ResetTally();
    target_.Render(*renderer_);
  }

  int Colors() {
    std::set<std::array<int, 3>> seen;
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        const nanommo::Pixel pixel = target_.ReadPixel(x, y);
        seen.insert({pixel.r / 16, pixel.g / 16, pixel.b / 16});
      }
    }
    return static_cast<int>(seen.size());
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  nanommo::Offscreen target_;
  nanommo::Content content_;
  std::unique_ptr<nanommo::Renderer> renderer_;
  std::unique_ptr<nanommo::Terrain> terrain_;
};

TEST_F(Above, TheTownIsInSightFromTheHighestIsland) {
  const Vector3 from{100.0f, 125.0f, 96.0f};
  const Vector3 town{0.0f, 5.0f, 0.0f};
  Load(false);
  Draw(from, town);
  const int fogged = Colors();

  Load(true);
  Draw(from, town);

  EXPECT_GT(2 * Colors(), 3 * fogged);
}

TEST_F(Above, FiguresRideAnIslandThatMoves) {
  Load(true);
  const auto& islands = terrain_->sky()->islands();
  const auto moving = std::ranges::find_if(
      islands, [](const nanommo::SkyIsland& island) { return island.bob > 0; });
  ASSERT_NE(moving, islands.end());
  nanommo::Figure figure;
  figure.id = 1;
  figure.position = {moving->x, *terrain_->sky()->Top(moving->x, moving->z),
                     moving->z};
  float lowest = 1000.0f;
  float highest = 0.0f;
  for (float t = 0.0f; t < 40.0f; t += 0.5f) {
    renderer_->set_figures({figure});
    renderer_->Animate(0.5f);
    const float y = renderer_->figures()[0].position.y;
    lowest = std::min(lowest, y);
    highest = std::max(highest, y);
  }
  EXPECT_NEAR(highest - lowest, 2.0f * moving->bob, 0.1f);
}

TEST_F(Above, FlyersMeetAnIslandThatMovesSmoothly) {
  Load(true);
  renderer_->Animate(9.0f);
  const nanommo::SkyIslands& sky = *terrain_->sky();
  int moved = 0;
  for (const nanommo::SkyIsland& island : sky.islands()) {
    const float top = *sky.Top(island.x, island.z);
    moved += std::abs(renderer_->LiftAt({island.x, top, island.z})) > 0.5f;
    EXPECT_EQ(renderer_->LiftAt({island.x, top + 25.0f, island.z}), 0.0f);
    const auto fly = [&](Vector3 from, Vector3 step) {
      float last = renderer_->LiftAt(from);
      for (int i = 0; i < 400; ++i) {
        from = Vector3Add(from, step);
        const float now = renderer_->LiftAt(from);
        EXPECT_LT(std::abs(now - last), 0.08f) << from.x << ", " << from.y;
        last = now;
      }
    };
    fly({island.x, top, island.z}, {0.0f, 0.1f, 0.0f});
    fly({island.x, island.height + 1.0f, island.z}, {0.2f, 0.0f, 0.0f});
    fly({island.x, island.height - 0.5f, island.z}, {0.0f, 0.0f, -0.2f});
  }
  EXPECT_GT(moved, 2);
}

class Hurt : public testing::Test {
 protected:
  static constexpr int kSide = 64;

  Hurt()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide),
        content_(*nanommo::ReadContent(NANOMMO_CONTENT)),
        renderer_(content_) {
    const nanommo::Terrain terrain(1, nanommo::PlainShape(content_.world));
    renderer_.set_terrain(terrain, 0);
    renderer_.set_shadows(true);
    const float ground = terrain.Height(0.0f, 0.0f);
    skeleton_.id = 1;
    skeleton_.monster = true;
    skeleton_.kind = 1;
    skeleton_.height = 1.8f;
    skeleton_.max_health = 100;
    skeleton_.health = 100;
    skeleton_.position = {0.0f, ground, 0.0f};
  }

  void LoseAnArm() {
    Wait(0.1f);
    skeleton_.health = 60;
    Wait(0.1f);
  }

  void Wait(float seconds) {
    constexpr float kStep = 0.05f;
    for (float t = 0.0f; t < seconds; t += kStep) {
      renderer_.set_figures({skeleton_});
      renderer_.Animate(kStep);
    }
  }

  void LookAt(Vector3 at) {
    renderer_.set_camera({.position = {at.x, at.y + 0.6f, at.z - 0.6f},
                          .target = at,
                          .up = {0.0f, 1.0f, 0.0f},
                          .fovy = 50.0f,
                          .projection = CAMERA_PERSPECTIVE});
  }

  int Empty() {
    target_.Render(renderer_);
    const nanommo::Pixel hole;
    int empty = 0;
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        empty += target_.ReadPixel(x, y) == hole ? 1 : 0;
      }
    }
    return empty;
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  nanommo::Offscreen target_;
  nanommo::Content content_;
  nanommo::Renderer renderer_;
  nanommo::Figure skeleton_;
};

TEST_F(Hurt, APieceCrumblesOverTheLandWhileItsMonsterFightsOn) {
  LoseAnArm();
  Wait(nanommo::Limbs::kLies + 0.6f);
  const nanommo::Figure& drawn = renderer_.figures()[0];
  ASSERT_EQ(drawn.dissolve, 0.0f);
  ASSERT_EQ(drawn.loose.size(), 1u);
  ASSERT_GT(drawn.loose[0].dissolve, 0.5f);
  ASSERT_LT(drawn.loose[0].dissolve, 0.9f);

  LookAt(drawn.loose[0].where.at);

  EXPECT_EQ(Empty(), 0);
}

TEST_F(Hurt, ADeadMonstersPiecesLeaveTheRestWhole) {
  LoseAnArm();
  skeleton_.dissolve = 0.5f;
  Wait(0.1f);
  const Vector3 beside{1.5f, skeleton_.position.y + 0.5f, 0.0f};
  renderer_.set_cubes({{.position = beside, .color = Color{255, 0, 0, 255}}});
  ASSERT_EQ(renderer_.figures()[0].loose.size(), 1u);
  ASSERT_LT(renderer_.figures()[0].loose[0].dissolve, 1.0f);

  LookAt(beside);

  EXPECT_EQ(Empty(), 0);
}

}  // namespace
