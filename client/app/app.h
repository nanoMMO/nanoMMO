#ifndef NANOMMO_CLIENT_APP_APP_H_
#define NANOMMO_CLIENT_APP_APP_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/app/hot_reload.h"
#include "client/app/session.h"
#include "client/app/sounds.h"
#include "client/app/windows.h"
#include "client/cinematics/cinema.h"
#include "client/figures/animator.h"
#include "client/figures/attention.h"
#include "client/figures/footing.h"
#include "client/figures/telegraphs.h"
#include "client/net/interpolation.h"
#include "client/net/link.h"
#include "client/net/prediction.h"
#include "client/net/round_trip.h"
#include "client/net/slow_time.h"
#include "client/platform/args.h"
#include "client/platform/double_tap.h"
#include "client/platform/full_screen.h"
#include "client/platform/input.h"
#include "client/platform/page_storage.h"
#include "client/platform/system_preferences.h"
#include "client/platform/voice.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/graphics.h"
#include "client/render/login_scene.h"
#include "client/render/next_target.h"
#include "client/render/picking.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/render/talk_view.h"
#include "client/scenery/lobby.h"
#include "client/scenery/standards.h"
#include "client/ui/announcements.h"
#include "client/ui/bubbles.h"
#include "client/ui/cinema_screen.h"
#include "client/ui/combat_text.h"
#include "client/ui/cursor.h"
#include "client/ui/death_screen.h"
#include "client/ui/gui.h"
#include "client/ui/haunts.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/loading.h"
#include "client/ui/login_screen.h"
#include "client/ui/looks/crystal.h"
#include "client/ui/narrator.h"
#include "client/ui/nerd_window.h"
#include "client/ui/player_frame.h"
#include "client/ui/settings.h"
#include "client/ui/threshold.h"
#include "client/ui/viewer_window.h"
#include "common/content/content.h"
#include "common/content/seats.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/ground.h"
#include "common/terrain/place.h"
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
  /// An NPC that the player walks to, to talk to them.
  struct Greeting {
    /// Id, or 0 for nobody.
    uint32_t npc = 0;
    /// Where they stood as the walk set off.
    Place stood;
  };

  // State of the current frame, set by the early steps for the later ones.
  struct Now {
    Layout layout;
    Board board = Board::kNone;
    bool escape = false;
    // The client's player has arrived and the terrain matches the world.
    bool in_world = false;
    bool dead = false;
    Vector3 here{0.0f, 0.0f, 0.0f};
    Pointing pointing = Pointing::kNothing;
    // Who() of the figure under the pointer, for the nameplate.
    std::optional<uint64_t> pointed;
    // Index of the terminal under the pointer.
    int terminal = 0;
    std::optional<LyingDrop> pointed_drop;
    std::optional<Harvestable> pointed_node;
    std::vector<LyingDrop> reached;
    // A pick-up or a drink.
    std::optional<protocol::ItemAction> item_action;
    // Action::kUse went down for an open talk.
    bool answers = false;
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
  // The town behind the login takes as much as the game. Without it on
  // low graphics and after a crash, until there are characters to stand in it.
  bool ShowsLoginScene() const;
  // Settles the land behind the login.
  const Terrain& SettleLogin();
  // Picks the graphics for this machine, unless the player has.
  void PickGraphics();
  // Lowers the client's pick while frames are slow.
  void EaseGraphics();
  void FollowFullScreen();
  void FollowSystem();
  bool LessMotion() const;
  // A phone has room for the board of Campus Martius alone.
  Board ShownBoard() const;
  // Builds the terrain and the models, unless they're of this seed and land
  // already. Blocks for tenths of a second.
  const Terrain& Settle(uint32_t seed, int land, bool joined);
  void Draw();
  void DrawLoading();

  // reading.cc
  /// Call after all windows of the frame.
  void ReadAloud();
  void ReadWorld(const Link& connection);

  // app.cc
  void KeepSettings();

  // world.cc
  void Restart();
  void SendKeys(Link& connection);
  // Counts a press of the dash key or a double tap. `direction` is the movement
  // in the world.
  void PressDash(Vector3 direction);
  // Clears the movement and the attack of the next input.
  void StandStill();
  void Arrive(Link& connection);
  /// Those of a dungeon, by the stages that are cleared.
  void OpenDoors(const protocol::Dungeon& dungeon);
  void UpdateWorld(Link& connection, const Terrain& terrain);
  /// Draws the land that the player is in and lists the others in coming_.
  void DrawLands();
  /// Draws one of them. Blocks for up to a second or so, and the loading
  /// screen moves in between.
  void DrawNeighbor();
  /// Takes the player's land from the ground, without a loading screen.
  void Cross(int land);
  /// Builds the hall of a battle's lobby, or removes it.
  void PrepareLobby(const protocol::World& world, const Terrain& terrain);
  /// Reconciles to the server position plus the inputs after acked().
  void Correct(const protocol::World& world);
  /// Puts the figures on the ground, a floor or the water, and the player where
  /// the prediction is.
  void PlaceFigures(std::vector<Figure>& figures);
  // Zooms to the size of a figure that --view hasn't shown before.
  void Fit(const Figure& shown);
  void FollowWithCamera(const Figure& you);
  // Turns the camera to show the player and an NPC they start to talk to.
  void ShowBoth(const Figure& npc);
  /// Ends the walk to destination_ on arrival, and goes through a gate at the
  /// end. `you` is nullptr before the first snapshot with the player.
  void KeepWalking(Link& connection, const Figure* you);
  /// On the figures.
  void ShowBlow(const protocol::Event& event);
  /// Damage numbers and the camera's shake.
  void ShowBlows(Link& connection, const Figure* you);
  /// The other players that this one may attack.
  Hostility Enemies(const Link& connection) const;

  /// Forgets targets that died, are out of sight or are no longer enemies.
  void DropTargets(Link& connection, std::span<const Figure> figures);
  void ShowBlights(const protocol::World& world);
  void UpdateDrops(Link& connection, const Terrain& terrain);
  void UpdateHarvests(Link& connection);
  // cinematics.cc
  /// Starts the cinematic that is due once the player stands in peace, and
  /// takes the keys of one that plays.
  void DirectCinematic(Link& connection);
  /// Of those in this land that the character hasn't seen, or nullptr.
  const cinematics::Cinematic* DueCinematic(const Link& connection) const;
  bool Quiet() const;
  void StartCinematic(const Link& connection,
                      const cinematics::Cinematic& cinematic);
  /// Whether a scene has the screen before the login does.
  bool ShowsPrologue() const {
    return prologue_ == Prologue::kDue ||
           (prologue_ == Prologue::kPlays && cinema_.playing());
  }
  /// Plays the scenes that need no character, in place of the login. Returns
  /// ShowsPrologue().
  bool PlayPrologue();
  /// False without a scene for the land of the login.
  bool StartPrologue();
  /// Takes the keys of a cinematic. `hurt` ends it.
  void SteerCinematic(bool hurt);
  /// Plays what the viewer has picked.
  void Screen(Viewer& viewer);
  /// Puts the scene in place of the game's. False while there is none. The sky
  /// is for the shots that don't have one.
  bool ShowCinematic(const protocol::Sky& sky, const Terrain& terrain,
                     float seconds);
  void DrawCinematic();

  // world.cc
  void Click(Link& connection, const Terrain& terrain);
  /// By the key that goes through the targets.
  void PickNext(const Link& connection);
  /// Starts the wave at a terminal of the land, by index.
  void Touch(int terminal);
  /// Those in reach, or the clicked one once it is.
  void PickUp(bool all);
  /// The clicked plant or crystal, once it's in reach.
  void ReachForNode(Link& connection);
  /// The one under the pointer who is out of talking reach and not hidden.
  /// nullptr in a fight, where a click beside the target lets go of it.
  const Figure* FarNpc(const Ray& ray, const Terrain& terrain) const;
  /// Opens the window of an NPC, or walks to one out of reach first. Walks to
  /// an animal to pet it.
  void Greet(Link& connection, const Figure& npc);
  /// Walks to an NPC, to talk to them on arrival.
  void Approach(Link& connection, const Figure& npc);
  /// To `away` meters from an NPC, on the side of the player.
  void WalkBeside(Link& connection, const Figure& npc, float away);
  /// Opens the window of the one in greeting_ on arrival, and turns the walk
  /// after one who strolls on.
  void ReachForNpc(Link& connection);
  void ReachForAnimal(Link& connection);
  void Harvest(Link& connection, uint32_t node);
  void WalkTo(Link& connection, Position to);
  /// Forgets where the player walks to and what for.
  void EndWalk();
  /// To the ground or the water that a click meets.
  void WalkAlong(Link& connection, const Ray& ray, bool rod);
  /// Of the weapon that the player holds, in meters.
  float Reach(const Figure& you) const;
  bool InReach(const Figure& target) const;
  bool Attacking() const;
  void Aim(const Figure& target);
  /// The closest foe within a few meters, for an attack or a skill that is used
  /// while none is picked. nullptr with a target.
  const Figure* FoeAtHand(const Link& connection) const;
  /// An attack held down goes on with the next foe in reach.
  void GoOnAttacking(const Link& connection, std::span<const Figure> figures);
  // Goes through a gate, after a walk to it from out of reach.
  void GoThrough(Link& connection, const Gate& gate);
  void LetGo();
  void Show(Link& connection, const Terrain& terrain);

  // hud.cc
  void DrawHud(Link& connection, const Terrain& terrain);
  /// For the stats window and the file of NANOMMO_NUMBERS_FILE.
  void CountFrame(Link& connection);
  void DrawTouchControls(float dash_cooling) const;
  /// Nameplates, speech bubbles, damage numbers and names of drops.
  void DrawOverWorld(Link& connection, const Terrain& terrain);
  /// Gates, standing glass, devices of a dungeon, drops, the closer one of an
  /// NPC and a seat, and plants and crystals share the F key, in this order.
  void OfferKey(Link& connection);
  /// The closest one that is free, for the F key. Null in a fight, in the water
  /// and for one who sits.
  const Seat* SeatBeside(const protocol::World& world) const;
  /// The NPC beside you for the F key. Null in a fight, in a conversation and
  /// with drops in reach.
  const Figure* NpcBeside() const;
  /// The progress of a harvest, or the name of the nearest plant or crystal
  /// with the F key. Returns the ResourceNode id, 0 if none.
  uint32_t OfferHarvest(Link& connection, bool pressed);
  /// Of the current stage, from 1, or 0.
  uint32_t DeviceNear(const protocol::World& world) const;
  /// Over a plant or a crystal, with what it takes to harvest while the pointer
  /// is on it.
  void NameNode(Link& connection, const Harvestable& node, bool key) const;
  /// The pin, and where the quests in progress lead.
  void MarkOnMaps(const protocol::Quests& quests);
  void DrawMarkedCompass(const protocol::Quests& quests);
  /// Player on touch screens, target, battle or war, and boss.
  void DrawFrames(Link& connection);
  /// Sends the skill or emote that was used.
  void BuildHotbar(Link& connection);
  /// Shows the healing potion at hand, and drinks it with the key.
  void OfferPotion(const Link& connection);
  /// Whether a potion in the bag heals.
  bool HasPotion() const;
  void DrawMinimapAndQuests(Link& connection);
  void Announce(const protocol::Quests& quests, const protocol::Guild& guild,
                const Box& place);
  void DrawUnderMenu(Link& connection);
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
  // The page's last visit.
  const bool crashed_ = CrashedLastTime();
  SlowFrames slow_frames_;
  FullScreenSetting full_screen_;
  // Read at the start and again as the window gets the focus.
  SystemPreferences system_ = ReadSystemPreferences();
  bool focused_ = true;
  Sounds sounds_;
  Gui gui_;
  Input input_;
  Cursor cursor_;
  Windows windows_;
  Haunts haunts_;
  Hotbar hotbar_;
  LoginScreen login_screen_;
  Renderer renderer_;
  PostProcess post_;
  LyingDrops lying_drops_;
  Footing footing_;
  Animator animator_;
  Attention attention_;
  Telegraphs telegraphs_;
  CombatText combat_text_;
  looks::Crystal crystal_;
  Bubbles bubbles_;
  Loading loading_;
  Tips loading_tips_{LoadingTips()};
  DeathScreen death_screen_;
  Announcements announcements_;
  Narrator narrator_{SystemVoice()};
  // Of the chat, the last line that ReadWorld() has seen.
  std::optional<protocol::Chat> read_;
  Milestones milestones_;
  WarNews war_news_;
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

  // kDue has the loading screen up until the land is built.
  enum class Prologue { kDue, kPlays, kOver };
  Prologue prologue_ = Prologue::kOver;

  // The land of the world, or of the login before the player arrives. All tiles
  // of a joined world.
  std::vector<Terrain> tiles_;
  // Stages of a dungeon that are cleared in the terrain.
  int opened_ = 0;
  std::unique_ptr<const WorldGround> ground_;
  // Among tiles_, nullptr without them.
  const Terrain* terrain_ = nullptr;
  // Among tiles_ as well, still to be drawn.
  std::vector<const Terrain*> coming_;
  int land_ = 0;
  // Content of the land, around the middle of terrain_.
  world::Land own_land_;
  std::vector<Seat> seats_;
  // The client's player has arrived in terrain_.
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
  SlowTime slow_time_;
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
  // The client's player is alive and too deep to stand.
  bool swims_ = false;
  bool sits_ = false;
  /// The server walks the player to a place or a target.
  bool led_ = false;
  bool photo_ = false;
  NerdWindow nerd_;
  ViewerWindow viewer_window_;
  // Seconds of the frame for the scene, which --view slows down and stops, and
  // slow_time_ slows down.
  float step_ = 0.0f;
  // Who() of the figure of --view that the camera has framed by the height, and
  // the zoom still due for it.
  std::optional<uint64_t> framed_;
  float framing_ = 0.0f;
  // Of the last talk that the camera turned for.
  std::optional<TalkTurn> talk_turn_;
  StandingGlass glass_;
  // Draws on renderer_ and glass_.
  Cinema cinema_{renderer_, glass_};
  CinemaScreen cinema_screen_;
  // Started since the player came into the world, by id.
  std::set<uint32_t> watched_;
  // The server keeps the player from harm until Input.watch is 0.
  bool sheltered_ = false;
  // Seconds in which a cinematic was due and nothing else went on.
  float quiet_for_ = 0.0f;
  // Health in the last frame of a cinematic.
  int health_then_ = 0;
  // Viewer::Screening::start of the one that plays.
  uint32_t screened_ = 0;
  NerdFrame frame_;
  // Monster id, or player id of the opponent. 0 if none.
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  NextTarget next_target_;
  std::optional<Vector3> destination_;
  // A drop that the player walks to, to pick it up. 0 if none.
  uint32_t fetching_ = 0;
  Greeting greeting_;
  // NPC id of an animal that the player walks to, to pet it. 0 if none.
  uint32_t petting_ = 0;
  // Seconds since it set off to it.
  float petting_for_ = 0.0f;
  // ResourceNode id that the player walks to, to harvest it. 0 if none.
  uint32_t gathering_ = 0;
  // SeenHarvests::revision() and starts() that the renderer shows.
  std::optional<uint32_t> harvests_shown_;
  uint32_t harvests_started_ = 0;
  float walking_for_ = 0.0f;
  Threshold threshold_;
  // Set by quests, and by the lands that the player has been to.
  std::set<std::string> flags_;
  // Position linked in the chat, shown until reached or clicked again.
  std::optional<protocol::Mark> pin_;
  int nearby_ = 0;

  Now now_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_APP_H_
