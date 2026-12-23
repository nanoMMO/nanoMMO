#include "client/render/style.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <set>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

TEST(Style, TheGamesOwnLookComesFirst) {
  const nanommo::Style& own = nanommo::Styles().front();

  EXPECT_STREQ(own.key, "original");
  EXPECT_EQ(own.surface, nanommo::Style::Surface::kOwn);
  EXPECT_FALSE(own.finishes());
}

TEST(Style, WoodblockPrintIsTheDefault) {
  const int style = nanommo::GraphicsSettings().style;
  EXPECT_STREQ(nanommo::StyleAt(style).key, "print");
}

TEST(Style, IsFoundByItsKey) {
  const std::span<const nanommo::Style> styles = nanommo::Styles();

  for (std::size_t i = 0; i < styles.size(); ++i) {
    EXPECT_EQ(nanommo::StyleOf(styles[i].key), static_cast<int>(i));
  }
  EXPECT_GT(nanommo::StyleOf("flat"), 0);
  EXPECT_GT(nanommo::StyleOf("inked"), 0);
}

TEST(Style, AKeyOrANumberThatIsntOnesIsTheGamesOwn) {
  EXPECT_EQ(nanommo::StyleOf("watercolor"), 0);
  EXPECT_EQ(nanommo::StyleOf(""), 0);
  EXPECT_STREQ(nanommo::StyleAt(-1).key, "original");
  EXPECT_STREQ(nanommo::StyleAt(99).key, "original");
}

TEST(Style, TheLinesAreAllThatSetsTheTwoFlatLooksApart) {
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));
  const nanommo::Style& inked = nanommo::StyleAt(nanommo::StyleOf("inked"));

  EXPECT_EQ(flat.surface, nanommo::Style::Surface::kFlat);
  EXPECT_EQ(inked.surface, nanommo::Style::Surface::kFlat);
  EXPECT_EQ(flat.shade, inked.shade);
  EXPECT_EQ(flat.shade_turn, inked.shade_turn);
  EXPECT_EQ(flat.lines, 0.0f);
  EXPECT_GT(inked.lines, 0.0f);
}

TEST(Style, APrintIsFlatColorWithLinesInksCutsAndPaper) {
  const nanommo::Style& print = nanommo::StyleAt(nanommo::StyleOf("print"));

  EXPECT_EQ(print.surface, nanommo::Style::Surface::kFlat);
  EXPECT_GT(print.lines, 0.0f);
  EXPECT_GT(print.inks, print.figure_inks);
  EXPECT_GT(print.figure_inks, 0.0f);
  EXPECT_GT(print.cuts, 0.0f);
  EXPECT_GT(print.paper, 0.0f);
  EXPECT_GT(print.line_ink, 0.5f);
  EXPECT_TRUE(print.finishes());
}

TEST(Style, APaintedLandIsFlatColorWithPaintAWarmSunAndALineOfItsOwn) {
  const nanommo::Style& painted = nanommo::StyleAt(nanommo::StyleOf("painted"));
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));
  const nanommo::Atmosphere noon = {.sunlight = {0.75f, 0.68f, 0.55f},
                                    .ambient = {0.4f, 0.44f, 0.52f},
                                    .zenith = {0.3f, 0.5f, 0.84f}};

  const nanommo::StyleLight warm = nanommo::LightOf(painted, noon);
  const nanommo::StyleLight plain = nanommo::LightOf(flat, noon);

  EXPECT_EQ(painted.surface, nanommo::Style::Surface::kFlat);
  EXPECT_GT(painted.paint, 0.0f);
  EXPECT_FLOAT_EQ(painted.inks, 0.0f);
  EXPECT_TRUE(painted.own_line);
  EXPECT_GT(painted.lines, 0.0f);
  EXPECT_GT(warm.light[0] / warm.light[2],
            1.15f * plain.light[0] / plain.light[2]);
  EXPECT_GT(warm.shade[0], warm.shade[1]);
  EXPECT_GT(warm.shade[2], warm.shade[1]);
  EXPECT_LT(warm.shade[0] + warm.shade[1] + warm.shade[2],
            0.75f * (warm.light[0] + warm.light[1] + warm.light[2]));
}

TEST(Style, TheInksOfAPrintAreGrayerAndDarkerUnderACeilingOfCloud) {
  nanommo::Atmosphere clear;
  clear.inks[static_cast<std::size_t>(nanommo::Ink::kAccent)] = {0.9f, 0.3f,
                                                                 0.2f};
  nanommo::Atmosphere clouded = clear;
  clouded.overcast = 1.0f;

  const std::array<float, 3> bright =
      nanommo::InkOf(clear, nanommo::Ink::kAccent);
  const std::array<float, 3> dull =
      nanommo::InkOf(clouded, nanommo::Ink::kAccent);

  EXPECT_EQ(bright, (std::array<float, 3>{0.9f, 0.3f, 0.2f}));
  EXPECT_LT(dull[0] - dull[2], 0.7f * (bright[0] - bright[2]));
  EXPECT_LT(dull[0] + dull[1] + dull[2], bright[0] + bright[1] + bright[2]);
  EXPECT_GT(dull[0], dull[2]);
}

