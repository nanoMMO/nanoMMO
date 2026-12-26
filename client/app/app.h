#ifndef NANOMMO_CLIENT_APP_APP_H_
#define NANOMMO_CLIENT_APP_APP_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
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
#include "client/platform/double_tap.h"
#include "client/platform/input.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/cursor.h"
#include "client/render/loading.h"
#include "client/render/login_scene.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/scenery/lobby.h"
#include "client/scenery/standards.h"
#include "client/ui/announcements.h"
#include "client/ui/death_screen.h"
#include "client/ui/gui.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/login_screen.h"
#include "client/ui/looks/crystal.h"
#include "client/ui/nerd_window.h"
#include "client/ui/player_frame.h"
#include "client/ui/settings.h"
#include "client/ui/threshold.h"
#include "client/ui/viewer_window.h"
#include "common/content/content.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Owns the subsystems of the client and runs them once per frame in Frame().
///
/// ```
///  window, keys, mouse, touch
///    |  LayOut, Input::Read, ReadTextFields
///    v
///  MainLoopQueue::Run    results of the login and travel threads
///    v
///  HotReload::Poll       content -> Reload, shaders -> Reshade, with --watch
///    v
///  Session::Poll         <--- World, Chat, Inventory, ... --- Link <-- server
///    v
///  SendKeys              --- Input, one per tick, 20 Hz ----> Link --> server
///    |                   --- the same input --> Prediction::Walk
///    v
///  Arrive                new land -> Terrain, Renderer, LandMap
///    v
///  UpdateWorld           Prediction (self) + Interpolation (others)
///    |                   -> Animator -> Footing -> Figures -> Renderer
///    v
///  Click, Show           ray picking -> target, WalkTo, talk, pick up, gates
///    v
///  Draw                  Renderer -> PostProcess -> HUD, windows (ImGui)
///    |                   windows and hotbar -- Input with an action --> Link
///    v
///  Sounds::Play          music, ambience, effects
/// ```
class App {
 public:
  App(const Args& args, Content content, uint64_t content_hash, Window& window);

  App(const App&) = delete;
  App& operator=(const App&) = delete;

  void Frame();

 private:
  // State of the current frame, set by its early steps for the later ones.
  struct Now {
    Layout layout;
    bool board = false;
    bool escape = false;
    // The own player has arrived and the terrain matches its world.
    bool in_world = false;
    bool dead = false;
    Vector3 here{0.0f, 0.0f, 0.0f};
    Pointing pointing = Pointing::kNothing;
    // Who() of the figure under the pointer, for its nameplate.
    std::optional<uint64_t> pointed;
    // Index of the terminal under the pointer.
    int terminal = 0;
    std::optional<LyingDrop> pointed_drop;
    std::vector<LyingDrop> reached;
    std::optional<protocol::ItemAction> pick_up;
    // Faction in a battle land, 0 elsewhere.
    uint32_t rival_of = 0;
    std::vector<Banner> standards;
  };

  // app.cc
  void Reload(Reloaded reloaded);
  void FollowLanguage();
  void WriteFrameRate();
  // True while the login UI is visible, also as the loading screen fades in.
  bool LoggingIn() const;
  void MoveLogin();
  // Builds the terrain and its models, unless they're of this seed and land
  // already. Blocks for tenths of a second.
  const Terrain& Settle(uint32_t seed, int land);
  void Draw();
  void DrawLoading();
  void KeepSettings();

  // world.cc
  void Restart();
  void SendKeys(Link& connection);
  // Counts a press of the dash key or a double tap. `direction` is the movement
  // in the world.
  void PressDash(Vector3 direction);
  void Arrive(Link& connection);
  void UpdateWorld(Link& connection, const Terrain& terrain);
  /// Builds the hall of a battle's lobby, or removes it.
  void PrepareLobby(const protocol::World& world, const Terrain& terrain);
  /// Reconciles to the server position plus the inputs after acked().
  void Correct(const protocol::World& world, const Terrain& terrain);
  /// Puts the figures on the ground, a floor or the water, and the player where
  /// the prediction is.
  void PlaceFigures(std::vector<Figure>& figures, const Terrain& terrain);
  // Zooms to the size of a figure that --view hasn't shown before.
  void Fit(const Figure& shown);
  void FollowWithCamera(const Figure& you, const Terrain& terrain);
  /// Ends the walk to destination_ on arrival, and goes through a gate at its
  /// end. `you` is nullptr before the first snapshot with the player.
  void KeepWalking(Link& connection, const Figure* you);
  /// Damage numbers and the camera's shake.
  void ShowBlows(Link& connection, const Figure* you);
  /// Forgets targets that died, left or are no longer enemies.
  void DropTargets(Link& connection, std::span<const Figure> figures);
  void ShowBlights(const protocol::World& world);
  void UpdateDrops(Link& connection, const Terrain& terrain);
  void Click(Link& connection, const Terrain& terrain);
  /// Starts the wave at a terminal of the land, by index.
  void Touch(int terminal);
  /// Those in reach, or the clicked one once it is.
  void PickUp(bool all);
  void WalkTo(Link& connection, const Terrain& terrain, Position to);
  bool InReach(const Figure& target) const;
  bool Attacking() const;
  // Goes through a gate, after a walk to it from out of reach.
  void GoThrough(Link& connection, const Terrain& terrain, const Gate& gate);
  void LetGo();
  void Show(Link& connection, const Terrain& terrain);

