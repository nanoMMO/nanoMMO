#ifndef NANOMMO_CLIENT_APP_APP_H_
#define NANOMMO_CLIENT_APP_APP_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/app/hot_reload.h"
#include "client/app/session.h"
#include "client/app/sounds.h"
#include "client/app/windows.h"
#include "client/figures/animator.h"
#include "client/figures/bubbles.h"
#include "client/figures/combat_text.h"
#include "client/figures/footing.h"
#include "client/figures/telegraphs.h"
#include "client/net/interpolation.h"
#include "client/net/link.h"
#include "client/net/prediction.h"
#include "client/net/round_trip.h"
#include "client/platform/args.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/cursor.h"
#include "client/render/loading.h"
#include "client/render/login_scene.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/scenery/lobby.h"
#include "client/scenery/standards.h"
#include "client/ui/announcements.h"
#include "client/ui/death_screen.h"
#include "client/ui/gui.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/login_screen.h"
#include "client/ui/nerd_window.h"
#include "client/ui/player_frame.h"
#include "client/ui/settings.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The client as it runs, a frame at a time.
class App {
 public:
  App(const Args& args, Content content, uint64_t content_hash, Window& window);

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  void Frame();

 private:
  // What this frame has found out, for its later parts.
  struct Now {
    // In Campus Martius, with its board.
    Layout layout;
    bool board = false;
    bool escape = false;
    // Our world has come, and its land is built.
    bool in_world = false;
    bool dead = false;
    Vector3 here{0.0f, 0.0f, 0.0f};
    Pointing pointing = Pointing::kNothing;
    // By Who, for the name to show while the pointer's on them.
    std::optional<uint64_t> pointed;
    std::optional<protocol::GroundItem> pointed_item;
    uint32_t pick_up = 0;
    // Our faction in Campus Martius, or 0, and its standards.
    uint32_t rival_of = 0;
    std::vector<Banner> standards;
  };

  // app.cc
  void Reload(Reloaded reloaded);
  void FollowLanguage();
  void WriteFrameRate();
  // The login's screens are up, with no more over them than a cover fading in.
  bool LoggingIn() const;
  void MoveLogin();
  void Draw();
  void DrawLoading();
  void KeepSettings();

  // world.cc
  void Restart();
  void SendKeys(Link& connection);
  void Arrive(Link& connection);
  void UpdateWorld(Link& connection, const Terrain& terrain);
  void Click(Link& connection, const Terrain& terrain);
  void WalkTo(Link& connection, const Terrain& terrain, Position to);
  void LetGo();
  void Show(Link& connection, const Terrain& terrain);

  // hud.cc
  void DrawHud(Link& connection, const Terrain& terrain);
  // Where we've come to and what we've reached, at the top left.
  void Announce(const protocol::Quests& quests, ImVec2 corner);
  // While the menu's over the whole screen.
  void DrawUnderMenu(Link& connection, const Terrain& terrain);
  // Puts where you stand in the line you type.
  void ShareMark();
  // Announces what the character has newly learned.
  void Learn(const protocol::World& world);
  void FollowParty(const protocol::Party& party);
  // A fight, a wound, or a skill that isn't back yet.
  bool Busy(const protocol::World& world) const;
  std::optional<Vector3> Pin();

  const Args args_;
  Window& window_;
  Content content_;
  std::optional<HotReload> hot_reload_;
  // From NANOMMO_FPS_FILE, written once a second.
  const char* frames_file_;
  float frames_clock_ = 0.0f;
  int frames_ = 0;
  const std::string settings_path_;
  Settings settings_;
  Settings saved_;
  std::optional<std::string> language_;
  Sounds sounds_;
  Gui gui_;
  Windows windows_;
  Hotbar hotbar_;
  PlayerFrame player_frame_;
  TargetFrame target_frame_;
  LoginScreen login_screen_;
  Renderer renderer_;
  PostProcess post_;
  Footing footing_;
  Animator animator_;
  Telegraphs telegraphs_;
  CombatText combat_text_;
  Bubbles bubbles_;
  Loading loading_;
  Tips loading_tips_{LoadingTips()};
  DeathScreen death_screen_;
  Announcements announcements_;
  Milestones milestones_;
  TownGate town_gate_;
  bool arrival_due_ = false;
  Session session_;

  // On renderer_'s land, which one for the world takes the place of.
  std::unique_ptr<LoginScene> login_scene_;
  float login_shown_ = 0.0f;
  bool login_drawn_ = false;

  std::optional<Terrain> terrain_;
  int land_ = 0;
  std::optional<Lobby> lobby_;
  FollowCamera camera_;
  protocol::Input sent_;
  // One each of the server's ticks.
  uint32_t sequence_ = 0;
  float input_clock_ = 0.0f;
  RoundTrip round_trip_;
  // Where we are before the server says so.
  Prediction prediction_;
  // The others, a moment in the past.
  Interpolation interpolation_;
  int64_t corrected_at_ = 0;
  Vector3 keys_{0.0f, 0.0f, 0.0f};
  bool keys_run_ = false;
  // Z turns it on and off.
  bool photo_ = false;
  // N opens and closes it.
  NerdWindow nerd_;
  // The frame before, for the window to show.
  NerdFrame frame_;
  // By id, the monster picked, or the player in a duel.
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  // Where we asked to walk to by ourselves, and for how long we have.
  std::optional<Vector3> destination_;
  float walking_for_ = 0.0f;
  // A mark clicked in the chat, until the player reaches it or clicks it again.
  std::optional<protocol::Mark> pin_;
  int nearby_ = 0;

  Now now_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_APP_H_
