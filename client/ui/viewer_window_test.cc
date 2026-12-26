#include "client/ui/viewer_window.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string_view>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/strings/match.h"
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"
#include "common/content/skills.h"

namespace {
namespace protocol = nanommo::protocol;

class Screen {
 public:
  explicit Screen(nanommo::Viewer& viewer) : viewer_(viewer) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1280.0f, 720.0f};
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());
    Frame({5.0f, 5.0f}, false);
    Frame({5.0f, 5.0f}, false);
  }
  ~Screen() { ImGui::DestroyContext(); }
  Screen(const Screen&) = delete;
  Screen& operator=(const Screen&) = delete;

  void Search(const char* text) {
    Click("##search");
    ImGui::GetIO().AddInputCharactersUTF8(text);
    Frame({5.0f, 5.0f}, false);
    Frame({5.0f, 5.0f}, false);
  }

  void Click(const char* label) {
    ClickOn(ImGui::FindWindowByName("Viewer")->GetID(label), label);
  }

  /// `ids` are those pushed before the label in the list.
  void ClickInList(std::initializer_list<int> ids, const char* label) {
    ImGuiID id = 0;
    for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
      if (std::string_view(window->Name).contains("##list")) {
        id = window->ID;
      }
    }
    for (const int pushed : ids) {
      id = ImHashData(&pushed, sizeof(pushed), id);
    }
    ClickOn(ImHashStr(label, 0, id), label);
  }

  const nanommo::ViewerWindow& window() const { return window_; }

 private:
  void ClickOn(ImGuiID wanted, const char* label) {
    for (float y = 24.0f; y < 700.0f; y += 8.0f) {
      for (float x = 872.0f; x < 1256.0f; x += 12.0f) {
        Frame({x, y}, false);
        if (ImGui::GetCurrentContext()->HoveredId == wanted) {
          Frame({x, y}, true);
          Frame({x, y}, false);
          return;
        }
      }
    }
    ADD_FAILURE() << "there's no " << label;
  }

  void Frame(ImVec2 mouse, bool down) {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    window_.Build(viewer_);
    ImGui::Render();
  }

  nanommo::Viewer& viewer_;
  nanommo::ViewerWindow window_;
};

const nanommo::Content& GamesContent() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

TEST(ViewerWindow, AClickPicksACreatureASkillAndASwing) {
  nanommo::Viewer viewer(GamesContent(), "Ash Skeleton");
  const uint32_t wanted = viewer.kind();
  const nanommo::monsters::Kind& kind =
      GamesContent().monsters.kinds.at(wanted);
  viewer.Pick(GamesContent().monsters.kinds.begin()->first);
  ASSERT_NE(viewer.kind(), wanted);
  Screen screen(viewer);
  screen.Search("ash skel");
  screen.ClickInList({static_cast<int>(wanted)}, "Ash Skeleton");
  EXPECT_EQ(viewer.kind(), wanted);
  screen.Click(kind.skills(0).name().c_str());
  EXPECT_EQ(viewer.motion(), protocol::MOTION_SKILL);
  EXPECT_EQ(viewer.which(), kind.skills(0).id());
  screen.Click("Swing 2");
  EXPECT_EQ(viewer.variant(), 1u);
  screen.Click("25%");
  EXPECT_EQ(viewer.playing().speed, 0.25f);
  screen.Click("Pause");
  EXPECT_TRUE(viewer.playing().paused);
}

TEST(ViewerWindow, HasGrassOnTheLandsAndWhereItIsPicked) {
  nanommo::Viewer viewer(GamesContent(), "Spider");
  Screen screen(viewer);
  screen.Click("Idle");
  EXPECT_FALSE(screen.window().grass());
  screen.Click("Grass");
  EXPECT_TRUE(screen.window().grass());
  screen.Click("Grass");
  EXPECT_FALSE(screen.window().grass());
  screen.Click("Land");
  EXPECT_TRUE(screen.window().grass());
}

TEST(ViewerWindow, TheOtherPagesHaveTheCharacterAndTheLands) {
  nanommo::Viewer viewer(GamesContent(), "Skeleton");
  Screen screen(viewer);
  screen.Click("Skills");
  screen.ClickInList({1}, "Thrust");
  ASSERT_NE(viewer.character(), nullptr);
  EXPECT_EQ(viewer.motion(), protocol::MOTION_SKILL);
  EXPECT_EQ(viewer.which(), 1u);

  screen.Click("Emotes");
  screen.ClickInList({}, "/bow");
  EXPECT_EQ(viewer.which(), nanommo::EmoteSkill(2));

  screen.Click("Items");
  screen.Search("sword");
  const auto& items = GamesContent().items.by_id;
  const auto sword = std::ranges::find_if(items, [](const auto& item) {
    return item.second.has_weapon() &&
           absl::StrContainsIgnoreCase(item.second.name(), "sword");
  });
  ASSERT_NE(sword, items.end());
  constexpr nanommo::items::Slot kHand = nanommo::items::SLOT_MAIN_HAND;
  const bool wore = viewer.character()->Wears(kHand, sword->first);
  screen.ClickInList({kHand, static_cast<int>(sword->first)},
                     sword->second.name().c_str());
  EXPECT_NE(viewer.character()->Wears(kHand, sword->first), wore);

  screen.Click("Land");
  screen.ClickInList({}, "Rain");
  EXPECT_EQ(viewer.sky().weather, protocol::WEATHER_RAIN);
  screen.ClickInList({}, "18:00");
  EXPECT_EQ(viewer.sky().day, 0.75f);
}

}  // namespace
