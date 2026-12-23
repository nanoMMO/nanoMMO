#include "client/ui/talk_window.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"

namespace {

constexpr uint32_t kFirst = 4;
constexpr uint32_t kGuard = 1;

struct Heard {
  std::vector<nanommo::protocol::Input> reports;
};

Heard ClickThrough(nanommo::TalkWindow& window) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  std::vector<nanommo::Figure> figures(2);
  figures[0].id = 1;
  figures[0].you = true;
  figures[1].id = 9;
  figures[1].npc = true;

  Heard heard;
  const auto frame = [&](ImVec2 mouse, bool down) {
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    if (const std::optional<nanommo::protocol::Input> report =
            window.Build(figures)) {
      heard.reports.push_back(*report);
    }
    ImGui::Render();
  };
  frame({5.0f, 5.0f}, false);
  frame({5.0f, 5.0f}, false);
  for (int round = 0; round < 3 && window.open(); ++round) {
    for (float y = 200.0f; y < 720.0f && window.open(); y += 6.0f) {
      const ImVec2 at{490.0f, y};
      frame(at, false);
      frame(at, true);
      frame(at, false);
    }
  }
  ImGui::DestroyContext();
  return heard;
}

bool Covers(nanommo::TalkWindow& window, ImVec2 display, ImVec2 at) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = display;
  io.DeltaTime = 1.0f / 60.0f;
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  std::vector<nanommo::Figure> figures(2);
  figures[0].id = 1;
  figures[0].you = true;
  figures[1].id = 9;
  figures[1].npc = true;
  for (int frame = 0; frame < 4; ++frame) {
    io.AddMousePosEvent(at.x, at.y);
    ImGui::NewFrame();
    window.Build(figures);
    ImGui::Render();
  }
  const bool covers = io.WantCaptureMouse;
  ImGui::DestroyContext();
  return covers;
}

nanommo::Figure Guard() {
  nanommo::Figure guard;
  guard.id = 9;
  guard.npc = true;
  guard.kind = kGuard;
  guard.name = "Guard";
  guard.meets = {kFirst};
  return guard;
}

}  // namespace

TEST(TalkWindow, OpensForAQuestThatWaitsForTheNpc) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::TalkWindow window(content);
  nanommo::protocol::Quests yours;
  EXPECT_FALSE(window.Hear(Guard(), yours));
  (*yours.mutable_on())[kFirst] = 0b0000;
  EXPECT_FALSE(window.Hear(Guard(), yours));
  EXPECT_FALSE(window.open());
  (*yours.mutable_on())[kFirst] = 0b0001;
  EXPECT_TRUE(window.Hear(Guard(), yours));
  EXPECT_TRUE(window.open());
  (*yours.mutable_on())[kFirst] = 0b0011;
  EXPECT_FALSE(window.Hear(Guard(), yours));
}

TEST(TalkWindow, ReportsAnNpcOnceAllPagesAreRead) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::TalkWindow window(content);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kFirst] = 0b0001;
  ASSERT_TRUE(window.Hear(Guard(), yours));
  const Heard heard = ClickThrough(window);
  EXPECT_FALSE(window.open());
  ASSERT_EQ(heard.reports.size(), 1u);
  EXPECT_EQ(heard.reports[0].hear().npc(), 9u);
  EXPECT_EQ(heard.reports[0].hear().quest(), kFirst);
}

TEST(TalkWindow, LeavesTheNpcInTheMiddleOfTheScreenInView) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Quests yours;
  (*yours.mutable_on())[kFirst] = 0b0001;
  const auto covers = [&](ImVec2 display, ImVec2 at) {
    nanommo::TalkWindow window(content);
    EXPECT_TRUE(window.Hear(Guard(), yours));
    return Covers(window, display, at);
  };
  constexpr ImVec2 kComputer{1920.0f, 1080.0f};
  EXPECT_FALSE(covers(kComputer, {960.0f, 520.0f}));
  EXPECT_TRUE(covers(kComputer, {960.0f, 850.0f}));
  constexpr ImVec2 kPhone{1125.0f, 520.0f};
  EXPECT_FALSE(covers(kPhone, {562.0f, 250.0f}));
  EXPECT_TRUE(covers(kPhone, {700.0f, 330.0f}));
}
