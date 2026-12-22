#include "client/ui/game_menu.h"

#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"

namespace {

using nanommo::GameMenu;
using nanommo::MenuTab;

const std::vector<std::pair<int, MenuTab>> kKeys = {
    {KEY_C, MenuTab::kCharacter}, {KEY_P, MenuTab::kSkills},
    {KEY_T, MenuTab::kQuests},    {KEY_M, MenuTab::kMap},
    {KEY_K, MenuTab::kCrafting},  {KEY_Y, MenuTab::kSocial},
    {KEY_G, MenuTab::kSocial},    {KEY_O, MenuTab::kSettings},
    {KEY_H, MenuTab::kSettings}};

}  // namespace

TEST(GameMenu, OpensAtATabByItsKeyAndClosesByTheSameOne) {
  for (const auto& [key, tab] : kKeys) {
    GameMenu menu;
    menu.Press(key);
    EXPECT_TRUE(menu.open()) << key;
    EXPECT_EQ(menu.tab(), tab) << key;
    menu.Press(key);
    EXPECT_FALSE(menu.open()) << key;
  }
}

TEST(GameMenu, GoesToAnotherTabByItsKeyWithoutClosing) {
  GameMenu menu;
  for (const auto& [key, tab] : kKeys) {
    if (menu.open() && menu.tab() == tab && tab != MenuTab::kSettings) {
      continue;
    }
    menu.Press(key);
    EXPECT_TRUE(menu.open()) << key;
    EXPECT_EQ(menu.tab(), tab) << key;
  }
}

TEST(GameMenu, HasTheHelpAndTheSettingsInOneTab) {
  GameMenu menu;
  menu.Press(KEY_H);
  EXPECT_TRUE(menu.helps());
  menu.Press(KEY_O);
  EXPECT_TRUE(menu.open());
  EXPECT_FALSE(menu.helps());
  menu.Press(KEY_H);
  EXPECT_TRUE(menu.open());
  EXPECT_TRUE(menu.helps());
  menu.Press(KEY_H);
  EXPECT_FALSE(menu.open());
}

TEST(GameMenu, TurnsTheTabsAndGoesRoundAtTheEnds) {
  GameMenu menu;
  menu.Press(KEY_E);
  EXPECT_FALSE(menu.open());
  menu.Open(MenuTab::kCharacter);
  menu.Press(KEY_E);
  EXPECT_EQ(menu.tab(), MenuTab::kSkills);
  menu.Press(KEY_LEFT);
  menu.Press(KEY_Q);
  EXPECT_EQ(menu.tab(), MenuTab::kSettings);
  menu.Press(KEY_RIGHT);
  EXPECT_EQ(menu.tab(), MenuTab::kCharacter);
  EXPECT_TRUE(menu.open());
}

TEST(GameMenu, ClosesOnAWalkingKeyAndOpensAgainWhereItWas) {
  for (const int key : {KEY_W, KEY_A, KEY_S, KEY_D}) {
    GameMenu menu;
    menu.Open(MenuTab::kCrafting);
    menu.Press(key);
    EXPECT_FALSE(menu.open()) << key;
    menu.Press(key);
    EXPECT_FALSE(menu.open()) << key;
    menu.Open();
    EXPECT_EQ(menu.tab(), MenuTab::kCrafting) << key;
  }
}

TEST(GameMenu, ShowsTheMapWhileTabIsHeld) {
  GameMenu menu;
  menu.Press(KEY_TAB);
  EXPECT_TRUE(menu.open());
  EXPECT_EQ(menu.tab(), MenuTab::kMap);
  menu.Release(KEY_TAB);
  EXPECT_FALSE(menu.open());

  menu.Press(KEY_TAB);
  menu.Press(KEY_T);
  menu.Release(KEY_TAB);
  EXPECT_TRUE(menu.open());
  EXPECT_EQ(menu.tab(), MenuTab::kQuests);

  menu.Press(KEY_TAB);
  EXPECT_EQ(menu.tab(), MenuTab::kQuests);
  menu.Release(KEY_TAB);
  EXPECT_TRUE(menu.open());
}

TEST(GameMenu, ShowsTheWorldForAMomentOnABlowAndStaysOpen) {
  ImGuiContext* context = ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {1920.0f, 1080.0f};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  nanommo::LoadFonts(nanommo::FontFolder());
  nanommo::ApplyTheme(1.0f);
  GameMenu menu;
  const auto frames = [&](int health, int count) {
    for (int i = 0; i < count; ++i) {
      io.DeltaTime = 1.0f / 60.0f;
      ImGui::NewFrame();
      if (menu.Begin({.health = health, .most = 100})) {
        menu.End();
      }
      ImGui::Render();
    }
  };
  frames(100, 2);
  EXPECT_FALSE(menu.showing());
  EXPECT_FLOAT_EQ(menu.veil(), 0.0f);
  menu.Press(KEY_M);
  frames(100, 60);
  EXPECT_FLOAT_EQ(menu.veil(), 1.0f);
  frames(80, 1);
  EXPECT_LT(menu.veil(), 0.5f);
  EXPECT_TRUE(menu.open());
  frames(80, 60);
  EXPECT_FLOAT_EQ(menu.veil(), 1.0f);
  frames(90, 1);
  EXPECT_FLOAT_EQ(menu.veil(), 1.0f);
  menu.Close();
  frames(90, 60);
  EXPECT_FALSE(menu.showing());
  ImGui::DestroyContext(context);
}
