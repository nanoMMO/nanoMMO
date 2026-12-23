#include "client/ui/login_screen.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/login_scene.h"
#include "client/ui/theme.h"
#include "common/content/figures.pb.h"
#include "common/content/items.h"
#include "common/content/rig.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace {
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

class Frames {
 public:
  Frames()
      : window_(nanommo::Window::Create("test", 64, 64,
                                        nanommo::Window::Visibility::kHidden)) {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {1280.0f, 720.0f};
    io.IniFilename = nullptr;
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

  Built Press(const std::function<Built()>& build, ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    Built down = Frame(build);
    ImGui::GetIO().AddKeyEvent(key, false);
    Built up = Frame(build);
    return down ? down : up;
  }

  void Type(const std::function<Built()>& build, const char* text) {
    ImGui::GetIO().AddInputCharactersUTF8(text);
    Frame(build);
  }

  Built Click(const std::function<Built()>& build, ImVec2 at) {
    Built last;
    for (const bool down : {false, false, true, false, false}) {
      if (Built built = Frame(build, at, down)) {
        last = built;
      }
    }
    return last;
  }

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

bool Drawn(const char* name) {
  const ImGuiWindow* window = ImGui::FindWindowByName(name);
  return window != nullptr && window->Active;
}

void FillTheLogin(Frames& frames, const std::function<Built()>& build) {
  for (int frame = 0; frame < 3; ++frame) {
    frames.Frame(build);
  }
  frames.Type(build, "adrian");
  frames.Press(build, ImGuiKey_Tab);
  frames.Type(build, "secret");
}

ImVec2 ButtonIn(const char* name, float across) {
  const ImGuiWindow* window = ImGui::FindWindowByName(name);
  if (window == nullptr) {
    return {0.0f, 0.0f};
  }
  return {window->Pos.x + across * window->Size.x,
          window->Pos.y + window->Size.y - 30.0f};
}

constexpr uint64_t kContent = 7;

nanommo::protocol::LoginReply LoggedIn() {
  nanommo::protocol::LoginReply reply;
  reply.set_ok(true);
  reply.set_session("session");
  for (const char* name : {"Ember", "Frost"}) {
    nanommo::protocol::WorldListing& world = *reply.add_worlds();
    world.set_name(name);
    world.set_players(3);
    world.set_content(kContent);
  }
  nanommo::protocol::WorldListing& other = *reply.add_worlds();
  other.set_name("Gale");
  other.set_content(kContent + 1);
  uint32_t id = 11;
  for (const char* world : {"Ember", "Ember", "Umbra"}) {
    nanommo::protocol::CharacterListing& character = *reply.add_characters();
    character.set_id(id);
    character.set_name(std::string("Hero ") + std::to_string(id++));
    character.set_world(world);
    character.set_level(5);
  }
  return reply;
}

nanommo::figures::Figures TwoPresets() {
  nanommo::figures::Figures figures;
  for (const uint32_t color : {0xFFFFFFFFu, 0x808080FFu}) {
    figures.add_skins(color);
    figures.add_hair_colors(color);
  }
  figures.add_hairs()->set_name("Bald");
  figures.add_presets();
  nanommo::figures::Preset& other = *figures.add_presets();
  other.set_skin(1);
  other.set_hair_color(1);
  other.set_shirt(3);
  return figures;
}

class LoginScreens : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(frames_.open());
    frames_.Frame(build_);
    screen_.Show(LoggedIn());
    Wait();
  }

  void Wait() {
    for (int frame = 0; frame < 40; ++frame) {
      frames_.Frame(build_);
    }
  }

  Built Press(ImGuiKey key) { return frames_.Press(build_, key); }
  Built Click(ImVec2 at) { return frames_.Click(build_, at); }

  Frames frames_;
  const nanommo::ItemTable items_ = Kit();
  const nanommo::figures::Figures figures_ = TwoPresets();
  const nanommo::rig::Rig rig_;
  nanommo::LoginScreen screen_{kContent, items_, figures_, rig_};
  const std::function<Built()> build_ = [this] { return screen_.Build(); };
};

using Place = nanommo::LoginView::Place;

constexpr char kLost[] = "The connection to the world was lost.";

}  // namespace

TEST(LoginScreen, DrawsANewCharacterInTheKitItllStartWith) {
  nanommo::protocol::CharacterListing fresh;
  fresh.set_id(7);
  fresh.set_fresh(true);
  const nanommo::Figure figure = nanommo::LoginScreen::FigureOf(fresh, Kit());
  EXPECT_EQ(figure.id, 7u);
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

  EXPECT_FALSE(frames.ClickThrough(build, [] { return !Drawn("##lost"); }));
  const Built asked = frames.ClickThrough(build);
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->username(), "adrian");
}

