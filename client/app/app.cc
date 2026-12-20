#include "client/app/app.h"

#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/substitute.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/net/local_connection.h"
#include "client/net/servers.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/platform/text_field.h"
#include "client/scenery/atmosphere.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {
namespace {

Settings LoadedSettings(const std::string& path) {
  absl::StatusOr<Settings> loaded = LoadSettings(path);
  if (!loaded.ok()) {
    std::cerr << "nanommo client: " << loaded.status() << "\n";
    return Settings();
  }
  return *std::move(loaded);
}

}  // namespace

App::App(const Args& args, Content content, uint64_t content_hash,
         Window& window)
    : args_(args),
      window_(window),
      content_(std::move(content)),
      frames_file_(std::getenv("NANOMMO_FPS_FILE")),
      settings_path_(SettingsPath()),
      settings_(LoadedSettings(settings_path_)),
      saved_(settings_),
      sounds_(content_),
      windows_(content_),
      hotbar_(content_.skills),
      login_screen_(content_hash, content_.items, content_.figures,
                    content_.rig),
      renderer_(content_),
      animator_(content_),
      telegraphs_(content_.monsters),
      session_(args_, login_screen_, loading_) {
  if (args_.watch) {
    hot_reload_.emplace(*args_.watch);
  }
  hotbar_.Arrange(settings_.ui.hotbar);
  if (const std::optional<ServerRow> row =
          FirstServerRow(args_.host, settings_.servers.last)) {
    login_screen_.set_server(row->address, row->hint);
  }
}

void App::Frame() {
  now_ = Now();
  if (const Link* connection = session_.connection()) {
    now_.board =
        Lands()[land_].battle && connection->world().battle().left() > 0;
  }
  const float height = static_cast<float>(GetScreenHeight());
  now_.layout =
      LayOut({static_cast<float>(GetScreenWidth()), height}, ScreenSafeArea(),
             TouchScreen(),
             InterfaceScale(height, settings_.ui.scale, PixelsPerPoint()),
             now_.board, Lands()[land_].minimap);
  ReadTouch(now_.layout.controls);
  ReadWheel();
  ReadTextFields();
  now_.escape = EscapePressed();
  session_.RunQueued();
  FollowLanguage();
  WriteFrameRate();
  if (hot_reload_) {
    // Held by reference, which Reload() leaves where it is.
    HotReload& hot = *hot_reload_;
    if (std::optional<Reloaded> reloaded = hot.Poll(GetFrameTime())) {
      Reload(*std::move(reloaded));
    }
    if (hot.ShadersSaved(GetFrameTime())) {
      renderer_.Reshade(content_);
      post_.Reshade();
    }
  }
  // Connecting holds up the frame, so it waits for the loading screen to be
  // on the screen first.
  if (session_.entering() && loading_.covered()) {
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
    UpdateWorld(connection, terrain);
    Click(connection, terrain);
    // Escape closes what's on top, then lets go of the monster picked, and
    // then opens the menu.
    if (now_.escape && !Typing() && !windows_.CloseTop()) {
      if (target_ != 0 || target_player_ != 0) {
        LetGo();
      } else {
        windows_.menu.Toggle();
      }
    }
    Show(connection, terrain);
    windows_.Keys();
    if (!Typing() && IsKeyPressed(KEY_Z)) {
      photo_ = !photo_;
    }
    windows_.Render(renderer_);
    player_frame_.Render(renderer_);
  } else if (!session_.entering()) {
    // The character picked on the login screen, drawn before the frame.
    login_screen_.Render(renderer_);
  }

  // Before the frame is drawn, so that the frame we're back in is the dark
  // one, which hides our jump to the middle.
  death_screen_.Update(GetFrameTime(), now_.dead);
  Draw();
  loading_.Update(GetFrameTime());
  sounds_.Play(GetFrameTime(), now_.in_world, loading_.covering(), land_,
               settings_.sound);
}

