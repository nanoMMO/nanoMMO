#include "client/render/land_scene.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include <raylib.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/render/glow.h"
#include "client/render/land_set.h"
#include "client/render/offscreen.h"
#include "client/render/program.h"
#include "client/render/renderer.h"
#include "client/scenery/atmosphere.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

constexpr int kMeadows = 0;
constexpr int kAshlands = 1;
constexpr int kCampus = 3;
// Where the tiles of the two meet.
constexpr float kBorder = 256.0f;
constexpr int kSide = 128;

struct View {
  Vector3 from;
  Vector3 to;
  bool follows = false;
};

class LandSceneTest : public testing::Test {
 protected:
  LandSceneTest()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    Start();
  }

  void Start() {
    renderer_ = std::make_unique<nanommo::Renderer>(content_);
    renderer_->set_wall_clock(1e6);
    renderer_->set_adjust(
        [](nanommo::Atmosphere& air) { air.moon_phase = 0.4f; });
    Night(false);
  }

  void Night(bool night) {
    nanommo::protocol::Sky sky;
    sky.set_day(night ? 0.02f : 0.42f);
    sky.set_wind_x(2.0f);
    renderer_->Empty();
    renderer_->set_sky(sky, {});
  }

  nanommo::Terrain Land(int land, bool south) const {
    return {1 + nanommo::Lands()[land].seed,
            nanommo::ShapeOf(content_.world, land),
            {.x = 0.0f, .z = south ? 2.0f * kBorder : 0.0f}};
  }
  nanommo::Terrain Land(int land) const {
    return Land(land, land == kAshlands);
  }

  void Add(int land) {
    renderer_->Add(renderer_->Build(Land(land), land, true));
  }

  void Draw(const View& view) {
    renderer_->set_camera({.position = view.from,
                           .target = view.to,
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE},
                          view.follows);
    renderer_->Animate(0.0f);
    target_.Render(*renderer_);
  }

  std::vector<Color> Picture(const View& view) {
    // The textures of Instances are made over the first frames.
    constexpr int kSettles = 8;
    for (int frame = 0; frame < kSettles; ++frame) {
      Draw(view);
    }
    const Image image = LoadImageFromTexture(target_.texture());
    Color* colors = LoadImageColors(image);
    std::vector<Color> picture(colors, colors + kSide * kSide);
    UnloadImageColors(colors);
    UnloadImage(image);
    return picture;
  }

  static int Different(const std::vector<Color>& a,
                       const std::vector<Color>& b) {
    int different = 0;
    for (std::size_t k = 0; k < a.size(); ++k) {
      different += ColorIsEqual(a[k], b[k]) ? 0 : 1;
    }
    return different;
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  nanommo::Offscreen target_;
  nanommo::Content content_;
  std::unique_ptr<nanommo::Renderer> renderer_;
};

// Meshes, textures and shaders on the GPU.
int Objects() {
  using Is = auto(unsigned int)->unsigned char;
  int objects = 0;
  for (const char* kind : {"glIsBuffer", "glIsTexture", "glIsProgram"}) {
    auto* const is = reinterpret_cast<Is*>(rlGetProcAddress(kind));
    for (unsigned int id = 1; id < 1u << 16; ++id) {
      objects += is(id) != 0 ? 1 : 0;
    }
  }
  return objects;
}

}  // namespace

TEST_F(LandSceneTest, HandsItsProgramsToTheCompilerAhead) {
  for (int land = 0; land < std::ssize(nanommo::Lands()); ++land) {
    nanommo::ProgramPool pool;
    const nanommo::LandScene scene(
        Land(land), land,
        nanommo::LandScene::Sources{.world = content_.world,
                                    .clockwork = content_.automatons,
                                    .rig = content_.rig,
                                    .bodies = content_.monsters.bodies,
                                    .resources = content_.resources,
                                    .programs = pool},
        LoadShaderFromMemory(nullptr, nullptr), false, {});
    EXPECT_EQ(pool.late(), 0) << land;
  }
}

TEST_F(LandSceneTest, LooksTheSameBesideAnother) {
  // Away from the border, in the middle, on the shore and up at the clouds.
  const std::vector<std::vector<View>> views = {
      {{{0.0f, 9.0f, 70.0f}, {0.0f, 4.0f, 30.0f}},
       {{0.0f, 8.0f, 200.0f}, {0.0f, 3.0f, 160.0f}},
       {{0.0f, 9.0f, 70.0f}, {0.0f, 60.0f, 30.0f}}},
      {{{0.0f, 14.0f, 480.0f}, {0.0f, 6.0f, 520.0f}},
       {{0.0f, 9.0f, 330.0f}, {0.0f, 4.0f, 370.0f}}}};
  for (const int land : {kMeadows, kAshlands}) {
    const auto pictures = [&] {
      std::vector<std::vector<Color>> pictures;
      for (const bool night : {false, true}) {
        Night(night);
        for (const View& view : views[land]) {
          pictures.push_back(Picture(view));
        }
      }
      return pictures;
    };
    renderer_->set_terrain(Land(land), land);
    const std::vector<std::vector<Color>> alone = pictures();
    // One without floating islands, which would lift the clouds.
    Add(land == kMeadows ? kAshlands : kCampus);
    ASSERT_EQ(renderer_->lands().size(), 2u);
    const std::vector<std::vector<Color>> beside = pictures();
    for (std::size_t k = 0; k < alone.size(); ++k) {
      EXPECT_EQ(Different(beside[k], alone[k]), 0) << land << ", view " << k;
    }
  }
}

