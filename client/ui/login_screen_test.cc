#include "client/ui/login_screen.h"

#include <algorithm>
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

  Built Click(const std::function<Built()>& build, const char* id) {
    for (int step = 1; step < 16; ++step) {
      const float across = static_cast<float>(step) / 16.0f;
      const ImGuiWindow* column = ImGui::FindWindowByName("##login");
      const ImGuiID wanted = ImGui::GetIDWithSeed(id, nullptr, column->ID);
      for (float y = 4.0f; y < column->Size.y; y += 8.0f) {
        const ImVec2 at{column->Pos.x + across * column->Size.x,
                        column->Pos.y + y};
        Frame(build, at);
        Frame(build, at);
        if (ImGui::GetHoveredID() == wanted) {
          return Click(build, at);
        }
      }
    }
    ADD_FAILURE() << "nothing to click at " << id;
    return std::nullopt;
  }

 private:
  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
};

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
  using Step = nanommo::LoginScreen::Step;

  void SetUp() override {
    ASSERT_TRUE(frames_.open());
    Wait();
  }

  void Wait() {
    for (int frame = 0; frame < 4; ++frame) {
      frames_.Frame(build_);
    }
  }

  void Show(const nanommo::protocol::LoginReply& reply) {
    screen_.Show(reply);
    Wait();
  }

  // The next request of the screen, which asks at least once in five seconds.
  Built Next() {
    Built asked;
    for (int frame = 0; frame < 400 && !asked; ++frame) {
      asked = frames_.Frame(build_);
    }
    return asked;
  }

  Built Press(ImGuiKey key) { return frames_.Press(build_, key); }
  Built Click(const char* id) { return frames_.Click(build_, id); }
  void Type(const char* text) { frames_.Type(build_, text); }

  void FillTheLogin() {
    Type("adrian");
    Press(ImGuiKey_Tab);
    Type("secret");
  }

  Frames frames_;
  const nanommo::ItemTable items_ = Kit();
  const nanommo::figures::Figures figures_ = TwoPresets();
  const nanommo::rig::Rig rig_;
  nanommo::LoginScreen screen_{kContent, items_, figures_, rig_};
  const std::function<Built()> build_ = [this] { return screen_.Build(); };
};

constexpr char kLost[] = "The connection to the world was lost.";

nanommo::protocol::LoginReply Without(const std::string& world) {
  nanommo::protocol::LoginReply reply = LoggedIn();
  auto& worlds = *reply.mutable_worlds();
  worlds.erase(
      std::ranges::remove(worlds, world, &nanommo::protocol::WorldListing::name)
          .begin(),
      worlds.end());
  return reply;
}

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

TEST_F(LoginScreens, AskNothingUntilTheLostNoticeIsRead) {
  FillTheLogin();
  screen_.ShowLost(kLost);
  Wait();
  EXPECT_FALSE(Press(ImGuiKey_Enter).has_value());
  const Built asked = Click("##submit");
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->username(), "adrian");
  EXPECT_FALSE(asked->new_account());
}

TEST_F(LoginScreens, GoBackInAfterARestartOfTheWorld) {
  Show(LoggedIn());
  ASSERT_EQ(screen_.step(), Step::kCharacters);
  screen_.ShowLost(kLost);
  Built asked = Next();
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->session(), "session");
  EXPECT_FALSE(asked->enter());
  screen_.Show(Without("Ember"));
  asked = Next();
  ASSERT_TRUE(asked.has_value());
  EXPECT_FALSE(asked->enter());
  screen_.Show(LoggedIn());
  asked = Next();
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->enter());
  EXPECT_EQ(asked->character(), 11u);
}

TEST_F(LoginScreens, GoBackInOnceTheServerAnswersAgain) {
  Show(LoggedIn());
  screen_.ShowLost(kLost);
  screen_.ShowError("no answer", nanommo::LoginScreen::About::kServer);
  screen_.Show(LoggedIn());
  const Built asked = Next();
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->enter());
}

TEST_F(LoginScreens, WaitForThePlayerWhoseWorldNeverLeft) {
  Show(LoggedIn());
  screen_.ShowLost(kLost);
  for (int times = 0; times < 3; ++times) {
    const Built asked = Next();
    ASSERT_TRUE(asked.has_value());
    EXPECT_FALSE(asked->enter());
    screen_.Show(LoggedIn());
  }
}

