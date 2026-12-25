#include "client/ui/viewer_window.h"

#include <functional>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"
#include "common/content/content.h"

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

  void Type(const char* text) {
    ASSERT_TRUE(ClickUntil([] { return ImGui::GetIO().WantTextInput; }));
    ImGui::GetIO().AddInputCharactersUTF8(text);
    Frame({5.0f, 5.0f}, false);
    Frame({5.0f, 5.0f}, false);
  }

  /// Clicks its way over the panel until `done`.
  bool ClickUntil(const std::function<bool()>& done) {
    for (float y = 24.0f; y < 700.0f; y += 8.0f) {
      for (float x = 880.0f; x < 1250.0f; x += 16.0f) {
        Click({x, y});
        if (done()) {
          return true;
        }
      }
    }
    return false;
  }

 private:
  void Click(ImVec2 at) {
    Frame(at, false);
    Frame(at, true);
    Frame(at, false);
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

TEST(ViewerWindow, AClickPicksACreatureASkillAndASwing) {
  nanommo::Viewer viewer(*nanommo::ReadContent(NANOMMO_CONTENT), "Skeleton");
  Screen screen(viewer);
  screen.Type("ash skel");
  const auto named = [&viewer] {
    return viewer.content().monsters.kinds.at(viewer.kind()).name();
  };
  ASSERT_TRUE(screen.ClickUntil([&] { return named() == "Ash Skeleton"; }));
  EXPECT_TRUE(screen.ClickUntil(
      [&] { return viewer.motion() == protocol::MOTION_SKILL; }));
  EXPECT_EQ(viewer.which(), 1u);
  EXPECT_TRUE(screen.ClickUntil([&] { return viewer.variant() == 1u; }));
  EXPECT_TRUE(screen.ClickUntil([&] { return viewer.playing().paused; }));
  EXPECT_EQ(named(), "Ash Skeleton");
}

}  // namespace
