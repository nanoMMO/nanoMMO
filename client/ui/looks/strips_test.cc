#include "client/ui/looks/strips.h"

#include <imgui.h>
#include "gtest/gtest.h"

namespace {

using nanommo::looks::Strips;

class StripsTest : public testing::Test {
 protected:
  StripsTest() : context_(ImGui::CreateContext()) {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {640.0f, 480.0f};
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();
    ImGui::NewFrame();
    ImGui::SetNextWindowSize({400.0f, 300.0f});
    ImGui::Begin("lines", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground);
  }

  ~StripsTest() override {
    ImGui::End();
    ImGui::EndFrame();
    ImGui::DestroyContext(context_);
  }

  static int Added(bool picture, bool skips) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int before = draw->VtxBuffer.Size;
    int own = 0;
    Strips strips(draw, Strips::Behind::kAll);
    strips.Next();
    if (picture) {
      draw->AddRectFilled({10.0f, 10.0f}, {40.0f, 40.0f}, IM_COL32_WHITE, 6.0f);
      own = draw->VtxBuffer.Size - before;
      if (skips) {
        strips.Skip();
      }
    }
    ImGui::TextUnformatted("left behind");
    strips.End();
    return draw->VtxBuffer.Size - before - own;
  }

 private:
  ImGuiContext* context_;
};

}  // namespace

TEST_F(StripsTest, LeavesAPictureInALineWithoutAShadow) {
  const int text = Added(false, false);
  EXPECT_GT(text, 0);
  EXPECT_GT(Added(true, false), text);
  EXPECT_EQ(Added(true, true), text);
}

TEST_F(StripsTest, CastsNoShadowOfWhatIsDrawnBeforeTheFirstLine) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const int before = draw->VtxBuffer.Size;
  Strips strips(draw, Strips::Behind::kAll);
  draw->AddRectFilled({10.0f, 10.0f}, {40.0f, 40.0f}, IM_COL32_WHITE);
  strips.End();
  EXPECT_EQ(draw->VtxBuffer.Size - before, 4);
}
