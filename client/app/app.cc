#include "client/app/app.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <imgui.h>
#include <raylib.h>
#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/cinematics/prologue.h"
#include "client/i18n/translations.h"
#include "client/net/local_connection.h"
#include "client/net/servers.h"
#include "client/net/viewer.h"
#include "client/platform/device.h"
#include "client/platform/full_screen.h"
#include "client/platform/input.h"
#include "client/platform/key_table.h"
#include "client/platform/machine.h"
#include "client/platform/system_preferences.h"
#include "client/platform/text_field.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/graphics_rows.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/palette.h"
#include "client/ui/looks/shaded.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {
namespace {

Settings LoadedSettings(const std::string& path) {
  RestoreFile(path);
  absl::StatusOr<Settings> loaded = LoadSettings(path);
  if (!loaded.ok()) {
    std::cerr << "nanommo client: " << loaded.status() << "\n";
    return Settings();
  }
  return *std::move(loaded);
}

bool InParty(const Link* link) {
  return link != nullptr && link->party().members_size() > 1;
}

}  // namespace

App::App(const Args& args, Content content, uint64_t content_hash,
         Window& window)
    : args_(args),
      window_(window),
      content_(std::move(content)),
      frames_file_(std::getenv("NANOMMO_FPS_FILE")),
      numbers_file_(std::getenv("NANOMMO_NUMBERS_FILE")),
      settings_path_(SettingsPath()),
      settings_(LoadedSettings(settings_path_)),
      saved_(settings_),
      sounds_(content_),
      windows_(content_),
      haunts_(content_),
      hotbar_(content_.skills, content_.emotes, content_.resources),
      login_screen_(content_hash, content_.items, content_.figures,
                    content_.rig),
      renderer_(content_),
      animator_(content_),
      telegraphs_(content_.monsters),
      session_(args_, login_screen_, loading_) {
  if (args_.watch) {
    hot_reload_.emplace(*args_.watch);
  }
  // The compiler gets them ahead of the first frame with a HUD.
  looks::Shaders();
  PickGraphics();
  login_screen_.set_graphics(&settings_.graphics);
  if (crashed_) {
    login_screen_.ShowCrashed();
  }
  if (settings_.ui.hotbar.empty()) {
    settings_.ui.hotbar =
        hotbar_.FromNine(std::exchange(settings_.ui.hotbar_of_nine, {}));
  }
  hotbar_.Arrange(settings_.ui.hotbar);
  const ServerRow row = FirstServerRow(args_.host, settings_.servers.last);
  login_screen_.set_server(row.address, row.hint);
  login_screen_.Remember(settings_.servers);
  if (PrologueDue(args_, settings_, crashed_)) {
    prologue_ = Prologue::kDue;
    loading_.CoverAtOnce();
  } else if (session_.offline()) {
    session_.StartOffline();
    loading_.CoverAtOnce();
  }
}

void App::PickGraphics() {
  using By = GraphicsSettings::By;
  const Machine machine = ThisMachine();
  GraphicsSettings& graphics = settings_.graphics;
  graphics = AtDensityOf(machine, graphics);
  if (graphics.by == By::kNobody) {
    const GraphicsSettings before = graphics;
    graphics = GraphicsFor(machine);
    graphics.heavy_blows = before.heavy_blows;
    graphics.full_screen = before.full_screen;
  }
  // A browser wants a click before it.
  graphics.full_screen = graphics.full_screen && !OnThePage();
  if (crashed_ && graphics.by == By::kClient) {
    if (graphics.quality != Quality::kLow) {
      graphics.quality = Quality::kLow;
    } else {
      graphics = Lower(graphics).value_or(graphics);
    }
  }
  std::cout << "nanommo client: graphics " << Summary(graphics) << '\n';
}