TEST_F(LoginScreens, TellANewVersionFromTheContentOfTheWorlds) {
  Show(LoggedIn());
  EXPECT_FALSE(screen_.outdated());
  screen_.ShowLost(kLost);
  nanommo::protocol::LoginReply other = LoggedIn();
  for (nanommo::protocol::WorldListing& world : *other.mutable_worlds()) {
    world.set_content(kContent + 2);
  }
  Show(other);
  EXPECT_TRUE(screen_.outdated());
  Show(LoggedIn());
  EXPECT_FALSE(screen_.outdated());
}

TEST_F(LoginScreens, TellANewVersionFromTheOneOfTheServers) {
  nanommo::protocol::LoginReply refused;
  refused.set_version("999.0.0");
  refused.set_error("too old");
  Show(refused);
  EXPECT_TRUE(screen_.outdated());
  screen_.GoBack();
  Wait();
  EXPECT_FALSE(screen_.outdated());
  EXPECT_EQ(screen_.step(), Step::kAccount);
}

TEST_F(LoginScreens, GoFromTheUsernameToThePasswordOnEnter) {
  Type("adrian");
  EXPECT_FALSE(Press(ImGuiKey_Enter).has_value());
  Wait();
  Type("secret");
  const Built asked = Press(ImGuiKey_Enter);
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->username(), "adrian");
  EXPECT_EQ(asked->password(), "secret");
}

TEST(LoginScreen, StartsAtThePasswordOfTheLastUsername) {
  Frames frames;
  ASSERT_TRUE(frames.open());
  const nanommo::ItemTable items = Kit();
  const nanommo::figures::Figures figures = TwoPresets();
  const nanommo::rig::Rig rig;
  nanommo::LoginScreen screen(kContent, items, figures, rig);
  screen.Remember({.username = "adrian"});
  const auto build = [&] { return screen.Build(); };
  for (int frame = 0; frame < 4; ++frame) {
    frames.Frame(build);
  }
  frames.Type(build, "secret");
  const Built asked = frames.Press(build, ImGuiKey_Enter);
  ASSERT_TRUE(asked.has_value());
  EXPECT_EQ(asked->username(), "adrian");
  EXPECT_EQ(asked->password(), "secret");
}

TEST_F(LoginScreens, TakeThePasswordAgainAfterAWrongOne) {
  FillTheLogin();
  ASSERT_TRUE(Press(ImGuiKey_Enter).has_value());
  nanommo::protocol::LoginReply reply;
  reply.set_error("Wrong name or password.");
  Show(reply);
  Type("again");
  const Built again = Press(ImGuiKey_Enter);
  ASSERT_TRUE(again.has_value());
  EXPECT_EQ(again->username(), "adrian");
  EXPECT_EQ(again->password(), "again");
}

TEST_F(LoginScreens, MakeAnAccountOverTheSameForm) {
  FillTheLogin();
  Click("##account");
  const Built asked = Click("##submit");
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->new_account());
  EXPECT_EQ(asked->username(), "adrian");
}

TEST_F(LoginScreens, TakeTheAddressOfAnotherServerUnderItsLink) {
  screen_.set_server("", "localhost:7780");
  Click("##server-link");
  Wait();
  Type("play.example.com");
  EXPECT_EQ(screen_.server(), "play.example.com");
  Press(ImGuiKey_Escape);
  Click("##offline");
  EXPECT_TRUE(screen_.TakeOffline());
}

TEST_F(LoginScreens, OpenTheAddressThatCouldntBeReached) {
  screen_.set_server("play.example.co", "localhost:7780");
  screen_.ShowError("Couldn't reach the server.",
                    nanommo::LoginScreen::About::kServer);
  Wait();
  frames_.Click(build_, "##server");
  Wait();
  Press(ImGuiKey_End);
  Type("m");
  EXPECT_EQ(screen_.server(), "play.example.com");
}

TEST_F(LoginScreens, AnswerTheQuestionAboutACertificate) {
  screen_.AskTrust("play.example.com", "AA:BB");
  Wait();
  Click("Trust");
  EXPECT_EQ(screen_.TakeAnswer(), nanommo::LoginScreen::Answer::kTrust);
  screen_.ShowChanged("play.example.com", "2026-12-01", "AA:BB", "CC:DD");
  Wait();
  screen_.GoBack();
  EXPECT_EQ(screen_.TakeAnswer(), nanommo::LoginScreen::Answer::kCancel);
}