TEST_F(LandSceneTest, LooksTheSameAfterAnother) {
  const std::vector<View> views = {
      {{0.0f, 9.0f, 70.0f}, {0.0f, 4.0f, 30.0f}},
      {{0.0f, 8.0f, 200.0f}, {0.0f, 3.0f, 160.0f}}};
  for (const auto& [land, before] :
       {std::pair(kMeadows, kCampus), std::pair(kCampus, kMeadows)}) {
    const auto pictures = [&, land = land] {
      renderer_->set_terrain(Land(land), land);
      std::vector<std::vector<Color>> pictures;
      for (const View& view : views) {
        pictures.push_back(Picture(view));
      }
      return pictures;
    };
    Start();
    const std::vector<std::vector<Color>> fresh = pictures();
    Start();
    renderer_->set_terrain(Land(before), before);
    Draw(views.front());
    const std::vector<std::vector<Color>> after = pictures();
    for (std::size_t k = 0; k < views.size(); ++k) {
      EXPECT_EQ(Different(after[k], fresh[k]), 0) << land << ", view " << k;
    }
  }
}

TEST_F(LandSceneTest, HasItsLightsAndTheirWallsBesideAnotherTown) {
  constexpr View kTown{{9.0f, 12.0f, 500.0f}, {0.0f, 4.0f, 530.0f}};
  renderer_->set_terrain(Land(kMeadows, true), kMeadows);
  Night(true);
  const std::vector<Color> alone = Picture(kTown);

  renderer_->set_terrain(Land(kMeadows, false), kMeadows);
  renderer_->Add(renderer_->Build(Land(kMeadows, true), kMeadows));
  Night(true);
  EXPECT_EQ(Different(Picture(kTown), alone), 0);
  int before = 0;
  for (const nanommo::LandScene& scene : renderer_->lands().all()) {
    std::vector<nanommo::PointLight> lights;
    scene.Lights({.lamplight = 1.0f}, {}, 0.0f, lights);
    std::set<int> sights;
    std::ranges::transform(lights, std::inserter(sights, sights.end()),
                           &nanommo::PointLight::sight);
    sights.erase(0);
    const int count = static_cast<int>(scene.sights().size());
    ASSERT_GT(count, 0);
    EXPECT_EQ(*sights.begin(), before + 1);
    EXPECT_EQ(*sights.rbegin(), before + count);
    before += count;
  }
}

TEST_F(LandSceneTest, IsDrawnInAllPassesAndGoneAfterwards) {
  constexpr View kOver{{0.0f, 4.0f, 215.0f}, {0.0f, 2.0f, 250.0f}};
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  renderer_->set_gates();
  const std::vector<Color> alone = Picture(kOver);
  const nanommo::Renderer::Work before = renderer_->work();
  const std::size_t knots = renderer_->knots().size();
  Add(kAshlands);
  renderer_->Remove(kAshlands);
  const int objects = Objects();

  Add(kAshlands);
  EXPECT_GT(Different(Picture(kOver), alone), kSide);
  const nanommo::Renderer::Work both = renderer_->work();
  EXPECT_GT(both.draws, before.draws);
  EXPECT_GT(both.shadow_draws, before.shadow_draws);
  EXPECT_GT(both.reflected_draws, before.reflected_draws);
  EXPECT_GT(renderer_->knots().size(), knots);
  EXPECT_GT(Objects(), objects);

  renderer_->Remove(kAshlands);
  ASSERT_EQ(renderer_->lands().size(), 1u);
  EXPECT_EQ(Different(Picture(kOver), alone), 0);
  EXPECT_EQ(renderer_->knots().size(), knots);
  EXPECT_EQ(Objects(), objects);
}

TEST_F(LandSceneTest, KeepsTheColorsOfTheFlagsBehindThePlayer) {
  constexpr View kYard{{101.0f, 7.0f, 58.3f}, {91.8f, 4.2f, 53.0f}};
  constexpr View kPlayers{kYard.from, kYard.to, true};
  renderer_->set_terrain(Land(kCampus), kCampus);

  const std::vector<Color> yard = Picture(kYard);
  ASSERT_GT(std::ranges::count_if(
                yard, [](Color c) { return c.r > 90 && c.g > 70 && c.b < 60; }),
            kSide);
  EXPECT_LT(Different(Picture(kPlayers), yard), kSide / 4);
}