void App::EaseGraphics() {
  GraphicsSettings& graphics = settings_.graphics;
  if (graphics.by == GraphicsSettings::By::kPlayer || !IsWindowFocused() ||
      loading_.covering()) {
    slow_frames_.Restart();
    return;
  }
  if (!slow_frames_.Take(window_.step(), graphics.frame_rate)) {
    return;
  }
  if (const std::optional<GraphicsSettings> lower = Lower(graphics)) {
    graphics = *lower;
    announcements_.Announce(Tr("Graphics turned down"), Summary(graphics),
                            Announcements::Tone::kReached);
  }
}

void App::FollowFullScreen() {
  if (!CanFillScreen()) {
    return;
  }
  bool& wanted = settings_.graphics.full_screen;
  // Browsers have a full screen on this key as well.
  if (!OnThePage() && IsKeyPressed(KEY_F11)) {
    wanted = !wanted;
  }
  if (const std::optional<bool> fill =
          full_screen_.Follow(wanted, FillsScreen(), GetTime())) {
    FillScreen(*fill);
  }
}

void App::FollowSystem() {
  // The settings of the system are another window, or another tab.
  const bool focused = IsWindowFocused();
  if (focused && !focused_) {
    system_ = ReadSystemPreferences();
  }
  focused_ = focused;
  looks::SetMoreContrast(
      settings_.access.more_contrast.value_or(system_.more_contrast));
  looks::SetColors(settings_.access.colors);
}

bool App::LessMotion() const {
  return settings_.access.less_motion.value_or(system_.less_motion);
}

Board App::ShownBoard() const {
  const Link* connection = session_.connection();
  if (connection == nullptr) {
    return Board::kNone;
  }
  if (Lands()[land_].battle && connection->world().battle().left() > 0) {
    return Board::kBattle;
  }
  if (TouchScreen()) {
    return Board::kNone;
  }
  if (connection->world().dungeon().left() > 0) {
    return Board::kDungeon;
  }
  return connection->guild().war().left() > 0 ? Board::kGuildWar : Board::kNone;
}