TEST(LoginScreen, TakesThePasswordAgainAfterAWrongOne) {
  Frames frames;
  ASSERT_TRUE(frames.open());
  const nanommo::ItemTable items = Kit();
  const nanommo::figures::Figures figures;
  const nanommo::rig::Rig rig;
  nanommo::LoginScreen screen(0, items, figures, rig);
  const auto build = [&] { return screen.Build(); };
  FillTheLogin(frames, build);
  const Built asked = frames.ClickThrough(build);
  ASSERT_TRUE(asked.has_value());
  nanommo::protocol::LoginReply reply;
  reply.set_error("Wrong username or password.");
  screen.Show(reply);
  frames.Frame(build);
  frames.Frame(build);
  frames.Type(build, "again");
  const Built again = frames.Press(build, ImGuiKey_Enter);
  ASSERT_TRUE(again.has_value());
  EXPECT_EQ(again->username(), asked->username());
  EXPECT_EQ(again->password(), "again");
}

TEST_F(LoginScreens, GoIntoTheWorldOnTwoPressesOfEnter) {
  EXPECT_EQ(screen_.View().place, Place::kGates);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.View().place, Place::kCamp);
  const Built asked = Press(ImGuiKey_Enter);
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->enter());
  EXPECT_EQ(asked->character(), 11u);
}

TEST_F(LoginScreens, ListAWorldThatsDownAfterTheRestWhenACharacterIsInIt) {
  const nanommo::LoginView view = screen_.View();
  ASSERT_EQ(view.worlds.size(), 4u);
  EXPECT_TRUE(view.worlds[0].open);
  EXPECT_FALSE(view.worlds[2].open);
  EXPECT_EQ(view.worlds[3].name, "Umbra");
  EXPECT_FALSE(view.worlds[3].open);
}

TEST_F(LoginScreens, StayAtTheGatesForAWorldThatCantBeEntered) {
  for (int world = 1; world < 4; ++world) {
    Press(ImGuiKey_RightArrow);
    EXPECT_EQ(screen_.View().world, world);
  }
  Press(ImGuiKey_RightArrow);
  EXPECT_EQ(screen_.View().world, 3);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.View().place, Place::kGates);
  Press(ImGuiKey_LeftArrow);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.View().place, Place::kGates);
  Press(ImGuiKey_LeftArrow);
  Press(ImGuiKey_Enter);
  EXPECT_NE(screen_.View().place, Place::kGates);
}

TEST_F(LoginScreens, TakeTheWorldWhoseGateIsClicked) {
  nanommo::LoginSpots spots;
  for (int i = 0; i < 4; ++i) {
    const float x = 160.0f + 320.0f * static_cast<float>(i);
    spots.worlds.push_back({.top = {x, 250.0f},
                            .foot = {x, 480.0f},
                            .half = 90.0f,
                            .shown = 1.0f});
  }
  screen_.set_scene(spots, 1.0f);
  Click({480.0f, 400.0f});
  EXPECT_EQ(screen_.View().world, 1);
  Click({320.0f, 400.0f});
  EXPECT_EQ(screen_.View().world, 1);
}

TEST_F(LoginScreens, KeepTheWorldPickedAsOthersComeUp) {
  Press(ImGuiKey_RightArrow);
  nanommo::protocol::LoginReply reply = LoggedIn();
  nanommo::protocol::WorldListing& early = *reply.add_worlds();
  early.set_name("Aurora");
  reply.mutable_worlds()->SwapElements(0, reply.worlds_size() - 1);
  reply.mutable_worlds()->SwapElements(1, reply.worlds_size() - 1);
  screen_.Show(reply);
  const nanommo::LoginView view = screen_.View();
  EXPECT_EQ(view.worlds[view.world].name, "Frost");
}

TEST_F(LoginScreens, TakeClicksOnTheButtonsOverTheScene) {
  Click(ButtonIn("##worlds", 0.75f));
  EXPECT_EQ(screen_.View().place, Place::kCamp);
  Wait();
  Click(ButtonIn("##enter", 0.25f));
  EXPECT_EQ(screen_.View().place, Place::kNew);
  EXPECT_TRUE(screen_.View().draft.has_value());
  Wait();
  frames_.Type(build_, "Vesper");
  const Built asked = Click(ButtonIn("##create", 0.75f));
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->create_character());
  EXPECT_EQ(asked->name(), "Vesper");
  EXPECT_EQ(asked->world(), "Ember");
  Click(ButtonIn("##back", 0.5f));
  EXPECT_EQ(screen_.View().place, Place::kCamp);
}

