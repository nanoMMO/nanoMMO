#ifndef NANOMMO_CLIENT_APP_APP_H_
#define NANOMMO_CLIENT_APP_APP_H_

#include <cstdint>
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
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/scenery/lobby.h"
#include "client/scenery/standards.h"
#include "client/ui/death_screen.h"
#include "client/ui/gui.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/login_screen.h"
#include "client/ui/player_frame.h"
#include "client/ui/proclamation.h"
#include "client/ui/settings.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The client as it runs, which main makes once the content is read and the
/// window is up, and which plays a frame at a time until the window closes. It
/// keeps what the game holds from one frame to the next, and a frame goes
/// through its parts in the order they need each other (app.cc). The login
/// and the connections are the Session's, the world's update this frame is
/// world.cc's, the HUD over it is hud.cc's, and the windows are Windows'.
class App {
 public:
  /// With the content's hash, which the login screen sends the servers.
  App(const Args& args, Content content, uint64_t content_hash, Window& window);

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  /// One frame of the game, from the keys read to the sound played.
  void Frame();

 private:
  // What this frame has found out, which its later parts go by.
  struct Now {
    // Where the HUD and the touch controls go, on the screen as it is now,
    // and in Campus Martius, with its board.
    Layout layout;
    bool board = false;
    bool escape = false;
    // Whether our world has come, and its land is built, to be drawn.
    bool in_world = false;
    bool dead = false;
    // Where we stand, as we're drawn.
    Vector3 here{0.0f, 0.0f, 0.0f};
    Pointing pointing = Pointing::kNothing;
    // Whoever the pointer's on, by Who, whose name shows while it's there.
    std::optional<uint64_t> pointed;
    std::optional<protocol::GroundItem> pointed_item;
    uint32_t pick_up = 0;
    // Our faction, while we're in Campus Martius, where the others are our
    // rivals, or 0, and its standards, each in its holder's colour.
    uint32_t rival_of = 0;
    std::vector<Banner> standards;
  };

  // app.cc
  void Reload(Reloaded reloaded);
  void FollowLanguage();
  void WriteFrameRate();
  void Draw();
  void DrawLoading();
  void KeepSettings();

  // world.cc
  void Restart();
  void SendKeys(Link& connection);
  void Arrive(Link& connection);
  void UpdateWorld(Link& connection, const Terrain& terrain);
  void Click(Link& connection, const Terrain& terrain);
  void WalkTo(Link& connection, const Terrain& terrain, float x, float z);
  void LetGo();
  void Show(Link& connection, const Terrain& terrain);

  // hud.cc
  void DrawHud(Link& connection, const Terrain& terrain);
  // The land we've come to, once the cover's off it, or a level we've
  // reached, across the screen.
  void Proclaim();
  /// The pin of a mark from the chat, while it's on this land and unreached.
  std::optional<Vector3> Pin();

  const Args args_;
  Window& window_;
  Content content_;
  std::optional<HotReload> hot_reload_;
  // The file the frame rate goes into once a second, from NANOMMO_FPS_FILE.
  const char* frames_file_;
  float frames_clock_ = 0.0f;
  const std::string settings_path_;
  Settings settings_;
  Settings saved_;
  // The interface's words are in the player's language, from the settings,
  // as soon as they pick another.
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
  Animator animator_;
  Telegraphs telegraphs_;
  CombatText combat_text_;
  Bubbles bubbles_;
  Loading loading_;
  Tips loading_tips_{LoadingTips()};
  DeathScreen death_screen_;
  // The land arrived in, once the cover's off, and a level reached.
  Proclamation proclamation_;
  bool arrival_due_ = false;
  // Our character, by id, and the level last seen of them, which a higher
  // one proclaims.
  uint32_t level_of_ = 0;
  int level_seen_ = 0;
  Session session_;

  std::optional<Terrain> terrain_;
  int land_ = 0;
  std::optional<Lobby> lobby_;
  FollowCamera camera_;
  protocol::Input sent_;
  // The numbered keys, one each of the server's ticks.
  uint32_t sequence_ = 0;
  float input_clock_ = 0.0f;
  RoundTrip round_trip_;
  // Where we are before the server says so, from the keys we've sent, and the
  // keys, for drawing us walking as they say.
  Prediction prediction_;
  // Everyone else, a moment in the past, between the worlds on either side.
  Interpolation interpolation_;
  int64_t corrected_at_ = 0;
  Vector3 keys_{0.0f, 0.0f, 0.0f};
  bool keys_run_ = false;
  // Photo mode, which Z turns on and off: the world without the interface.
  bool photo_ = false;
  // The monster the player picked, by its id, or in a duel, the player.
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  // Where we asked to walk to by ourselves, and for how long we have.
  std::optional<Vector3> destination_;
  float walking_for_ = 0.0f;
  // The place of a mark clicked in the chat, which the maps and the compass
  // show until the player reaches it or clicks the mark again.
  std::optional<protocol::Mark> pin_;
  int nearby_ = 0;

  Now now_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_APP_H_