TEST(Style, TheAirOfAPrintFadesToItsPaperAndAnotherLooksIsLeftAlone) {
  nanommo::Atmosphere air = {.sky = {0.6f, 0.77f, 0.92f}};
  air.inks[static_cast<std::size_t>(nanommo::Ink::kPaper)] = {0.96f, 0.92f,
                                                              0.81f};
  air.inked = 1.0f;
  const nanommo::Style& print = nanommo::StyleAt(nanommo::StyleOf("print"));
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));

  const nanommo::Atmosphere printed = nanommo::StyledAir(print, air);
  nanommo::Atmosphere bare = air;
  bare.inked = 0.0f;

  EXPECT_GT(printed.sky[0], air.sky[0] + 0.15f);
  EXPECT_LT(printed.sky[2], air.sky[2] - 0.1f);
  EXPECT_EQ(nanommo::StyledAir(flat, air).sky, air.sky);
  EXPECT_EQ(nanommo::StyledAir(nanommo::StyleAt(0), air).sky, air.sky);
  EXPECT_EQ(nanommo::StyledAir(print, bare).sky, air.sky);
}

TEST(Style, TheShadeOfFlatColorIsBluerThanItsLightAndNotMuchDarker) {
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));
  const nanommo::Atmosphere noon = {.sunlight = {1.0f, 0.95f, 0.8f},
                                    .ambient = {0.4f, 0.4f, 0.4f},
                                    .zenith = {0.2f, 0.4f, 0.8f}};

  const nanommo::StyleLight lights = nanommo::LightOf(flat, noon);

  EXPECT_GT(lights.shade[2] / lights.shade[0],
            1.2f * lights.light[2] / lights.light[0]);
  const auto luma = [](const std::array<float, 3>& color) {
    return 0.299f * color[0] + 0.587f * color[1] + 0.114f * color[2];
  };
  EXPECT_GT(luma(lights.shade), 0.6f * luma(lights.light));
  EXPECT_LT(luma(lights.shade), 0.8f * luma(lights.light));
  for (int i = 0; i < 3; ++i) {
    EXPECT_FLOAT_EQ(lights.light[i],
                    flat.sun * noon.sunlight[i] + noon.ambient[i]);
    EXPECT_GE(lights.full[i], lights.light[i]);
  }
}

TEST(Style, UnderACeilingOfCloudTheShadeOfFlatColorIsCloseToItsLight) {
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));
  const nanommo::Atmosphere storm = {.sunlight = {0.15f, 0.14f, 0.11f},
                                     .ambient = {0.64f, 0.67f, 0.74f},
                                     .zenith = {0.52f, 0.56f, 0.62f}};

  const nanommo::StyleLight lights = nanommo::LightOf(flat, storm);

  for (int i = 0; i < 3; ++i) {
    EXPECT_GT(lights.shade[i], 0.85f * lights.light[i]);
    EXPECT_LT(lights.shade[i], 1.05f * lights.light[i]);
  }
}

TEST(Style, UnderAMoonTheLightOfFlatColorIsDimmerAndLessBlue) {
  const nanommo::Style& flat = nanommo::StyleAt(nanommo::StyleOf("flat"));
  const nanommo::Atmosphere night = {.sunlight = {0.24f, 0.29f, 0.44f},
                                     .ambient = {0.11f, 0.13f, 0.22f},
                                     .zenith = {0.01f, 0.02f, 0.05f}};

  const nanommo::StyleLight lights = nanommo::LightOf(flat, night);

  const float red = flat.sun * night.sunlight[0] + night.ambient[0];
  const float blue = flat.sun * night.sunlight[2] + night.ambient[2];
  EXPECT_LT(lights.light[2], 0.85f * blue);
  EXPECT_LT(lights.light[2] / lights.light[0], 0.8f * blue / red);
  EXPECT_GT(lights.light[2], lights.light[0]);
}

namespace {

using Frame = std::vector<std::tuple<int, int, int>>;

class Looks : public testing::Test {
 protected:
  static constexpr int kSide = 128;

  Looks()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(LoadRenderTexture(kSide, kSide)) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    renderer_ = std::make_unique<nanommo::Renderer>(content_);
    post_ = std::make_unique<nanommo::PostProcess>();
    renderer_->set_terrain(
        nanommo::Terrain(1, nanommo::PlainShape(content_.world)), 0);
    renderer_->set_cubes({{.position = {0.0f, 1.0f, 7.0f},
                           .size = {2.0f, 2.0f, 2.0f},
                           .color = Color{200, 60, 40, 255}}});
    renderer_->set_camera({.position = {0.0f, 6.0f, 0.0f},
                           .target = {0.0f, 0.0f, 9.0f},
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE});
  }