void App::Frame() {
  now_ = Now();
  window_.set_rate(settings_.graphics.frame_rate);
  FollowFullScreen();
  FollowSystem();
  now_.board = ShownBoard();
  const float height = static_cast<float>(GetScreenHeight());
  now_.layout =
      LayOut({static_cast<float>(GetScreenWidth()), height}, ScreenSafeArea(),
             TouchScreen(),
             InterfaceScale(height, settings_.ui.scale, PixelsPerPoint()),
             {.board = now_.board,
              .minimap = Lands()[land_].minimap,
              .compass = settings_.ui.compass,
              .party = InParty(session_.connection())},
             PixelsPerPoint());
  UseKeys(settings_.controls.keys);
  input_.Read(now_.layout.controls, settings_.controls);
  const double began = GetTime();
  ReadTextFields(input_);
  now_.escape = input_.EscapePressed();
  session_.RunQueued();
  FollowLanguage();
  WriteFrameRate();
  if (hot_reload_) {
    HotReload& hot = *hot_reload_;
    if (std::optional<Reloaded> reloaded = hot.Poll(GetFrameTime())) {
      Reload(*std::move(reloaded));
    }
    if (hot.ShadersSaved(GetFrameTime())) {
      renderer_.Reshade(content_);
      post_.Reshade();
    }
  }
  if (!LoggingIn()) {
    login_scene_.reset();
    login_shown_ = 0.0f;
    login_drawn_ = false;
  }
  // Enter() blocks on the network, so it waits for an opaque loading screen.
  if (session_.entering() && loading_.covered()) {
    renderer_.DrawAhead();
    session_.Enter(content_);
    Restart();
  }
  if (session_.Poll()) {
    sent_.Clear();
  }
  if (Link* connection = session_.connection()) {
    SendKeys(*connection);
    Arrive(*connection);
  }

  if (now_.in_world && terrain_) {
    Link& connection = *session_.connection();
    const Terrain& terrain = *terrain_;
    step_ = window_.step();
    if (auto* viewer = dynamic_cast<Viewer*>(&connection)) {
      step_ = viewer->Advance(step_);
    }
    step_ = slow_time_.Advance(step_);
    DirectCinematic(connection);
    UpdateWorld(connection, terrain);
    // The HUD with the death screen isn't drawn under the menu.
    windows_.game_menu.set_shut(now_.dead);
    if (!args_.view) {
      Click(connection, terrain);
      PickNext(connection);
      EaseGraphics();
    }
    // Escape closes a window or nerd_, clears the target or opens the menu.
    if (now_.escape && !args_.view && !Writing() && !windows_.CloseTop()) {
      if (nerd_.open()) {
        nerd_.Close();
      } else if (target_ != 0 || target_player_ != 0) {
        LetGo();
      } else {
        windows_.game_menu.Open();
      }
    }
    Show(connection, terrain);
    if (!args_.view && !cinema_.playing()) {
      windows_.Keys();
    }
    if (!input_.Typing() && KeyPressed(Action::kPhoto)) {
      photo_ = !photo_;
    }
    if (!Writing() && KeyPressed(Action::kNumbers)) {
      nerd_.Toggle(DrawingOf(settings_.graphics));
    }
    if (!cinema_.showing()) {
      glass_.Update(window_.step(), nerd_.look(), {now_.here.x, now_.here.z},
                    renderer_.wires());
      renderer_.set_lit_pane(glass_.terminal(), glass_.lit());
    }
    Renderer::Parts parts = nerd_.parts();
    parts.grass = parts.grass && (!args_.view || viewer_window_.grass());
    renderer_.set_parts(parts);
    if (!input_.Typing() && !cinema_.playing() && KeyPressed(Action::kMount)) {
      protocol::Input ride = sent_;
      ride.set_ride(true);
      connection.Send(ride);
    }
    windows_.Render(renderer_, content_);
  } else {
    nerd_.Close();
    renderer_.set_parts({});
    const bool opens = PlayPrologue();
    if (prologue_ == Prologue::kOver) {
      cinema_.Stop();
      glass_ = {};
      renderer_.wires().Reset();
    }
    if (LoggingIn() && !opens) {
      MoveLogin();
    }
  }

  // Before Draw(), since a respawn is hidden by a dark frame.
  death_screen_.Update(window_.step(), now_.dead, now_.dead && HasPotion());
  frame_.logic = static_cast<float>(GetTime() - began);
  Draw();
  loading_.Update(window_.step());
  sounds_.Accompany(cinema_.playing() ? &cinema_.reel().cinematic() : nullptr);
  const Link* connection = session_.connection();
  const bool war =
      connection != nullptr && connection->guild().war().left() > 0;
  sounds_.Play(window_.step(), now_.in_world, loading_.covering(),
               {.land = land_, .war = war, .lobby = lobby_.has_value()},
               settings_.sound);
}

bool App::LoggingIn() const {
  return session_.connection() == nullptr &&
         (session_.entering() ? !loading_.covered() : !session_.offline());
}

void App::MoveLogin() {
  if (now_.escape) {
    login_screen_.GoBack();
  }
  // Seconds. Fade-in time of the scene, and the longest step per frame.
  constexpr float kShown = 1.2f;
  constexpr float kLongest = 0.05f;
  // Building the terrain blocks, so the login UI is drawn once first.
  if (!login_scene_ && login_drawn_ && !session_.entering() &&
      ShowsLoginScene()) {
    login_scene_ =
        std::make_unique<LoginScene>(renderer_, content_, SettleLogin());
  }
  login_drawn_ = true;
  if (!login_scene_ || !terrain_) {
    login_screen_.set_scene({}, 0.0f);
    return;
  }
  const float seconds = std::min(window_.step(), kLongest);
  login_shown_ = std::min(login_shown_ + seconds / kShown, 1.0f);
  login_scene_->Update(login_screen_.View(), seconds,
                       static_cast<float>(GetScreenWidth()),
                       static_cast<float>(GetScreenHeight()));
  login_screen_.set_scene(login_scene_->spots(), login_shown_);
  sounds_.HearLogin(renderer_, *terrain_, land_, login_scene_->here());
}

