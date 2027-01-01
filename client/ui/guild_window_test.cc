#include "client/ui/guild_window.h"

#include <cstdint>
#include <deque>
#include <optional>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/protocol/nanommo.pb.h"

TEST(GuildWindow, FoundingByEnterOrClickRequiresTheDisplayedPrice) {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1280.0f, 720.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  nanommo::ApplyTheme(1.0f);
  nanommo::guilds::Guilds rules;
  rules.set_founding_gold(36);
  nanommo::GuildWindow guild(rules);
  rules.set_founding_gold(37);
  std::optional<nanommo::protocol::GuildAction> asked;
  ImVec2 button;
  const auto frame = [&](uint32_t gold, bool focus = false) {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("Guild test");
    if (focus) {
      ImGui::SetKeyboardFocusHere();
    }
    asked =
        guild.BuildPage({{30.0f, 60.0f}, {800.0f, 600.0f}}, {}, 1, {}, gold);
    button = ImGui::GetItemRectMin();
    ImGui::End();
    ImGui::Render();
  };
  frame(36, true);
  frame(36);
  io.AddInputCharactersUTF8("Meadow");
  frame(36);
  io.AddKeyEvent(ImGuiKey_Enter, true);
  frame(36);
  EXPECT_FALSE(asked.has_value());
  io.AddKeyEvent(ImGuiKey_Enter, false);
  frame(36);
  io.AddMousePosEvent(button.x + 10.0f, button.y + 10.0f);
  frame(36);
  for (const uint32_t gold : {36u, 37u}) {
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(gold);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(gold);
    EXPECT_EQ(asked.has_value(), gold == 37);
    if (asked) {
      EXPECT_EQ(asked->create(), "Meadow");
    }
  }
  ImGui::DestroyContext();
}

TEST(GuildWindow, SaysHowLongAWarHasLeftInMinutesAndSeconds) {
  EXPECT_EQ(nanommo::TimeLeft(1800), "30:00");
  EXPECT_EQ(nanommo::TimeLeft(1745), "29:05");
  EXPECT_EQ(nanommo::TimeLeft(59), "0:59");
  EXPECT_EQ(nanommo::TimeLeft(0), "0:00");
}

TEST(GuildWindow, CountsAWarDownBetweenTheServersMessages) {
  nanommo::WarClock clock;
  nanommo::protocol::GuildWar war;
  war.set_left(1800);
  EXPECT_EQ(clock.Left(war, 100.0), 1800);
  EXPECT_EQ(clock.Left(war, 112.5), 1788);
  war.set_left(1779);
  EXPECT_EQ(clock.Left(war, 121.0), 1779);
  EXPECT_EQ(clock.Left(war, 122.0), 1778);
  EXPECT_EQ(clock.Left(war, 9000.0), 0);
}

TEST(ResultOf, GoesToTheSideWithMoreKills) {
  nanommo::protocol::GuildWar war;
  EXPECT_STREQ(nanommo::ResultOf(war), "Draw");
  war.set_kills(3);
  EXPECT_STREQ(nanommo::ResultOf(war), "Victory");
  war.set_enemy_kills(4);
  EXPECT_STREQ(nanommo::ResultOf(war), "Defeat");
}

TEST(GuildWindow, ReadsAnAmountOfGold) {
  EXPECT_EQ(nanommo::TypedGold("120"), 120u);
  EXPECT_EQ(nanommo::TypedGold("999999999"), 999'999'999u);
  for (const char* typed : {"", "0", "-5", "1.5", "+", "1000000000"}) {
    EXPECT_FALSE(nanommo::TypedGold(typed).has_value()) << typed;
  }
}

TEST(GuildWindow, ShowsTheLeaderAnAskForAWarForAMinute) {
  std::deque<nanommo::protocol::Chat> chat(3);
  chat[0].set_at(1000);
  chat[1].set_at(1010);
  chat[1].mutable_message()->set_text(
      "$0 asks $1 to war. Your leader types /war $0 to say yes.");
  chat[1].mutable_message()->add_args()->set_name("Blue");
  chat[2].set_at(1020);
  nanommo::protocol::Guild yours;
  yours.set_rank(nanommo::protocol::RANK_OFFICER);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), nullptr);
  yours.set_rank(nanommo::protocol::RANK_LEADER);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), &chat[1]);
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1070), nullptr);
  yours.mutable_war()->set_enemy("Blue");
  EXPECT_EQ(nanommo::WarAsk(chat, yours, 1030), nullptr);
}