TEST_F(LoginScreens, EnterAsTheLastCharacterOnOnePressOfEnter) {
  screen_.Remember({.world = "Ember", .character = 12});
  Show(LoggedIn());
  EXPECT_EQ(screen_.step(), Step::kCharacters);
  const Built asked = Press(ImGuiKey_Enter);
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->enter());
  EXPECT_EQ(asked->character(), 12u);
  EXPECT_EQ(screen_.world()->name(), "Ember");
  EXPECT_EQ(screen_.character_name(), "Hero 12");
}

TEST_F(LoginScreens, PickTheFirstCharacterOnceTheLastIsGone) {
  screen_.Remember({.world = "Ember", .character = 99});
  Show(LoggedIn());
  EXPECT_EQ(screen_.View().picked, 11u);
}

TEST_F(LoginScreens, SkipTheWorldsWhenTheCharactersAreInOne) {
  Show(LoggedIn());
  EXPECT_EQ(screen_.step(), Step::kCharacters);
  EXPECT_EQ(screen_.world()->name(), "Ember");
}

TEST_F(LoginScreens, ListTheWorldsWhenTheCharactersAreInTwo) {
  nanommo::protocol::LoginReply reply = LoggedIn();
  reply.mutable_characters(2)->set_world("Frost");
  Show(reply);
  EXPECT_EQ(screen_.step(), Step::kWorlds);
  Press(ImGuiKey_DownArrow);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.world()->name(), "Frost");
  EXPECT_EQ(screen_.View().picked, 13u);
}

TEST_F(LoginScreens, CreateAtOnceForAnAccountWithoutCharacters) {
  nanommo::protocol::LoginReply reply = LoggedIn();
  reply.clear_characters();
  reply.mutable_worlds(1)->set_players(20);
  Show(reply);
  EXPECT_EQ(screen_.step(), Step::kCreate);
  EXPECT_EQ(screen_.world()->name(), "Frost");
  EXPECT_TRUE(screen_.View().draft.has_value());
}

TEST_F(LoginScreens, StayAtTheWorldsForOneThatCantBeEntered) {
  Show(LoggedIn());
  Click("##worlds");
  Wait();
  for (const char* world : {"##world-Gale", "##world-Umbra"}) {
    Click(world);
    EXPECT_EQ(screen_.step(), Step::kWorlds) << world;
  }
  Click("##world-Frost");
  EXPECT_EQ(screen_.step(), Step::kCreate);
  EXPECT_EQ(screen_.world()->name(), "Frost");
}

TEST_F(LoginScreens, KeepTheWorldPickedAsOthersComeUp) {
  Show(LoggedIn());
  Click("##worlds");
  Wait();
  Press(ImGuiKey_DownArrow);
  nanommo::protocol::LoginReply reply = LoggedIn();
  reply.add_worlds()->set_name("Aurora");
  reply.mutable_worlds()->SwapElements(0, reply.worlds_size() - 1);
  reply.mutable_worlds()->SwapElements(1, reply.worlds_size() - 1);
  Show(reply);
  Press(ImGuiKey_Enter);
  EXPECT_EQ(screen_.world()->name(), "Frost");
}

TEST_F(LoginScreens, GoOnOnceTheFirstWorldIsUp) {
  nanommo::protocol::LoginReply reply = LoggedIn();
  reply.clear_worlds();
  Show(reply);
  EXPECT_EQ(screen_.step(), Step::kWorlds);
  Show(LoggedIn());
  EXPECT_EQ(screen_.step(), Step::kCharacters);
}

TEST_F(LoginScreens, PickAndTurnTheCharactersInTheScene) {
  Show(LoggedIn());
  EXPECT_EQ(screen_.View().picked, 11u);
  screen_.set_scene({{.top = {800.0f, 250.0f},
                      .foot = {800.0f, 600.0f},
                      .half = 70.0f,
                      .shown = 1.0f},
                     {.top = {1000.0f, 300.0f},
                      .foot = {1000.0f, 560.0f},
                      .half = 50.0f,
                      .shown = 1.0f}},
                    1.0f);
  frames_.Click(build_, ImVec2{1000.0f, 400.0f});
  EXPECT_EQ(screen_.View().picked, 12u);
  EXPECT_FLOAT_EQ(screen_.View().turn, 0.0f);
  frames_.Frame(build_, {1000.0f, 400.0f});
  frames_.Frame(build_, {1000.0f, 400.0f}, true);
  frames_.Frame(build_, {1080.0f, 400.0f}, true);
  frames_.Frame(build_, {1080.0f, 400.0f});
  EXPECT_GT(screen_.View().turn, 0.5f);
  EXPECT_EQ(screen_.View().picked, 12u);
}

