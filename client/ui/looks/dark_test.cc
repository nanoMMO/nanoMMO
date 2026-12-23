#include "client/ui/looks/dark.h"

#include <string>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

namespace {

using nanommo::looks::Trailing;

constexpr int kBars = 60;

class TrailingTest : public testing::Test {
 protected:
  TrailingTest() : context_(ImGui::CreateContext()) {
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {800.0f, 600.0f};
    io.DeltaTime = 0.1f;
    io.Fonts->Build();
  }
  ~TrailingTest() override { ImGui::DestroyContext(context_); }

  std::vector<float> Frame(float share) {
    std::vector<float> behind;
    ImGui::NewFrame();
    ImGui::Begin("bars");
    for (int i = 0; i < kBars; ++i) {
      behind.push_back(Trailing(std::to_string(i).c_str(), share));
    }
    ImGui::End();
    ImGui::EndFrame();
    return behind;
  }

 private:
  ImGuiContext* context_;
};

}  // namespace

TEST_F(TrailingTest, WaitsAndFallsForEachOfManyBars) {
  for (const float behind : Frame(1.0f)) {
    EXPECT_FLOAT_EQ(behind, 1.0f);
  }
  for (const float behind : Frame(0.5f)) {
    EXPECT_FLOAT_EQ(behind, 1.0f);
  }
  std::vector<float> last;
  for (int i = 0; i < 5; ++i) {
    last = Frame(0.5f);
  }
  for (const float behind : last) {
    EXPECT_LT(behind, 1.0f);
    EXPECT_GT(behind, 0.5f);
  }
  for (int i = 0; i < 10; ++i) {
    last = Frame(0.5f);
  }
  for (const float behind : last) {
    EXPECT_FLOAT_EQ(behind, 0.5f);
  }
}
