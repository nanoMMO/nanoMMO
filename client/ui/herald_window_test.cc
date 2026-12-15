#include "client/ui/herald_window.h"

#include <imgui.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "client/ui/theme.h"
#include "common/content/content.h"
#include "gtest/gtest.h"

namespace {

// 23 November 2026, at noon, UTC, in seconds since the epoch.
constexpr int64_t kNoon = 1795435200;

using Built = std::optional<nanommo::protocol::Input>;

// ImGui, with nothing to draw on: each frame lays the windows out, and takes
// the mouse where the test puts it, as the game's frames do, so that a window
// is clicked as a player clicks it.
class Frames {
 public:
  Frames() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1280.0f, 720.0f};
    io.IniFilename = nullptr;
    // The fonts' atlas makes its textures as it goes, which nothing uploads.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());
  }
  ~Frames() { ImGui::DestroyContext(); }

  Built Frame(ImVec2 mouse, bool down, const std::function<Built()>& build) {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    Built built = build();
    ImGui::Render();
    return built;
  }

  // Clicks down the middle of the screen, a few points at a time, through the
  // window, until a click asks for something, as a player does who reads the
  // window and clicks its button. Or nothing, when no click does.
  Built ClickThrough(const std::function<Built()>& build) {
    const ImVec2 away{5.0f, 5.0f};
    // A window that fits its words shows from its second frame.
    Frame(away, false, build);
    Frame(away, false, build);
    for (float y = 300.0f; y < 720.0f; y += 6.0f) {
      const ImVec2 at{640.0f, y};
      for (const bool down : {false, true, false}) {
        if (Built built = Frame(at, down, build)) {
          return built;
        }
      }
    }
    return std::nullopt;
  }
};

// You, sworn to the faction, or to none.
std::vector<nanommo::Figure> You(uint32_t faction) {
  std::vector<nanommo::Figure> figures(1);
  figures[0].you = true;
  figures[0].faction = faction;
  return figures;
}

nanommo::protocol::Battle Left(uint32_t seconds) {
  nanommo::protocol::Battle battle;
  battle.set_left(seconds);
  return battle;
}

}  // namespace

TEST(HeraldWindow, AClickSendsTheirOwnToCampusMartiusWhileItsOpen) {
  Frames frames;
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::HeraldWindow window(content.factions, content.campus);
  const std::vector<nanommo::Figure> concordian = You(1);

  // Concordia's herald, the world's fifth NPC, with ten minutes left.
  window.Open(5, "Herald of Concordia", 1);
  const Built asked = frames.ClickThrough(
      [&] { return window.Build(concordian, Left(600), kNoon); });
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->march(), 5u);
  EXPECT_EQ(asked->enlist(), 0u);
  EXPECT_FALSE(window.open());
}

TEST(HeraldWindow, HasNoWayInWhileItsClosedOrForAnother) {
  Frames frames;
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::HeraldWindow window(content.factions, content.campus);

  // Closed, with under a minute left, or to one sworn to another, no click
  // asks for anything, and the window stays.
  for (const auto& [faction, left] :
       {std::pair{1u, 0u}, std::pair{1u, 60u}, std::pair{2u, 600u}}) {
    const std::vector<nanommo::Figure> you = You(faction);
    window.Open(5, "Herald of Concordia", 1);
    EXPECT_FALSE(frames.ClickThrough([&] {
      return window.Build(you, Left(left), kNoon);
    })) << "sworn to "
        << faction << ", with " << left << " s left";
    EXPECT_TRUE(window.open());
    window.Close();
  }
}

TEST(HeraldWindow, SaysWhenItOpensInUtc) {
  EXPECT_EQ(nanommo::Clock(kNoon), "12:00");
  EXPECT_EQ(nanommo::Clock(kNoon + 7 * 60 * 60 + 5 * 60), "19:05");
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_EQ(nanommo::Clock(nanommo::NextOpening(content.campus, kNoon)),
            "19:00");
}