TEST_F(LoginScreens, GoThroughTheCharactersWithTheArrowKeys) {
  Show(LoggedIn());
  EXPECT_EQ(screen_.View().characters.size(), 2u);
  EXPECT_EQ(screen_.View().picked, 11u);
  Press(ImGuiKey_DownArrow);
  EXPECT_EQ(screen_.View().picked, 12u);
  Press(ImGuiKey_DownArrow);
  EXPECT_EQ(screen_.View().picked, 12u);
  Click("##character-11");
  EXPECT_EQ(screen_.View().picked, 11u);
}

TEST_F(LoginScreens, CreateACharacterAndPickIt) {
  Show(LoggedIn());
  Click("##new");
  EXPECT_EQ(screen_.step(), Step::kCreate);
  Wait();
  EXPECT_FALSE(Click("##create").has_value());
  Wait();
  Type("Tamsel");
  const Built asked = Click("##create");
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->create_character());
  EXPECT_EQ(asked->name(), "Tamsel");
  EXPECT_EQ(asked->world(), "Ember");
  nanommo::protocol::LoginReply reply = LoggedIn();
  nanommo::protocol::CharacterListing& made = *reply.add_characters();
  made.set_id(20);
  made.set_name("Tamsel");
  made.set_world("Ember");
  Show(reply);
  EXPECT_EQ(screen_.step(), Step::kCharacters);
  EXPECT_EQ(screen_.View().picked, 20u);
}

TEST_F(LoginScreens, CreateNoneInAWorldWithFourOfThem) {
  nanommo::protocol::LoginReply reply = LoggedIn();
  for (const uint32_t id : {21u, 22u}) {
    nanommo::protocol::CharacterListing& more = *reply.add_characters();
    more.set_id(id);
    more.set_world("Ember");
  }
  Show(reply);
  Click("##new");
  EXPECT_EQ(screen_.step(), Step::kCharacters);
}

TEST_F(LoginScreens, DeleteACharacterOnTheSecondAnswer) {
  Show(LoggedIn());
  EXPECT_FALSE(Click("##delete").has_value());
  EXPECT_FALSE(Click("Keep").has_value());
  EXPECT_FALSE(Click("##delete").has_value());
  const Built asked = Click("Delete");
  ASSERT_TRUE(asked.has_value());
  EXPECT_TRUE(asked->delete_character());
  EXPECT_EQ(asked->character(), 11u);
}

TEST_F(LoginScreens, GoBackAStepAtATime) {
  Show(LoggedIn());
  Click("##new");
  Wait();
  screen_.GoBack();
  EXPECT_EQ(screen_.step(), Step::kCreate);
  Press(ImGuiKey_Escape);
  frames_.Frame(build_);
  screen_.GoBack();
  EXPECT_EQ(screen_.step(), Step::kCharacters);
  Click("##worlds");
  screen_.GoBack();
  EXPECT_EQ(screen_.step(), Step::kCharacters);
  screen_.GoBack();
  EXPECT_EQ(screen_.step(), Step::kAccount);
}

TEST_F(LoginScreens, LogOutOnceTheSessionIsOver) {
  Show(LoggedIn());
  nanommo::protocol::LoginReply reply;
  reply.set_error("You've been away a while. Log in again.");
  Show(reply);
  EXPECT_EQ(screen_.step(), Step::kAccount);
  EXPECT_TRUE(screen_.View().characters.empty());
}

TEST_F(LoginScreens, TakeTheLooksOfThePresetThatIsClicked) {
  Show(LoggedIn());
  Click("##new");
  Wait();
  const ImGuiWindow* column = ImGui::FindWindowByName("##login");
  ASSERT_NE(column, nullptr);
  std::set<int> skins;
  for (const float x : {56.0f, 124.0f}) {
    for (float y = 40.0f; y < 200.0f; y += 12.0f) {
      frames_.Click(build_, ImVec2{column->Pos.x + x, column->Pos.y + y});
      skins.insert(screen_.View().draft->features->skin);
    }
  }
  EXPECT_EQ(skins.size(), 2u);
}