  ~Looks() override { UnloadRenderTexture(target_); }

  Frame Draw(std::string_view key) {
    nanommo::GraphicsSettings graphics;
    graphics.style = nanommo::StyleOf(key);
    graphics.grass = nanommo::GrassDetail::kOff;
    renderer_->set_grass(graphics.grass);
    renderer_->set_style(graphics.style);
    post_->Begin(graphics, kSide, kSide);
    post_->set_sun(renderer_->camera(), renderer_->atmosphere());
    post_->set_wires(renderer_->wires());
    renderer_->Draw();
    post_->End();
    post_->DrawOnto(target_);
    Image image = LoadImageFromTexture(target_.texture);
    Frame frame;
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        const Color color = GetImageColor(image, x, y);
        frame.emplace_back(color.r, color.g, color.b);
      }
    }
    UnloadImage(image);
    return frame;
  }

  static int Light(const std::tuple<int, int, int>& pixel) {
    return std::get<0>(pixel) + std::get<1>(pixel) + std::get<2>(pixel);
  }

  static int Darkest(const Frame& frame) {
    return Light(*std::ranges::min_element(frame, {}, Light));
  }

  static int SameAsTheNext(const Frame& frame) {
    int same = 0;
    for (std::size_t i = 0; i + 1 < frame.size(); ++i) {
      same += (i + 1) % kSide != 0 && frame[i] == frame[i + 1];
    }
    return same;
  }

  static int Darker(const Frame& frame, const Frame& than) {
    int darker = 0;
    for (std::size_t i = 0; i < frame.size(); ++i) {
      darker += Light(frame[i]) < Light(than[i]) - 40;
    }
    return darker;
  }

  static int Colors(const Frame& frame) {
    return static_cast<int>(std::set(frame.begin(), frame.end()).size());
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  RenderTexture2D target_;
  nanommo::Content content_;
  std::unique_ptr<nanommo::Renderer> renderer_;
  std::unique_ptr<nanommo::PostProcess> post_;
};

TEST_F(Looks, TheGamesOwnIsTheSameFrameOnceAnotherLookHasBeenAndGone) {
  const Frame before = Draw("original");

  for (const nanommo::Style& style : nanommo::Styles()) {
    Draw(style.key);
  }

  EXPECT_EQ(Draw("original"), before);
}

TEST_F(Looks, EachLookDrawsAFrameOfItsOwn) {
  std::set<Frame> frames;

  for (const nanommo::Style& style : nanommo::Styles()) {
    const Frame frame = Draw(style.key);
    EXPECT_GT(Colors(frame), 8) << style.key;
    frames.insert(frame);
  }

  EXPECT_EQ(frames.size(), nanommo::Styles().size());
}

TEST_F(Looks, FlatColorLaysMoreOfTheFrameInRunsOfOneColorAndInFewerColors) {
  const Frame own = Draw("original");
  const Frame flat = Draw("flat");

  EXPECT_GT(SameAsTheNext(flat), SameAsTheNext(own) + SameAsTheNext(own) / 12);
  EXPECT_LT(Colors(flat), Colors(own) - Colors(own) / 12);
}

TEST_F(Looks, TheShadeOfFlatColorStaysLighterThanTheGamesOwn) {
  const int own = Darkest(Draw("original"));
  const int flat = Darkest(Draw("flat"));

  EXPECT_GT(flat, own + 30);
}

TEST_F(Looks, TheLinedLookDarkensEdgesThatFlatColorLeavesBare) {
  const Frame flat = Draw("flat");
  const Frame inked = Draw("inked");

  const int lined = Darker(inked, flat);

  EXPECT_GT(lined, 100);
  EXPECT_LT(lined, kSide * kSide / 10);
  EXPECT_LT(Darker(flat, inked), lined / 10);
}

TEST_F(Looks, APrintShowsItsPaperInWhatTheLinedLookLeavesEven) {
  const int even = SameAsTheNext(Draw("inked"));
  const int printed = SameAsTheNext(Draw("print"));

  EXPECT_FLOAT_EQ(renderer_->atmosphere().inked, 1.0f);
  EXPECT_GT(printed, 0);
  EXPECT_LT(printed, even / 2);
}

TEST_F(Looks, TheWiresAloneLookTheSameUnderEachLook) {
  renderer_->wires().Turn(nanommo::WireLook::kAlone, {0.0f, 0.0f});
  renderer_->wires().Update(60.0f);
  const Frame own = Draw("original");

  for (const nanommo::Style& style : nanommo::Styles()) {
    EXPECT_EQ(Draw(style.key), own) << style.key;
  }
}

}  // namespace