TEST_F(LoginScreens, TurnTheNewCharacterOnADragAndNotTheOthers) {
  Press(ImGuiKey_RightArrow);
  Press(ImGuiKey_Enter);
  Wait();
  EXPECT_FLOAT_EQ(screen_.View().turn, 0.0f);
  frames_.Frame(build_, {300.0f, 400.0f});
  frames_.Frame(build_, {300.0f, 400.0f}, true);
  frames_.Frame(build_, {380.0f, 400.0f}, true);
  frames_.Frame(build_, {380.0f, 400.0f});
  EXPECT_GT(screen_.View().turn, 0.5f);
  Click(ButtonIn("##back", 0.5f));
  EXPECT_EQ(screen_.View().place, Place::kCamp);
  EXPECT_FLOAT_EQ(screen_.View().turn, 0.0f);
}

TEST_F(LoginScreens, GoThroughTheCharactersWithTheArrowKeys) {
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.View().characters.size(), 2u);
  EXPECT_EQ(screen_.View().picked, 11u);
  Press(ImGuiKey_RightArrow);
  EXPECT_EQ(screen_.View().picked, 12u);
  Press(ImGuiKey_RightArrow);
  EXPECT_EQ(screen_.View().picked, 12u);
}

TEST_F(LoginScreens, GoBackAStepAtATimeAsFarAsTheGates) {
  Press(ImGuiKey_Enter);
  Wait();
  Click(ButtonIn("##enter", 0.25f));
  Wait();
  screen_.GoBack();
  EXPECT_EQ(screen_.View().place, Place::kNew);
  Press(ImGuiKey_Escape);
  frames_.Frame(build_);
  screen_.GoBack();
  EXPECT_EQ(screen_.View().place, Place::kCamp);
  screen_.GoBack();
  EXPECT_EQ(screen_.View().place, Place::kGates);
  screen_.GoBack();
  EXPECT_EQ(screen_.View().place, Place::kGates);
}

TEST_F(LoginScreens, DimTheLavaOncePerRefusal) {
  EXPECT_EQ(screen_.View().refused, 0);
  screen_.ShowError("Couldn't reach the server.");
  EXPECT_EQ(screen_.View().refused, 1);
  screen_.ShowError("Couldn't reach the server.");
  EXPECT_EQ(screen_.View().refused, 1);
  screen_.Show(LoggedIn());
  EXPECT_EQ(screen_.View().refused, 1);
  screen_.ShowError("Couldn't reach the server.");
  EXPECT_EQ(screen_.View().refused, 2);
}

TEST_F(LoginScreens, StirTheLavaForWhatThePlayerAsksAlone) {
  Press(ImGuiKey_Enter);
  screen_.set_connecting(true);
  EXPECT_FALSE(screen_.View().asking);
  screen_.set_connecting(false);
  ASSERT_TRUE(Press(ImGuiKey_Enter).has_value());
  screen_.set_connecting(true);
  EXPECT_TRUE(screen_.View().asking);
}

TEST_F(LoginScreens, LeanTheCameraTowardThePointer) {
  frames_.Frame(build_, {640.0f, 360.0f});
  EXPECT_NEAR(screen_.View().pointer.x, 0.0f, 1e-3f);
  frames_.Frame(build_, {1280.0f, 180.0f});
  EXPECT_NEAR(screen_.View().pointer.x, 1.0f, 1e-3f);
  EXPECT_NEAR(screen_.View().pointer.y, -0.5f, 1e-3f);
}

TEST_F(LoginScreens, TakeTheLooksOfThePresetThatIsClicked) {
  Press(ImGuiKey_RightArrow);
  Press(ImGuiKey_Enter);
  Wait();
  std::set<int> skins;
  const ImGuiWindow* window = ImGui::FindWindowByName("##create");
  ASSERT_NE(window, nullptr);
  const ImVec2 corner = window->Pos;
  for (const float x : {40.0f, 100.0f}) {
    for (float y = 40.0f; y < 180.0f; y += 12.0f) {
      Click({corner.x + x, corner.y + y});
      skins.insert(screen_.View().draft->features->skin);
    }
  }
  EXPECT_EQ(skins.size(), 2u);
}

TEST_F(LoginScreens, CreateACharacterAtOnceInAWorldWithoutOne) {
  Press(ImGuiKey_RightArrow);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.View().place, Place::kNew);
}
