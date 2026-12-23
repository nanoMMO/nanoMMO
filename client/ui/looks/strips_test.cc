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

  static int Added(bool named) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int before = draw->VtxBuffer.Size;
    Strips strips(draw);
    strips.Next(named);
    ImGui::TextUnformatted("left behind");
    strips.End();
    return draw->VtxBuffer.Size - before;
  }

 private:
  ImGuiContext* context_;
};

}  // namespace

TEST_F(StripsTest, LieBehindTheLinesThatNameThePlayer) {
  EXPECT_EQ(Added(false), 4 * 10);
  EXPECT_GT(Added(true), 4 * 10);
}
