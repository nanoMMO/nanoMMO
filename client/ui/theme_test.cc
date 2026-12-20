#include "client/ui/theme.h"

#include <imgui.h>

#include <algorithm>
#include <cstdint>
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

namespace {

// Skills from the file that go on the bar, from the lowest level up.
std::vector<uint32_t> BarSkills(const nanommo::SkillTable& skills) {
  nanommo::Hotbar hotbar(skills);
  nanommo::protocol::World world;
  for (const auto& [id, skill] : skills.by_id) {
    world.add_skills(id);
  }
  std::vector<uint32_t> ids;
  for (const nanommo::skills::Skill* skill : hotbar.Learnt(world)) {
    ids.push_back(skill->id());
  }
  return ids;
}

}  // namespace

TEST(Hotbar, KeepsThePlayersSlots) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  const std::vector<uint32_t> ids = BarSkills(skills);
  ASSERT_GE(ids.size(), 3u);
  nanommo::Hotbar hotbar(skills);
  // Empty slots stay where they are, and a skill the content doesn't have
  // any more is left out.
  hotbar.Arrange({ids[0], 0, ids[1], 999});
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0], 0, ids[1]}));
  EXPECT_EQ(hotbar.KeyOf(ids[1]), "3");
  EXPECT_EQ(hotbar.KeyOf(ids[2]), std::nullopt);
  // Onto a slot with a skill, two swap, and onto an empty one, it moves.
  hotbar.Place(ids[1], 0);
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[1], 0, ids[0]}));
  hotbar.Place(ids[0], 10);
  EXPECT_EQ(hotbar.KeyOf(ids[0]), "s2");
  // From the window, into the first empty slot, once.
  hotbar.Add(ids[2]);
  hotbar.Add(ids[2]);
  EXPECT_EQ(hotbar.KeyOf(ids[2]), "2");
  hotbar.Remove(0);
  EXPECT_EQ(hotbar.KeyOf(ids[1]), std::nullopt);
  EXPECT_TRUE(hotbar.TakeRearranged());
  EXPECT_FALSE(hotbar.TakeRearranged());
}

TEST(Hotbar, FillsOnceAndSaysWhatsLearnt) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  const std::vector<uint32_t> ids = BarSkills(skills);
  ASSERT_GE(ids.size(), 2u);
  nanommo::Hotbar hotbar(skills);
  hotbar.Arrange({});
  nanommo::protocol::World world;
  world.add_skills(ids[0]);
  // What the player came in knowing goes on the bar, and isn't new.
  EXPECT_TRUE(hotbar.Know(world).empty());
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0]}));
  // One learnt after is new, and waits in the window for the bar.
  world.add_skills(ids[1]);
  EXPECT_EQ(hotbar.Know(world), (std::vector<uint32_t>{ids[1]}));
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0]}));
  EXPECT_TRUE(hotbar.Know(world).empty());
}

TEST(Theme, FadesAWindowLeftAlone) {
  // Whole while in use and for a while after, then down to its share.
  EXPECT_FLOAT_EQ(nanommo::Showing(0.0, 0.5f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::Showing(nanommo::kLeftAlone, 0.5f), 1.0f);
  EXPECT_FLOAT_EQ(
      nanommo::Showing(nanommo::kLeftAlone + nanommo::kFading / 2.0, 0.5f),
      0.75f);
  EXPECT_FLOAT_EQ(
      nanommo::Showing(nanommo::kLeftAlone + nanommo::kFading, 0.5f), 0.5f);
  EXPECT_FLOAT_EQ(nanommo::Showing(60.0, 0.5f), 0.5f);
  // A share of all of it doesn't fade.
  EXPECT_FLOAT_EQ(nanommo::Showing(60.0, 1.0f), 1.0f);
}

TEST(Theme, FadesAPanelClickedAndLeftWithAPaneInIt) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  nanommo::SetFaded(nanommo::kFaded);
  // The most alpha the panel's own draw list has, after a frame with the
  // mouse where it's put, held down or not.
  const auto frame = [&](ImVec2 mouse, bool down) {
    io.DeltaTime = 0.1f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({400.0f, 200.0f});
    ImGui::SetNextWindowSize({400.0f, 300.0f});
    int alpha = 0;
    if (nanommo::BeginPanel("Quests", nullptr)) {
      ImGui::BeginChild("list", {150.0f, 0.0f});
      ImGui::TextUnformatted("None yet.");
      ImGui::EndChild();
      ImDrawList* draw = ImGui::GetWindowDrawList();
      nanommo::EndPanel();
      for (const ImDrawVert& vertex : draw->VtxBuffer) {
        alpha = std::max(
            alpha, static_cast<int>((vertex.col >> IM_COL32_A_SHIFT) & 0xFF));
      }
    }
    ImGui::Render();
    return alpha;
  };
  const ImVec2 inside{600.0f, 350.0f};
  const ImVec2 away{5.0f, 5.0f};
  frame(inside, false);
  frame(inside, true);
  frame(inside, false);
  // Whole while the mouse is over it, and for a while after it goes.
  for (int k = 0; k < 20; ++k) {
    frame(inside, false);
  }
  const int whole = frame(away, false);
  int faded = whole;
  for (int k = 0; k < 50; ++k) {
    faded = frame(away, false);
  }
  EXPECT_LT(faded, whole);
  nanommo::SetFaded(1.0f);
  ImGui::DestroyContext();
}

TEST(Theme, PutsTooltipsClearOfThePointerAtEachScale) {
  // ImGui puts a tooltip 16 by 10 times this from the mouse, which scaling
  // once rounded down to nothing, under the pointer.
  ImGuiContext* context = ImGui::CreateContext();
  for (const float scale : {0.75f, 1.0f, 2.0f}) {
    nanommo::ApplyTheme(scale);
    EXPECT_GE(ImGui::GetStyle().MouseCursorScale, 1.5f) << scale;
  }
  ImGui::DestroyContext(context);
}
