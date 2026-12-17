#include "client/ui/login_screen.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "absl/status/statusor.h"
#include "client/platform/window.h"
#include "client/ui/theme.h"
#include "common/content/figures.pb.h"
#include "common/content/items.h"
#include "common/content/rig.pb.h"
#include "gtest/gtest.h"

namespace {

// A sword and a shirt worn from the start, a second sword, which doesn't fit
// the hand the first holds, and potions, which nobody wears.
nanommo::ItemTable Kit() {
  return *nanommo::ParseItems(R"pb(
    starting { item: 1 }
    starting { item: 2 }
    starting { item: 4 }
    starting { item: 3 count: 3 }
    items {
      id: 1
      weapon { reach: 1.6 swing_ms: 2000 hit_ms: 900 damage: 15 }
      equip { slot: SLOT_MAIN_HAND }
    }
    items {
      id: 2
      equip { slot: SLOT_BODY }
    }
    items {
      id: 3
      stack: 10
      use { heal: 40 cooldown_ms: 10000 }
    }
    items {
      id: 4
      weapon { reach: 1.8 swing_ms: 2000 hit_ms: 900 damage: 20 }
      equip { slot: SLOT_MAIN_HAND }
    }
  )pb");
}

using Built = std::optional<nanommo::protocol::LoginRequest>;

// A hidden window, which raylib needs for the texture the screen draws its
// character into, and ImGui frames over it, which take the keys, the
// characters and the mouse the test gives them, as the game's frames do.
class Frames {
 public:
  Frames()
      : window_(nanommo::Window::Create("test", 64, 64,
                                        nanommo::Window::Visibility::kHidden)) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1280.0f, 720.0f};
    io.IniFilename = nullptr;
    // The fonts' atlas makes its textures as it goes, which stay unuploaded
    // here, as no renderer draws the frames.
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    nanommo::LoadFonts(nanommo::FontFolder());
  }
  ~Frames() { ImGui::DestroyContext(); }

  Frames(const Frames&) = delete;
  Frames& operator=(const Frames&) = delete;

  bool open() const { return window_.ok(); }

  Built Frame(const std::function<Built()>& build, ImVec2 mouse = {5.0f, 5.0f},
              bool down = false) {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    io.AddMousePosEvent(mouse.x, mouse.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    ImGui::NewFrame();
    Built built = build();
    ImGui::Render();
    return built;
  }

  // The key down for a frame and up for the next, and what either asked.
  Built Press(const std::function<Built()>& build, ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    Built down = Frame(build);
    ImGui::GetIO().AddKeyEvent(key, false);
    Built up = Frame(build);
    return down ? down : up;
  }

  // The text, typed into the field that has the keyboard.
  void Type(const std::function<Built()>& build, const char* text) {
    ImGui::GetIO().AddInputCharactersUTF8(text);
    Frame(build);
  }

  // Clicks down the middle of the screen, a few points at a time, as a player
  // does who reads the panel and clicks its button, and returns the first
  // request a click asks for. It stops early, without one, once `done` holds.
  Built ClickThrough(
      const std::function<Built()>& build,
      const std::function<bool()>& done = [] { return false; }) {
    for (float y = 300.0f; y < 720.0f; y += 6.0f) {
      for (const bool down : {false, true, false}) {
        if (Built built = Frame(build, {600.0f, y}, down)) {
          return built;
        }
        if (done()) {
          return std::nullopt;
        }
      }
    }
    return std::nullopt;
  }

 private:
  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
};

// Whether the last frame drew the window, by its ImGui name.
bool Drawn(const char* name) {
  const ImGuiWindow* window = ImGui::FindWindowByName(name);
  return window != nullptr && window->Active;
}

// The login screen's first frames, a window that fits its fields showing
// from its second, with the player's name typed into the field that takes
// the keyboard as it opens, then their password after a Tab.
void FillTheLogin(Frames& frames, const std::function<Built()>& build) {
  for (int frame = 0; frame < 3; ++frame) {
    frames.Frame(build);
  }
  frames.Type(build, "adrian");
  frames.Press(build, ImGuiKey_Tab);
  frames.Type(build, "secret");
}

constexpr char kLost[] = "The connection to the world was lost.";

}  // namespace

TEST(LoginScreen, DrawsANewCharacterInTheKitItllStartWith) {
  nanommo::protocol::CharacterListing fresh;
  fresh.set_id(7);
  fresh.set_fresh(true);
  const nanommo::Figure figure = nanommo::LoginScreen::FigureOf(fresh, Kit());
  EXPECT_EQ(figure.id, 7u);
  // The first sword in the hand, the shirt on, and nothing of the rest.
  EXPECT_EQ(figure.weapon, 1u);
  EXPECT_EQ(figure.wearing, std::vector<uint32_t>{2});
  EXPECT_EQ(figure.to, nanommo::protocol::MOTION_IDLE);
}

TEST(LoginScreen, DrawsACharacterThatsPlayedInWhatItWears) {
  nanommo::protocol::CharacterListing played;
  played.set_id(8);
  played.set_weapon(4);
  played.add_wearing(2);
  const nanommo::Figure figure = nanommo::LoginScreen::FigureOf(played, Kit());
  EXPECT_EQ(figure.weapon, 4u);
  EXPECT_EQ(figure.wearing, std::vector<uint32_t>{2});
}

TEST(LoginScreen, AsksTheLoginServerNothingWhileTheLostPanelIsUp) {
  Frames frames;
  ASSERT_TRUE(frames.open());
  const nanommo::ItemTable items = Kit();
  const nanommo::figures::Figures figures;
  const nanommo::rig::Rig rig;
  nanommo::LoginScreen screen(0, items, figures, rig);
  const auto build = [&] { return screen.Build(); };
  FillTheLogin(frames, build);

  // Enter in the password field, which logs in while the panel is down.
  screen.ShowLost(kLost);
  EXPECT_FALSE(frames.Press(build, ImGuiKey_Enter));
  EXPECT_TRUE(Drawn("##lost"));
  EXPECT_FALSE(Drawn("##account"));
}

TEST(LoginScreen, ShowsTheLoginAgainOnceContinueTakesTheLostPanelAway) {
  Frames frames;
  ASSERT_TRUE(frames.open());
  const nanommo::ItemTable items = Kit();
  const nanommo::figures::Figures figures;
  const nanommo::rig::Rig rig;
  nanommo::LoginScreen screen(0, items, figures, rig);
  const auto build = [&] { return screen.Build(); };
  FillTheLogin(frames, build);
  screen.ShowLost(kLost);

  // Continue sends no request, and the login under it logs in with what was
  // typed before the panel came up.
  EXPECT_FALSE(frames.ClickThrough(build, [] { return !Drawn("##lost"); }));
  const Built asked = frames.ClickThrough(build);
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->username(), "adrian");
}