  // hud.cc
  void DrawHud(Link& connection, const Terrain& terrain);
  /// For the stats window and the file of NANOMMO_NUMBERS_FILE.
  void CountFrame(Link& connection);
  void DrawTouchControls(float dash_cooling) const;
  /// Nameplates, speech bubbles, damage numbers and names of drops.
  void DrawOverWorld(Link& connection, const Terrain& terrain);
  /// Gates, standing glass and drops share the F key, in this order.
  void OfferKey(Link& connection, const Terrain& terrain);
  void DrawPinnedCompass();
  /// Player on touch screens, target, battle or war, and boss.
  void DrawFrames(Link& connection);
  /// Sends the skill or emote that was used.
  void BuildHotbar(Link& connection);
  void DrawMinimapAndQuests(Link& connection);
  void Announce(const protocol::Quests& quests, ImVec2 corner);
  void DrawUnderMenu(Link& connection, const Terrain& terrain);
  void ShareMark();
  void Learn(const protocol::World& world);
  void FollowParty(const protocol::Party& party);
  // True in combat, while hurt or with a skill on cooldown. Brightens the HUD.
  bool Busy(const protocol::World& world) const;
  std::optional<Vector3> Pin();

  const Args args_;
  Window& window_;
  Content content_;
  std::optional<HotReload> hot_reload_;
  // NANOMMO_FPS_FILE, a file that gets the frame rate once per second.
  const char* frames_file_;
  // NANOMMO_NUMBERS_FILE, a file that gets Listed() twice per second.
  const char* numbers_file_;
  float frames_clock_ = 0.0f;
  int frames_ = 0;
  const std::string settings_path_;
  Settings settings_;
  Settings saved_;
  std::optional<std::string> language_;
  Sounds sounds_;
  Gui gui_;
  Input input_;
  Cursor cursor_;
  Windows windows_;
  Hotbar hotbar_;
  LoginScreen login_screen_;
  Renderer renderer_;
  PostProcess post_;
  LyingDrops lying_drops_;
  Footing footing_;
  Animator animator_;
  Telegraphs telegraphs_;
  CombatText combat_text_;
  looks::Crystal crystal_;
  Bubbles bubbles_;
  Loading loading_;
  Tips loading_tips_{LoadingTips()};
  DeathScreen death_screen_;
  Announcements announcements_;
  Milestones milestones_;
  TownGate town_gate_;
  TownGate crossing_gate_;
  bool arrival_due_ = false;
  /// Turns the camera behind the player in the next frame in the land.
  bool turn_due_ = false;
  Session session_;

  // Draws on renderer_ and terrain_, hence reset before a world uses them.
  std::unique_ptr<LoginScene> login_scene_;
  float login_shown_ = 0.0f;
  bool login_drawn_ = false;

  // The land of the world, or of the login before the player arrives.
  std::optional<Terrain> terrain_;
  int land_ = 0;
  // Its content, around the middle of terrain_.
  world::Land own_land_;
  // The own player has arrived in terrain_.
  bool arrived_ = false;
  std::optional<Lobby> lobby_;
  FollowCamera camera_;
  // Height of the ground or top that the camera follows, also in a jump.
  protocol::Input sent_;
  uint32_t sequence_ = 0;
  float input_clock_ = 0.0f;
  RoundTrip round_trip_;
  Prediction prediction_;
  Interpolation interpolation_;
  int64_t corrected_at_ = 0;
  // Of the last frame.
  Keys keys_;
  bool jump_held_ = false;
  bool dash_held_ = false;
  DoubleTap double_tap_;
  // An attack by key or click that no input has had yet.
  bool attack_due_ = false;
  // The mouse button went down on a monster in reach.
  bool click_attacks_ = false;
  // The own player is alive and too deep to stand.
  bool swims_ = false;
  bool sits_ = false;
  bool photo_ = false;
  NerdWindow nerd_;
  ViewerWindow viewer_window_;
  // Seconds of the frame for the scene, which --view slows down and stops.
  float step_ = 0.0f;
  // Who() of the figure of --view that the camera has framed by its height, and
  // the zoom still due for it.
  std::optional<uint64_t> framed_;
  float framing_ = 0.0f;
  StandingGlass glass_;
  NerdFrame frame_;
  // Monster id, or player id of the opponent. 0 if none.
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  std::optional<Vector3> destination_;
  // A drop that the player walks to, to pick it up. 0 if none.
  uint32_t fetching_ = 0;
  float walking_for_ = 0.0f;
  Threshold threshold_;
  // Position linked in the chat, shown until reached or clicked again.
  std::optional<protocol::Mark> pin_;
  int nearby_ = 0;

  Now now_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_APP_H_