const Terrain& App::SettleLogin() {
  // The land that the player left will do with another seed too.
  return Settle(terrain_ && land_ == LoginScene::kLand
                    ? terrain_->seed()
                    : LoginScene::kSeed + Lands()[LoginScene::kLand].seed,
                LoginScene::kLand, false);
}

bool App::ShowsLoginScene() const {
  const LoginScreen::Step step = login_screen_.step();
  const bool characters = step == LoginScreen::Step::kCharacters ||
                          step == LoginScreen::Step::kCreate;
  return characters || (!crashed_ && !login_screen_.graphics_open() &&
                        settings_.graphics.quality != Quality::kLow);
}

void App::Draw() {
  const double began = GetTime();
  ResetTally();
  const bool scene = (now_.in_world && !windows_.game_menu.covers()) ||
                     login_scene_ || cinema_.showing();
  const GraphicsSettings& graphics = settings_.graphics;
  const Drawing drawing = nerd_.Applied(DrawingOf(graphics));
  renderer_.set_shadows(drawing.shadows);
  renderer_.set_soft_light(drawing.soft_light);
  renderer_.set_reflections(drawing.reflections);
  renderer_.set_grass(drawing.grass);
  renderer_.set_leaves(drawing.leaves);
  renderer_.set_sight(drawing.sight);
  const ScreenMotion motion = MotionOf(graphics, LessMotion());
  renderer_.set_motion(motion);
  if (scene) {
    renderer_.set_clear(login_scene_ ? 1.0f : loading_.clear());
    post_.Begin(drawing);
    post_.set_sun(renderer_.camera(), renderer_.atmosphere());
    post_.set_aloft(renderer_.Aloft());
    post_.set_wires(renderer_.wires());
    post_.set_jolt(renderer_.jolt() * motion.blows);
    const std::optional<Fx::Impact> flash = renderer_.flash();
    post_.set_flash(flash ? flash->light : WHITE, flash ? flash->dark : BLACK,
                    flash ? motion.blows : 0.0f);
    renderer_.set_heat(post_.heat());
    renderer_.Draw();
    post_.End();
  }
  const double drawn = GetTime();
  frame_.world = static_cast<float>(drawn - began);
  BeginDrawing();
  // The last frame of the old land stays up while the cover fades in.
  if (scene ||
      (terrain_ && loading_.covering() && prologue_ != Prologue::kDue)) {
    post_.Draw();
  } else {
    renderer_.Clear();
  }
  gui_.Begin(input_.fingers(), settings_.ui.scale);
  SetFaded(now_.in_world ? kFaded : 1.0f);
  if (auto* viewer = dynamic_cast<Viewer*>(session_.connection());
      viewer != nullptr && now_.in_world) {
    CinemaScreen::DrawUnder(cinema_.reel());
    viewer_window_.Build(*viewer);
    CountFrame(*viewer);
    nerd_.Build(content_.combat);
  } else if (now_.in_world && terrain_ && cinema_.playing()) {
    DrawCinematic();
  } else if (now_.in_world && terrain_) {
    Link& connection = *session_.connection();
    DrawHud(connection, *terrain_);
    bool reset_hotbar = false;
    const Menu::Choice choice = windows_.Build(
        connection, sent_,
        {.figures = renderer_.figures(),
         .camera = camera_.left_to_turn() != 0.0f && talk_turn_
                       ? talk_turn_->settled.camera()
                       : renderer_.camera(),
         .answers = now_.answers,
         .touch = now_.layout.touch,
         .tracker = now_.layout.touch
                        ? std::nullopt
                        : std::optional<float>(now_.layout.minimap.min.x)},
        content_, now_.layout, now_.item_action, settings_, &reset_hotbar,
        hotbar_, input_);
    input_.GiveKeysToMenu(windows_.game_menu.open());
    switch (choice) {
      case Menu::Choice::kLogOut:
        session_.LogOut();
        windows_.game_menu.Close();
        break;
      case Menu::Choice::kQuit:
        window_.Close();
        break;
      case Menu::Choice::kNothing:
        break;
    }
    if (reset_hotbar) {
      hotbar_ = Hotbar(content_.skills, content_.emotes, content_.resources);
    }
    if (windows_.chat.TakeNamed()) {
      sounds_.Mention();
    }
    if (windows_.merchant.TakeBought()) {
      sounds_.PickUp();
    }
    nerd_.Build(content_.combat);
    DrawCinematic();
  } else if (LoggingIn()) {
    if (!ShowsPrologue()) {
      session_.LogIn(settings_.servers);
    }
    DrawCinematic();
  }
  if (session_.offline() && session_.connection() == nullptr &&
      !session_.entering()) {
    session_.StartOffline();
  }
  if (session_.connection() == nullptr && !session_.entering() &&
      prologue_ == Prologue::kOver) {
    loading_ = Loading();
  }
  DrawLoading();
  cursor_.Update(now_.pointing);
  KeepSettings();
  DrawTyping();
  if (now_.layout.portrait) {
    DrawSideways(static_cast<float>(GetTime()));
  }
  ReadAloud();
  frame_.drawn = DrawnSoFar();
  gui_.End(!photo_);
  frame_.interface = static_cast<float>(GetTime() - drawn);
  window_.EndFrame();
}

