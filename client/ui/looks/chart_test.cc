#include "client/ui/looks/chart.h"

#include <cstdint>
#include <memory>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/woodblock.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Figure;
using nanommo::looks::ChartMarks;
using nanommo::looks::Comrade;

Figure At(uint32_t id, float x) {
  Figure figure;
  figure.id = id;
  figure.position = {x, 0.0f, 0.0f};
  return figure;
}

}  // namespace

TEST(Chart, ShowsThePartyAloneOfThePlayersInSight) {
  std::vector<Figure> figures = {At(1, 0.0f), At(2, 10.0f), At(3, 20.0f)};
  figures[0].you = true;
  const ChartMarks marks{
      .party = {{.id = 1, .name = "Ada"},
                {.id = 3, .name = "Bob", .at = {.x = 17.0f, .z = 0.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn(figures, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_EQ(shown[0].name, "Bob");
  EXPECT_FLOAT_EQ(shown[0].at.x, 20.0f);
}

TEST(Chart, ShowsThePartyOutOfSightInTheLandsOfTheMap) {
  const ChartMarks marks{
      .sites = {{.land = 0}, {.land = 1}},
      .party = {
          {.id = 4, .name = "Cy", .land = 1, .at = {.x = 200.0f, .z = 5.0f}},
          {.id = 5, .name = "Di", .land = 2, .at = {.x = 9.0f, .z = 9.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn({}, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_EQ(shown[0].id, 4u);
  EXPECT_FLOAT_EQ(shown[0].at.x, 200.0f);
}

TEST(Chart, WashesTheWaterAndLeavesTheGroundClear) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  ImGuiContext* context = ImGui::CreateContext();
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain land(1, nanommo::ShapeOf(world, 0));
  const nanommo::looks::LandPrint print =
      nanommo::looks::CutLand(land, nanommo::LandOf(world, 0), false);
  const Image wash = LoadImageFromTexture(print.wash);
  const auto alpha = [&](float x, float z) {
    return GetImageColor(wash, static_cast<int>(x - land.corner().x),
                         static_cast<int>(z - land.corner().z))
        .a;
  };
  int wet = 0;
  int dry = 0;
  for (float z = -200.5f; z < 200.0f; z += 20.0f) {
    for (float x = -200.5f; x < 200.0f; x += 20.0f) {
      const float height = land.Height(x, z);
      if (height < -1.0f) {
        EXPECT_GT(alpha(x, z), 90) << x << ", " << z;
        ++wet;
      } else if (height > 1.0f) {
        EXPECT_EQ(alpha(x, z), 0) << x << ", " << z;
        ++dry;
      }
    }
  }
  EXPECT_GT(wet, 10);
  EXPECT_GT(dry, 10);
  UnloadImage(wash);
  Unload(print);
  ImGui::DestroyContext(context);
}

TEST(Woodblock, SmoothsTheEdgesOfAShape) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
      ImGui::CreateContext(), &ImGui::DestroyContext);
  nanommo::looks::Woodblock block({}, 16.0f, 4.0f, true);
  nanommo::looks::Fill(
      block.list(),
      {block.At(0.0f, -12.0f), block.At(9.0f, 12.0f), block.At(-9.0f, 12.0f)},
      IM_COL32(0, 0, 0, 255));
  const RenderTexture2D sheet = block.Finish();
  const Image image = LoadImageFromTexture(sheet.texture);
  int between = 0;
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < image.width; ++x) {
      const int shade = GetImageColor(image, x, y).r;
      between += shade > 20 && shade < 210 ? 1 : 0;
    }
  }
  EXPECT_GT(between, 100);
  UnloadImage(image);
  UnloadRenderTexture(sheet);
}

TEST(Chart, TellsAMonsterWithTheIdOfAPlayerApart) {
  std::vector<Figure> figures = {At(6, 50.0f)};
  figures[0].monster = true;
  const ChartMarks marks{
      .sites = {{.land = 0}},
      .party = {{.id = 6, .name = "Eve", .at = {.x = 8.0f, .z = 0.0f}}}};
  const std::vector<Comrade> shown = nanommo::looks::ComradesOn(figures, marks);
  ASSERT_EQ(shown.size(), 1u);
  EXPECT_FLOAT_EQ(shown[0].at.x, 8.0f);
}