TEST_F(LandSceneTest, HasTheFiguresAndTheCameraInsideIt) {
  constexpr View kNorth{{0.0f, 12.0f, -62.0f}, {-2.0f, 5.0f, -72.0f}};
  constexpr View kSouth{{0.0f, 14.0f, 480.0f}, {0.0f, 6.0f, 490.0f}};
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  Add(kAshlands);
  std::vector<nanommo::Figure> figures;
  for (const View& view : {kNorth, kSouth}) {
    const nanommo::LandScene& scene =
        *renderer_->lands().At(view.to.x, view.to.z);
    EXPECT_EQ(scene.land(), view.to.z < kBorder ? kMeadows : kAshlands);
    nanommo::Figure figure;
    figure.id = 1 + static_cast<unsigned int>(figures.size());
    figure.position = {view.to.x, scene.terrain().Height(view.to.x, view.to.z),
                       view.to.z};
    figures.push_back(figure);

    const std::vector<Color> empty = Picture(view);
    EXPECT_EQ(&renderer_->bulks(), &scene.bulks());
    renderer_->set_figures(figures);
    EXPECT_GT(Different(Picture(view), empty), 12) << view.to.z;
  }
  std::size_t plunges = 0;
  for (const nanommo::LandScene& scene : renderer_->lands().all()) {
    plunges += scene.plunges().size();
  }
  EXPECT_EQ(renderer_->plunges().size(), plunges);
}

TEST_F(LandSceneTest, LightsAFigureInAHallByItsTorchesAtNight) {
  constexpr float kAlong = -172.0f;
  constexpr int kChest = 5;
  content_ = *nanommo::ReadContent(NANOMMO_CONTENT);
  Start();
  Night(true);
  const int land = nanommo::LandNamed("Candlemere");
  const float floor = Land(land).Height(-17.0f, kAlong);
  const View hall{{-20.0f, floor + 2.2f, kAlong},
                  {-17.0f, floor + 1.2f, kAlong}};
  renderer_->set_terrain(Land(land), land);
  Draw(hall);
  renderer_->Animate(2.0f);
  nanommo::Figure figure;
  figure.id = 1;
  figure.position = {hall.to.x, floor, hall.to.z};
  renderer_->set_figures({figure});
  const std::vector<Color> picture = Picture(hall);

  int red = 0;
  int blue = 0;
  for (int y = kSide / 2 - kChest; y < kSide / 2 + kChest; ++y) {
    for (int x = kSide / 2 - kChest; x < kSide / 2 + kChest; ++x) {
      red += picture[y * kSide + x].r;
      blue += picture[y * kSide + x].b;
    }
  }
  EXPECT_GT(red, blue * 3 / 2);
}

TEST_F(LandSceneTest, GivesSkillsTheStoneOfASquareAndTheTurfBesideIt) {
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  Add(kAshlands);
  const auto grass = [this](float x, float z) {
    const nanommo::LandScene& scene = *renderer_->lands().At(x, z);
    return scene.LookAt({x, scene.terrain().Height(x, z), z}).grass;
  };
  const Color square = grass(0.6f, -6.4f);
  const Color meadow = grass(0.0f, -62.0f);
  EXPECT_LT(square.g - square.r, 10);
  EXPECT_GT(meadow.g - meadow.r, 30);
}

TEST_F(LandSceneTest, ComesInTheOrderOfItsDistance) {
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  Add(kAshlands);
  const nanommo::LandSet& lands = renderer_->lands();
  const uint32_t clouds = lands.cloud_seed();
  EXPECT_EQ(lands.Nearest({0.0f, 10.0f, 0.0f}).front()->land(), kMeadows);
  EXPECT_EQ(lands.Nearest({0.0f, 10.0f, 500.0f}).front()->land(), kAshlands);

  renderer_->Remove(kMeadows);
  EXPECT_FALSE(lands.Has(kMeadows));
  EXPECT_EQ(lands.At(0.0f, 0.0f)->land(), kAshlands);
  EXPECT_EQ(lands.cloud_seed(), clouds);
}

TEST_F(LandSceneTest, PrintsLavaInTheInksOfItsLandFromTheMeadows) {
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  Add(kAshlands);
  // The camera looks past the border, where the lava has cooled down to a
  // crust. The hot lava is in the last rows of a picture from the GPU.
  const std::vector<Color> picture =
      Picture({{200.0f, 60.0f, 240.0f}, {200.0f, 0.0f, 300.0f}});
  int warm = 0;
  for (int k = 3 * kSide * kSide / 4; k < kSide * kSide; ++k) {
    warm += picture[k].r > picture[k].b + 40 ? 1 : 0;
  }
  EXPECT_GT(warm, kSide * kSide / 20);
}