void App::DrawLoading() {
  loading_tips_.Follow(loading_.covering(), TouchScreen());
  DrawLoadingScreen(loading_.cover(), loading_tips_.Words());
}

void App::Reload(Reloaded reloaded) {
  if (auto* local = dynamic_cast<LocalConnection*>(session_.connection())) {
    local->Reload(reloaded.content, reloaded.saved);
  } else if (auto* viewer = dynamic_cast<Viewer*>(session_.connection())) {
    viewer->Reload(reloaded.content, reloaded.saved);
  }
  if (!reloaded.content.ok()) {
    return;
  }
  cinema_.Stop();
  content_ = *std::move(reloaded.content);
  animator_ = Animator(content_);
  telegraphs_ = Telegraphs(content_.monsters);
  hotbar_ = Hotbar(content_.skills, content_.emotes, content_.resources);
  hotbar_.Arrange(settings_.ui.hotbar);
  login_scene_.reset();
  renderer_.Reload(content_);
  windows_.item_previews.Reload(content_.items);
  sounds_.Reload(content_);
  if (std::ranges::contains(reloaded.saved, "world.txtpb") ||
      std::ranges::contains(reloaded.saved, "resources.txtpb")) {
    terrain_ = nullptr;
    ground_.reset();
    arrived_ = false;
  }
}

void App::FollowLanguage() {
  if (settings_.ui.language == language_) {
    return;
  }
  if (const absl::Status used =
          UseLanguage(settings_.ui.language, LanguageFolder());
      !used.ok()) {
    std::cerr << "nanommo client: " << used << "\n";
  }
  language_ = settings_.ui.language;
}

void App::WriteFrameRate() {
  if (frames_file_ == nullptr) {
    return;
  }
  // GetFPS() averages the last 30 calls, which would span 30 s here.
  frames_clock_ += GetFrameTime();
  ++frames_;
  if (frames_clock_ >= 1.0f) {
    std::ofstream(frames_file_)
        << std::lround(static_cast<float>(frames_) / frames_clock_) << '\n';
    frames_clock_ = 0.0f;
    frames_ = 0;
  }
}

void App::KeepSettings() {
  // Skip while a widget is active, to write once per slider drag.
  if (settings_ == saved_ || ImGui::IsAnyItemActive()) {
    return;
  }
  if (const absl::Status written =
          nanommo::SaveSettings(settings_path_, settings_);
      !written.ok()) {
    std::cerr << "nanommo client: " << written << "\n";
  } else {
    KeepFile(settings_path_);
  }
  saved_ = settings_;
}

}  // namespace nanommo
