#include "client/ui/looks/headpiece.h"

#include <cstddef>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"

namespace {

using nanommo::looks::Scene;

class Headpiece : public testing::Test {
 protected:
  Headpiece() {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1920.0f, 1080.0f};
    io.DeltaTime = 1.0f / 60.0f;
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());
    nanommo::ApplyTheme(1.0f);
  }
  ~Headpiece() override { ImGui::DestroyContext(context_); }

  std::vector<float> Cut(const Scene& scene) {
    ImGui::NewFrame();
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    const int first = draw->VtxBuffer.Size;
    nanommo::looks::DrawScene(draw, {100.0f, 100.0f}, {740.0f, 330.0f}, scene);
    std::vector<float> places;
    for (int i = first; i < draw->VtxBuffer.Size; ++i) {
      places.push_back(draw->VtxBuffer[i].pos.x);
      places.push_back(draw->VtxBuffer[i].pos.y);
    }
    ImGui::Render();
    return places;
  }

 private:
  ImGuiContext* context_ = ImGui::CreateContext();
};

}  // namespace

TEST_F(Headpiece, StaysAsItIsFromFrameToFrame) {
  const Scene scene{.seed = 3, .quarry = "skull", .count = 3};
  const std::vector<float> first = Cut(scene);
  const std::vector<float> second = Cut(scene);
  ASSERT_GT(first.size(), 1000u);
  ASSERT_EQ(second.size(), first.size());
  for (std::size_t i = 0; i < first.size(); ++i) {
    ASSERT_NEAR(second[i], first[i], 0.01f) << i;
  }
}

TEST_F(Headpiece, IsAnotherForEachQuestAndEachLand) {
  const Scene scene{.seed = 3, .quarry = "skull", .count = 3};
  const std::vector<float> first = Cut(scene);
  Scene other = scene;
  other.seed = 4;
  EXPECT_NE(Cut(other), first);
  other = scene;
  other.count = 1;
  EXPECT_NE(Cut(other), first);
  for (const Scene::Land land : {Scene::Land::kVolcano, Scene::Land::kVault,
                                 Scene::Land::kColonnade, Scene::Land::kTown}) {
    other = scene;
    other.land = land;
    EXPECT_NE(Cut(other), first);
  }
}