void App::Draw() {
  // The world goes into a frame of its own, which the screen gets from there.
  if (now_.in_world) {
    renderer_.set_shadows(settings_.graphics.shadows);
    renderer_.set_soft_light(settings_.graphics.soft_light);
    renderer_.set_clear(loading_.clear());
    post_.Begin(settings_.graphics);
    post_.set_sun(renderer_.camera(), renderer_.atmosphere());
    post_.set_jolt(renderer_.jolt() * settings_.graphics.heavy_blows);
    renderer_.set_heat(post_.heat());
    renderer_.Draw();
    post_.End();
  }
  BeginDrawing();
  if (now_.in_world) {
    post_.Draw();
  } else {
    renderer_.Clear();
  }
  gui_.Begin(settings_.ui.scale);
  // The windows of the world fade when left alone, and the login screens'
  // stay as they are.
  SetFaded(now_.in_world ? kFaded : 1.0f);
  if (now_.in_world && terrain_) {
    Link& connection = *session_.connection();
    DrawHud(connection, *terrain_);
    bool reset_hotbar = false;
    switch (windows_.Build(connection, sent_, renderer_.figures(), content_,
                           now_.layout, now_.pick_up, settings_,
                           &reset_hotbar)) {
      case Menu::Choice::kLogOut:
        session_.LogOut();
        break;
      case Menu::Choice::kQuit:
        window_.Close();
        break;
      case Menu::Choice::kNothing:
        break;
    }
    if (reset_hotbar) {
      hotbar_ = Hotbar(content_.skills);
    }
  } else if (session_.connection() == nullptr && !session_.entering() &&
             !session_.offline()) {
    session_.LogIn(settings_.servers);
  }
  if (session_.offline() && session_.connection() == nullptr &&
      !session_.entering()) {
    session_.StartOffline();
  }
  // Back on the login screen, there's nothing to cover.
  if (session_.connection() == nullptr && !session_.entering()) {
    loading_ = Loading();
  }
  DrawLoading();
  UpdateCursor(now_.pointing);
  KeepSettings();
  // The bar a text field types through goes over the HUD.
  DrawTyping();
  // Held upright, a phone gets a card asking for it on its side.
  if (now_.layout.portrait) {
    DrawSideways(static_cast<float>(GetTime()));
  }
  gui_.End(!photo_);
  EndDrawing();
}

void App::DrawLoading() {
  // While our world hasn't come, we're entering it, and once it has, the
  // screen says which land it's in, in that land's sky.
  const Link* connection = session_.connection();
  if (connection != nullptr && connection->world().you() != 0) {
    const uint32_t shown = connection->world().land();
    const int arriving = shown < Lands().size() ? static_cast<int>(shown) : 0;
    DrawLoadingScreen(
        loading_.cover(), LookOf(arriving).atmosphere.sky,
        absl::Substitute(Tr("The $0"), LandName(Lands()[arriving].name)),
        session_.world_name());
  } else {
    DrawLoadingScreen(loading_.cover(), LookOf(land_).atmosphere.sky,
                      session_.world_name(), Tr("Entering the world"));
  }
}

void App::Reload(Reloaded reloaded) {
  if (auto* local = dynamic_cast<LocalConnection*>(session_.connection())) {
    local->Reload(reloaded.content, reloaded.saved);
  }
  if (!reloaded.content.ok()) {
    return;
  }
  content_ = *std::move(reloaded.content);
  animator_ = Animator(content_);
  telegraphs_ = Telegraphs(content_.monsters);
  hotbar_ = Hotbar(content_.skills);
  hotbar_.Arrange(settings_.ui.hotbar);
  renderer_.Reload(content_);
  windows_.item_previews.Reload(content_.items);
  sounds_.Reload(content_);
  if (std::ranges::find(reloaded.saved, "world.txtpb") !=
      reloaded.saved.end()) {
    terrain_.reset();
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
  frames_clock_ += GetFrameTime();
  if (frames_clock_ >= 1.0f) {
    frames_clock_ = 0;
    std::ofstream(frames_file_) << GetFPS() << '\n';
  }
}

void App::KeepSettings() {
  // Once a slider lets go, so that a drag across one writes once.
  if (settings_ == saved_ || ImGui::IsAnyItemActive()) {
    return;
  }
  if (const absl::Status written =
          nanommo::SaveSettings(settings_path_, settings_);
      !written.ok()) {
    std::cerr << "nanommo client: " << written << "\n";
  }
  saved_ = settings_;
}

}  // namespace nanommo
