#include "client/ui/gui_renderer.h"

#include <memory>

#include <imgui.h>
#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/ui/gui.h"

namespace {

constexpr int kSide = 128;

Color PixelAt(const Image& image, int x, int y) {
  return GetImageColor(image, x, image.height - 1 - y);
}

}  // namespace

TEST(GuiRenderer, DrawsAListOfMoreVerticesThanAnIndexCounts) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", kSide, kSide,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Gui gui;
  const RenderTexture2D target = LoadRenderTexture(kSide, kSide);
  gui.Begin({});
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  constexpr int kRects = 20000;
  for (int i = 0; i < kRects; ++i) {
    draw->AddRectFilled({0.0f, 0.0f}, {32.0f, 32.0f}, IM_COL32(255, 0, 0, 255));
  }
  draw->AddRectFilled({64.0f, 64.0f}, {96.0f, 96.0f}, IM_COL32(0, 255, 0, 255));
  ASSERT_GT(draw->VtxBuffer.Size, 65536);
  BeginTextureMode(target);
  ClearBackground(BLACK);
  gui.End();
  EndTextureMode();

  Image image = LoadImageFromTexture(target.texture);
  EXPECT_EQ(PixelAt(image, 16, 16).r, 255);
  EXPECT_EQ(PixelAt(image, 80, 80).g, 255);
  EXPECT_EQ(PixelAt(image, 48, 48).g, 0);
  EXPECT_EQ(PixelAt(image, 48, 48).r, 0);
  UnloadImage(image);
  UnloadRenderTexture(target);
}
