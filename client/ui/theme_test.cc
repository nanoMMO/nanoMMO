#include "client/ui/theme.h"

#include <imgui.h>

#include <deque>
#include <optional>
#include <vector>

#include "client/ui/chat_window.h"
#include "client/ui/hotbar.h"
#include "common/content/content.h"
#include "gtest/gtest.h"

TEST(Theme, ScalesTheInterfaceWithTheScreen) {
  // At 1080 lines it's its own size, twice that at 4K, and the player's own
  // scale is on top.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.0f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(2160.0f, 1.0f), 2.0f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.25f), 1.25f);
  // On a small screen, it stops shrinking before it can't be read.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(600.0f, 1.0f), 0.75f);
  // And a scale in the settings file past its ends is held to them.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 10.0f), 2.0f);
}

TEST(Theme, ScalesTheInterfaceByAScreensPointsWhereItsMeasuredInPixels) {
  // A phone on Android, 1080 pixels high at 2.625 pixels a point, is 411
  // points high, which is the smallest scale, and that's 1.97 in pixels.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.0f, 2.625f),
                  0.75f * 2.625f);
  // A tablet 1800 pixels high at 2 pixels a point is 900 points high.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1800.0f, 1.0f, 2.0f),
                  900.0f / 1080.0f * 2.0f);
  // The player's own scale is on top here too.
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 2.0f, 2.625f),
                  1.5f * 2.625f);
}

TEST(Theme, KeepsTheTextCursorAndTheBordersUnderAScaleOfOne) {
  // Scaling rounds ImGui's sizes down, which would take the cursor in a field
  // and the borders, a pixel wide, to nothing.
  ImGuiContext* context = ImGui::CreateContext();
  nanommo::ApplyTheme(0.75f);
  EXPECT_GE(ImGui::GetStyle().InputTextCursorSize, 1.0f);
  EXPECT_GE(ImGui::GetStyle().FrameBorderSize, 1.0f);
  ImGui::DestroyContext(context);
}

TEST(Theme, FadesAColour) {
  EXPECT_EQ(nanommo::Faded(IM_COL32(10, 20, 30, 200), 0.5f),
            IM_COL32(10, 20, 30, 100));
  EXPECT_EQ(nanommo::Faded(IM_COL32(10, 20, 30, 200), 2.0f),
            IM_COL32(10, 20, 30, 200));
}

TEST(ChatWindow, CountsTheLinesSinceTheLastOneSeen) {
  std::deque<nanommo::protocol::Chat> lines(3);
  lines[0].set_text("one");
  lines[1].set_text("two");
  lines[2].set_text("three");
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, lines[2]), 0u);
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, lines[0]), 2u);
  // One gone off the top, or none seen yet: all of them are new.
  nanommo::protocol::Chat gone;
  gone.set_text("zero");
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, gone), 3u);
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, std::nullopt), 3u);
}

TEST(Hotbar, KeepsThePlayersOrder) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  nanommo::Hotbar hotbar(skills);
  std::vector<uint32_t> order = hotbar.Order();
  ASSERT_GE(order.size(), 3u);
  // The last first, and the rest as they were.
  std::vector<uint32_t> wanted = {order.back()};
  wanted.insert(wanted.end(), order.begin(), order.end() - 1);
  hotbar.Arrange({order.back()});
  EXPECT_EQ(hotbar.Order(), wanted);
  // A skill the content doesn't have any more is left out.
  hotbar.Arrange({999, order.front()});
  EXPECT_EQ(hotbar.Order().front(), order.front());
}
