#include "client/ui/theme.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/chat_window.h"
#include "client/ui/hotbar.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/parts.h"
#include "common/content/content.h"

TEST(Theme, ScalesTheInterfaceWithTheScreen) {
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.0f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(2160.0f, 1.0f), 2.0f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.25f), 1.25f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(600.0f, 1.0f), 0.75f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 10.0f), 2.0f);
}

TEST(Theme, ScalesTheInterfaceByAScreensPointsWhereItsMeasuredInPixels) {
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 1.0f, 2.625f),
                  0.75f * 2.625f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1800.0f, 1.0f, 2.0f),
                  900.0f / 1080.0f * 2.0f);
  EXPECT_FLOAT_EQ(nanommo::InterfaceScale(1080.0f, 2.0f, 2.625f),
                  1.5f * 2.625f);
}

TEST(Theme, KeepsTheTextCursorAndTheBordersUnderAScaleOfOne) {
  ImGuiContext* context = ImGui::CreateContext();
  nanommo::ApplyTheme(0.75f);
  EXPECT_GE(ImGui::GetStyle().InputTextCursorSize, 1.0f);
  EXPECT_GE(ImGui::GetStyle().FrameBorderSize, 1.0f);
  ImGui::DestroyContext(context);
}

TEST(Theme, GivesFontsThatArentPushedTheScreensDensity) {
  ImGuiContext* context = ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {640.0f, 480.0f};
  io.DisplayFramebufferScale = {2.0f, 2.0f};
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.Fonts->AddFontDefault();
  const ImFont* other = io.Fonts->AddFontDefault();
  ImGui::NewFrame();
  nanommo::ShareDensity();
  EXPECT_FLOAT_EQ(other->CurrentRasterizerDensity, 2.0f);
  ImGui::EndFrame();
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
  nanommo::protocol::Chat gone;
  gone.set_text("zero");
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, gone), 3u);
  EXPECT_EQ(nanommo::ChatWindow::Unread(lines, std::nullopt), 3u);
}

namespace {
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
  hotbar.Arrange({ids[0], 0, ids[1], 999});
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0], 0, ids[1]}));
  EXPECT_EQ(hotbar.KeyOf(ids[1]), "3");
  EXPECT_EQ(hotbar.KeyOf(ids[2]), std::nullopt);
  hotbar.Place(ids[1], 0);
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[1], 0, ids[0]}));
  hotbar.Place(ids[0], 11);
  EXPECT_EQ(hotbar.KeyOf(ids[0]), "Shift 2");
  hotbar.Place(ids[0], 9);
  EXPECT_EQ(hotbar.KeyOf(ids[0]), "0");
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
  ASSERT_GE(ids.size(), 3u);
  EXPECT_EQ(ids[0], skills.attack);
  nanommo::Hotbar hotbar(skills);
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0]}));
  nanommo::protocol::World world;
  world.add_skills(ids[1]);
  EXPECT_TRUE(hotbar.Know(world).empty());
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0], ids[1]}));
  world.add_skills(ids[2]);
  EXPECT_EQ(hotbar.Know(world), (std::vector<uint32_t>{ids[2]}));
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{ids[0], ids[1]}));
  EXPECT_TRUE(hotbar.Know(world).empty());
}

TEST(Hotbar, PutsTheAttackBeforeTheSkillsOfAnOlderFile) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  const std::vector<uint32_t> ids = BarSkills(skills);
  ASSERT_GE(ids.size(), 4u);
  nanommo::Hotbar hotbar(skills);
  std::vector<uint32_t> nine(18);
  nine[0] = ids[1];
  nine[8] = ids[2];
  nine[9] = ids[3];
  hotbar.Arrange(hotbar.FromNine(nine));
  EXPECT_EQ(hotbar.KeyOf(skills.attack), "1");
  EXPECT_EQ(hotbar.KeyOf(ids[1]), "2");
  EXPECT_EQ(hotbar.KeyOf(ids[2]), "0");
  EXPECT_EQ(hotbar.KeyOf(ids[3]), "Shift 1");

  hotbar.Arrange(hotbar.FromNine({}));
  EXPECT_EQ(hotbar.Order(), (std::vector<uint32_t>{skills.attack}));
  nanommo::protocol::World world;
  world.add_skills(ids[1]);
  hotbar.Know(world);
  EXPECT_EQ(hotbar.KeyOf(ids[1]), "2");
}

TEST(Hotbar, LosesNoSkillOfAFullOlderFile) {
  const nanommo::SkillTable skills =
      nanommo::ReadContent(NANOMMO_CONTENT)->skills;
  std::vector<uint32_t> nine = BarSkills(skills);
  nine.erase(nine.begin());
  nine.resize(std::min<std::size_t>(nine.size(), 18));
  nanommo::Hotbar hotbar(skills);
  hotbar.Arrange(hotbar.FromNine(nine));
  for (const uint32_t id : nine) {
    EXPECT_TRUE(hotbar.KeyOf(id).has_value()) << id;
  }
}

TEST(Theme, FadesAWindowLeftAlone) {
  EXPECT_FLOAT_EQ(nanommo::Showing(0.0, 0.5f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::Showing(nanommo::kLeftAlone, 0.5f), 1.0f);
  EXPECT_FLOAT_EQ(
      nanommo::Showing(nanommo::kLeftAlone + nanommo::kFading / 2.0, 0.5f),
      0.75f);
  EXPECT_FLOAT_EQ(
      nanommo::Showing(nanommo::kLeftAlone + nanommo::kFading, 0.5f), 0.5f);
  EXPECT_FLOAT_EQ(nanommo::Showing(60.0, 0.5f), 0.5f);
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
  ImGuiContext* context = ImGui::CreateContext();
  for (const float scale : {0.75f, 1.0f, 2.0f}) {
    nanommo::ApplyTheme(scale);
    EXPECT_GE(ImGui::GetStyle().MouseCursorScale, 1.5f) << scale;
  }
  ImGui::DestroyContext(context);
}

TEST(Theme, LeavesTheGroundOfAPanelBehindIt) {
  ImGuiContext* context = ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  ImGui::NewFrame();
  const nanommo::looks::Ground before = nanommo::looks::GroundNow();
  for (const bool fades : {true, false}) {
    nanommo::BeginPanel("Trade", nullptr);
    EXPECT_EQ(nanommo::looks::GroundNow(), nanommo::looks::Ground::kSlab);
    ImGui::TextUnformatted("10 gold");
    nanommo::EndPanel(fades);
    EXPECT_EQ(nanommo::looks::GroundNow(), before);
  }
  bool open = true;
  nanommo::BeginSheet("Bag", &open);
  EXPECT_EQ(nanommo::looks::GroundNow(), nanommo::looks::Ground::kPaper);
  ImGui::TextUnformatted("10 gold");
  nanommo::EndPanel();
  EXPECT_EQ(nanommo::looks::GroundNow(), before);
  ImGui::Render();
  ImGui::DestroyContext(context);
}
