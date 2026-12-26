#include "client/render/land_scene.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <set>
#include <vector>

#include <raylib.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/render/glow.h"
#include "client/render/offscreen.h"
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
};

class LandSceneTest : public testing::Test {
 protected:
  LandSceneTest()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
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
                           .projection = CAMERA_PERSPECTIVE});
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
    ASSERT_EQ(renderer_->scenes().size(), 2u);
    const std::vector<std::vector<Color>> beside = pictures();
    for (std::size_t k = 0; k < alone.size(); ++k) {
      EXPECT_EQ(Different(beside[k], alone[k]), 0) << land << ", view " << k;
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
  for (const auto& scene : renderer_->scenes()) {
    std::vector<nanommo::PointLight> lights;
    scene->Lights({.lamplight = 1.0f}, {}, 0.0f, lights);
    std::set<int> sights;
    std::ranges::transform(lights, std::inserter(sights, sights.end()),
                           &nanommo::PointLight::sight);
    sights.erase(0);
    const int count = static_cast<int>(scene->sights().size());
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
  ASSERT_EQ(renderer_->scenes().size(), 1u);
  EXPECT_EQ(Different(Picture(kOver), alone), 0);
  EXPECT_EQ(renderer_->knots().size(), knots);
  EXPECT_EQ(Objects(), objects);
}

TEST_F(LandSceneTest, HasTheFiguresAndTheCameraInsideIt) {
  constexpr View kNorth{{0.0f, 9.0f, 70.0f}, {0.0f, 4.0f, 60.0f}};
  constexpr View kSouth{{0.0f, 14.0f, 480.0f}, {0.0f, 6.0f, 490.0f}};
  renderer_->set_terrain(Land(kMeadows), kMeadows);
  Add(kAshlands);
  const auto& scenes = renderer_->scenes();
  std::vector<nanommo::Figure> figures;
  for (const View& view : {kNorth, kSouth}) {
    const nanommo::LandScene& scene = *scenes[view.to.z < kBorder ? 0 : 1];
    nanommo::Figure figure;
    figure.id = 1 + static_cast<unsigned int>(figures.size());
    figure.position = {view.to.x, scene.terrain().Height(view.to.x, view.to.z),
                       view.to.z};
    figures.push_back(figure);

    const std::vector<Color> empty = Picture(view);
    EXPECT_EQ(&renderer_->bulks(), &scene.bulks());
    renderer_->set_figures(figures);
    EXPECT_GT(Different(Picture(view), empty), 20) << view.to.z;
  }
  EXPECT_EQ(renderer_->plunges().size(),
            scenes[0]->plunges().size() + scenes[1]->plunges().size());
}
