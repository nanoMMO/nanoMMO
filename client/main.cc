#include <imgui.h>
#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "client/figures/animator.h"
#include "client/figures/combat_text.h"
#include "client/figures/item_previews.h"
#include "client/figures/nameplates.h"
#include "client/figures/telegraphs.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/net/interpolation.h"
#include "client/net/link.h"
#include "client/net/local_connection.h"
#include "client/net/predicted_bag.h"
#include "client/net/prediction.h"
#include "client/net/round_trip.h"
#include "client/net/servers.h"
#include "client/platform/args.h"
#include "client/platform/device.h"
#include "client/platform/files.h"
#include "client/platform/input.h"
#include "client/platform/main_loop_queue.h"
#include "client/platform/text_field.h"
#include "client/platform/touch.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/cursor.h"
#include "client/render/loading.h"
#include "client/render/picking.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/campfires.h"
#include "client/scenery/gate.h"
#include "client/scenery/lobby.h"
#include "client/scenery/standards.h"
#include "client/sound/ambience.h"
#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/jukebox.h"
#include "client/sound/sound.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "client/ui/bag_window.h"
#include "client/ui/battle_board.h"
#include "client/ui/boss_bar.h"
#include "client/ui/character_screen.h"
#include "client/ui/chat_window.h"
#include "client/ui/compass.h"
#include "client/ui/craft_window.h"
#include "client/ui/death_screen.h"
#include "client/ui/design_window.h"
#include "client/ui/duel_window.h"
#include "client/ui/events_window.h"
#include "client/ui/gui.h"
#include "client/ui/guild_window.h"
#include "client/ui/help_window.h"
#include "client/ui/herald_window.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/login_screen.h"
#include "client/ui/map.h"
#include "client/ui/menu.h"
#include "client/ui/player_frame.h"
#include "client/ui/quest_window.h"
#include "client/ui/safe_area.h"
#include "client/ui/settings.h"
#include "client/ui/talk_window.h"
#include "client/ui/theme.h"
#include "client/ui/trade_window.h"
#include "client/ui/trainer_window.h"
#include "common/content/content.h"
#include "common/content/pack.h"
#include "common/content/seal.h"
#include "common/protocol/settings.h"
#include "common/protocol/version.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/world/inventory.h"

#ifdef __ANDROID__
#include "client/android/log.h"
#endif

namespace {

// The server's tick, 20 a second, which the keys go out at.
constexpr float kInputTick = 0.05f;

// In metres from where we walk to by ourselves: there.
constexpr float kThere = 0.6f;

// In seconds: a walk we asked for that stands still after this has ended, as
// we got there, or something stopped us.
constexpr float kSetOff = 0.5f;

constexpr nanommo::ContentKey kContentKey =
    nanommo::KeyFromHex(NANOMMO_CONTENT_KEY).value();

constexpr bool kPackedContent = NANOMMO_PACK_CONTENT;

/// A login that waits on the player's answer about the authority of the server
/// at the address, with the authority the client learned there, which Trust
/// saves.
struct PendingLogin {
  nanommo::protocol::LoginRequest request;
  std::string address;
  nanommo::ServerAuthority learned;
};

}  // namespace

int main(int argc, char* argv[]) {
#ifdef __ANDROID__
  // An app's standard output goes nowhere, so its lines go to Android's log.
  nanommo::LogToLogcat();
#endif
  std::cout << "nanommo client: version " << nanommo::kVersion << '\n';
  // Offline, the world is the client's own, which --offline asks for, as
  // does a page opened without a gateway to the servers. Play offline on the
  // login screen asks for it too, until the player logs out.
  const nanommo::Args args = nanommo::StartedWith(argc, argv);
  const bool started_offline = !nanommo::CanReachServers() || args.offline;
  bool offline = started_offline;
  nanommo::MainLoopQueue queue;
  // The servers at the address in the login screen's Server row, made as a
  // login first asks for them there.
  std::shared_ptr<nanommo::Servers> servers;
  std::string servers_at;
  bool connecting = false;
  std::optional<PendingLogin> waiting;

  std::optional<std::string> pack = args.pack;
  if (kPackedContent && !pack && !args.watch) {
    pack = nanommo::AppFolder() + "content.pack";
  }
  absl::StatusOr<nanommo::Content> content =
      pack
          ? nanommo::ReadPack(*pack, kContentKey)
          : nanommo::ReadContent(args.watch.value_or(nanommo::ContentFolder()));
  if (!content.ok()) {
    std::cerr << "nanommo client: " << content.status() << "\n";
    return 1;
  }
  std::optional<nanommo::ContentWatch> watch;
  if (args.watch) {
    watch.emplace(*args.watch);
  }
  const char* frames_file = std::getenv("NANOMMO_FPS_FILE");
  float frames_clock = 0;
  const uint64_t content_hash = nanommo::ClientHash(*content);
  std::cout << "nanommo client: content "
            << absl::StrCat(absl::Hex(content_hash, absl::kZeroPad16)) << '\n';

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_or =
      nanommo::Window::Create("nanoMMO", 1280, 720);
  if (!window_or.ok()) {
    std::cerr << "nanommo client: " << window_or.status() << "\n";
    return 1;
  }
  const std::unique_ptr<nanommo::Window> window = *std::move(window_or);
  // Without a sound card, as in a container, the game plays on in silence.
  std::unique_ptr<nanommo::AudioDevice> audio;
  std::unique_ptr<nanommo::Track> music;
  nanommo::Jukebox jukebox;
  // The steps, the skills and the gates, made as the game starts.
  std::unique_ptr<nanommo::Soundboard> soundboard;
  nanommo::Footsteps footsteps;
  nanommo::Casts casts;
  for (const auto& [id, kind] : content->monsters.kinds) {
    casts.Swings(id, kind.look().swing(), kind.fight().swing_ms());
  }
  nanommo::Passage passage;
  // The weather and the time of day, as sound, all the time.
  std::unique_ptr<nanommo::Ambience> ambience;
  std::unique_ptr<nanommo::Stream> ambience_stream;
  nanommo::Hearing hearing;
  const std::string settings_path = nanommo::SettingsPath();
  nanommo::Settings settings;
  if (absl::StatusOr<nanommo::Settings> loaded =
          nanommo::LoadSettings(settings_path);
      loaded.ok()) {
    settings = *loaded;
  } else {
    std::cerr << "nanommo client: " << loaded.status() << "\n";
  }
  nanommo::Settings saved = settings;
  // The interface's words are in the player's language, from the settings, as
  // soon as they pick another.
  std::optional<std::string> language;
  if (absl::StatusOr<std::unique_ptr<nanommo::AudioDevice>> audio_or =
          nanommo::AudioDevice::Create();
      audio_or.ok()) {
    audio = *std::move(audio_or);
    absl::StatusOr<std::unique_ptr<nanommo::Track>> music_or =
        nanommo::Track::Load(*audio,
                             nanommo::MusicFolder() + "/background.mp3");
    if (music_or.ok()) {
      music = *std::move(music_or);
    } else {
      std::cerr << "nanommo client: " << music_or.status() << "\n";
    }
    // Going through a gate sounds like a teleport, if there's a recording of
    // one.
    soundboard = std::make_unique<nanommo::Soundboard>(
        *audio, content->skills,
        nanommo::LoadMono(nanommo::SoundsFolder() + "/teleport.ogg"));
    ambience = std::make_unique<nanommo::Ambience>(
        static_cast<uint32_t>(std::time(nullptr)));
    // Real rain, fire and wind, where there are recordings of them.
    nanommo::UseRecordings(*ambience);
    ambience_stream = nanommo::Stream::Open(*audio);
  } else {
    std::cerr << "nanommo client: " << audio_or.status() << "\n";
  }
  nanommo::Gui gui;
  nanommo::Menu menu;
  nanommo::HelpWindow help_window;
  nanommo::CharacterScreen character_screen(content->items, content->factions);
  nanommo::BagWindow bag_window(content->items);
  nanommo::ItemPreviews item_previews(content->items);
  nanommo::GuildWindow guild_window;
  nanommo::TradeWindow trade_window(content->items);
  nanommo::DuelWindow duel_window;
  // A phone's screen has little room, so its chat starts closed.
  nanommo::ChatWindow chat_window(!nanommo::TouchScreen());
  nanommo::TalkWindow talk_window;
  nanommo::TrainerWindow trainer_window(content->skills);
  nanommo::DesignWindow design_window(content->skills);
  nanommo::HeraldWindow herald_window(content->factions, content->campus);
  nanommo::QuestWindow quest_window(*content);
  nanommo::QuestLog quest_log(*content);
  nanommo::CraftWindow craft_window(*content);
  nanommo::Hotbar hotbar(content->skills);
  hotbar.Arrange(settings.ui.hotbar);
  nanommo::PlayerFrame player_frame;
  nanommo::PredictedBag predicted_bag(content->items);
  nanommo::LoginScreen login_screen(content_hash, content->items,
                                    content->figures, content->rig);
  if (const std::optional<nanommo::ServerRow> row =
          nanommo::FirstServerRow(args.host, settings.servers.last)) {
    login_screen.set_server(row->address, row->hint);
  }
  nanommo::Renderer renderer(*content);
  nanommo::PostProcess post;
  nanommo::Animator animator(*content);
  nanommo::Telegraphs telegraphs(content->monsters);
  nanommo::CombatText combat_text;
  nanommo::Loading loading;
  nanommo::DeathScreen death_screen;
  nanommo::LandMap land_map;
  bool map_open = false;
  // Whether we were trading last frame, so that the bag opens as a trade
  // does.
  bool trading = false;
  std::optional<nanommo::Terrain> terrain;
  int land = 0;
  std::optional<nanommo::Lobby> lobby;
  nanommo::FollowCamera camera;

  std::unique_ptr<nanommo::Link> connection;
  // The world's next instance, while we move to it.
  std::unique_ptr<nanommo::Link> next;
  // The token we enter the world with, once the loading screen's up.
  std::optional<std::string> entering;
  std::string world_name;
  nanommo::protocol::Input sent;
  // The numbered keys, one each of the server's ticks.
  uint32_t sequence = 0;
  float input_clock = 0.0f;
  nanommo::RoundTrip round_trip;
  // Where we are before the server says so, from the keys we've sent, and the
  // keys, for drawing us walking as they say.
  nanommo::Prediction prediction;
  // Everyone else, a moment in the past, between the worlds on either side.
  nanommo::Interpolation interpolation;
  int64_t corrected_at = 0;
  Vector3 keys{0.0f, 0.0f, 0.0f};
  bool keys_run = false;
  // The monster the player picked, by its id, or in a duel, the player.
  uint32_t target = 0;
  uint32_t target_player = 0;
  // Where we asked to walk to by ourselves, and for how long we have.
  std::optional<Vector3> destination;
  float walking_for = 0.0f;
  int nearby = 0;

  while (!window->ShouldClose()) {
    // Where the HUD and the touch controls go, on the screen as it is now,
    // and in Campus Martius, with its board.
    const bool board = connection && nanommo::Lands()[land].battle &&
                       connection->world().battle().left() > 0;
    const float height = static_cast<float>(GetScreenHeight());
    const nanommo::Layout layout =
        nanommo::LayOut({static_cast<float>(GetScreenWidth()), height},
                        nanommo::ScreenSafeArea(), nanommo::TouchScreen(),
                        nanommo::InterfaceScale(height, settings.ui.scale,
                                                nanommo::PixelsPerPoint()),
                        board);
    nanommo::ReadTouch(layout.controls);
    nanommo::ReadTextFields();
    const bool escape = nanommo::EscapePressed();
    queue.Run();
    if (settings.ui.language != language) {
      if (const absl::Status used = nanommo::UseLanguage(
              settings.ui.language, nanommo::LanguageFolder());
          !used.ok()) {
        std::cerr << "nanommo client: " << used << "\n";
      }
      language = settings.ui.language;
    }
    if (frames_file != nullptr) {
      frames_clock += GetFrameTime();
      if (frames_clock >= 1.0f) {
        frames_clock = 0;
        std::ofstream(frames_file) << GetFPS() << '\n';
      }
    }
    if (watch) {
      if (const std::vector<std::string> saved = watch->Saved(GetFrameTime());
          !saved.empty()) {
        absl::StatusOr<nanommo::Content> reloaded =
            nanommo::ReadContent(*args.watch);
        if (auto* local =
                dynamic_cast<nanommo::LocalConnection*>(connection.get())) {
          local->Reload(reloaded, saved);
        }
        if (reloaded.ok()) {
          *content = *std::move(reloaded);
          animator = nanommo::Animator(*content);
          telegraphs = nanommo::Telegraphs(content->monsters);
          hotbar = nanommo::Hotbar(content->skills);
          hotbar.Arrange(settings.ui.hotbar);
          renderer.Reload(*content);
          item_previews.Reload(content->items);
          if (audio) {
            soundboard = std::make_unique<nanommo::Soundboard>(
                *audio, content->skills,
                nanommo::LoadMono(nanommo::SoundsFolder() + "/teleport.ogg"));
          }
          for (const auto& [id, kind] : content->monsters.kinds) {
            casts.Swings(id, kind.look().swing(), kind.fight().swing_ms());
          }
          if (std::ranges::find(saved, "world.txtpb") != saved.end()) {
            terrain.reset();
          }
        }
      }
    }
    // Connecting holds up the frame, so it waits for the loading screen to be
    // on the screen first.
    if (entering && loading.covered()) {
      if (offline) {
        connection = std::make_unique<nanommo::LocalConnection>(
            *content, nanommo::Tr("Traveller"), nanommo::LandNamed(args.land));
      } else if (const std::optional<nanommo::protocol::WorldListing>& world =
                     login_screen.world()) {
        std::cout << "nanommo client: entering " << world->name() << " as "
                  << login_screen.character_name() << '\n';
        absl::StatusOr<std::unique_ptr<nanommo::Link>> entered =
            servers->Enter(*world, *entering);
        if (entered.ok()) {
          connection = *std::move(entered);
        } else {
          login_screen.ShowError(
              absl::Substitute(nanommo::Tr("Couldn't reach the server: $0"),
                               entered.status().message()));
        }
      }
      entering.reset();
      sent.Clear();
      target = 0;
      target_player = 0;
      nearby = 0;
      // So that the land is built again, behind the loading screen.
      terrain.reset();
    }
    if (connection) {
      connection->Poll();
      if (const std::optional<nanommo::protocol::Move>& move =
              connection->move();
          move && !next && !connecting) {
        connecting = true;
        queue.Start(
            [servers, move = *move] { return servers->Move(move); },
            [&connecting, &connection, &next, &login_screen, move = *move](
                absl::StatusOr<std::unique_ptr<nanommo::Link>> next_or) {
              connecting = false;
              if (!connection) {
                return;
              }
              if (const std::optional<nanommo::protocol::Move>& asked =
                      connection->move();
                  !asked || asked->token() != move.token()) {
                return;
              }
              if (next_or.ok()) {
                next = *std::move(next_or);
                std::cout << "nanommo client: moving to " << move.host() << ":"
                          << move.port() << '\n';
              } else {
                std::cerr << "nanommo client: " << next_or.status() << "\n";
                // The instance we're on has stopped ticking, so there's
                // nothing left to play here.
                connection.reset();
                login_screen.ShowLost(
                    nanommo::Tr("Lost the connection to the server."));
              }
            });
      }
      // Switch to the next instance once it has sent our world, which keeps
      // the loading screen up until then.
      if (next) {
        next->Poll();
        if (next->world().you() != 0) {
          // What the instance we're leaving said as it sent us, such as why,
          // stays in the chat.
          next->KeepChat(connection->chat());
          connection = std::exchange(next, nullptr);
          sent.Clear();
        } else if (!next->connected()) {
          next.reset();
          connection.reset();
          login_screen.ShowLost(
              nanommo::Tr("Lost the connection to the server."));
        }
      }
      if (connection && !next && !connecting && !connection->connected()) {
        connection.reset();
        login_screen.ShowLost(
            nanommo::Tr("Lost the connection to the server."));
      }
    }

    // Whether our world has come, and its land is built, to be drawn.
    bool in_world = false;
    bool dead = false;
    nanommo::Pointing pointing = nanommo::Pointing::kNothing;
    // Whoever the pointer's on, by Who, whose name shows while it's there.
    std::optional<uint64_t> pointed;
    std::optional<nanommo::protocol::GroundItem> pointed_item;
    uint32_t pick_up = 0;
    // Our faction, while we're in Campus Martius, where the others are our
    // rivals, or 0, and its standards, each in its holder's colour.
    uint32_t rival_of = 0;
    std::vector<nanommo::Banner> standards;
    if (connection) {
      const Vector3 direction = camera.Relative(nanommo::Movement());
      const bool run = nanommo::Running();
      const bool attack = nanommo::Attacking();
      sent.set_x(direction.x);
      sent.set_z(direction.z);
      sent.set_run(run);
      sent.set_attack(attack);
      sent.set_target(target);
      sent.set_target_player(target_player);
      // The keys go once each of the server's ticks, numbered, so that it
      // applies them in order, a tick each, and says which it's applied. A
      // slow frame sends three at most, as many as the server lets wait.
      input_clock = std::min(input_clock + GetFrameTime(), kInputTick * 3);
      while (input_clock >= kInputTick) {
        input_clock -= kInputTick;
        nanommo::protocol::Input numbered = sent;
        numbered.set_sequence(++sequence);
        numbered.set_seen(connection->whole());
        numbered.set_drawn(interpolation.Drawn(GetTime()));
        connection->Send(numbered);
        round_trip.Sent(sequence, GetTime());
        // And they walk us now, as the server will when they reach it,
        // unless it's steering us itself, when they don't.
        if (terrain) {
          const bool steered = connection->world().steered();
          prediction.Walk(*terrain, sequence, steered ? 0.0f : direction.x,
                          steered ? 0.0f : direction.z, run, kInputTick);
        }
      }
      keys = direction;
      keys_run = run;
      round_trip.Acked(connection->world().acked(), GetTime());
      // The keys and a swing call off a walk we asked for, as on the server.
      if (direction.x != 0.0f || direction.z != 0.0f || attack) {
        destination.reset();
      }

      const nanommo::protocol::World& world = connection->world();
      if (world.players_size() != nearby) {
        nearby = world.players_size();
        std::cout << "nanommo client: we're player " << world.you() << ", "
                  << nearby << " nearby" << '\n';
      }
      // Each land has a seed of its own, so a new seed is a new land. Until
      // our world comes, we don't know which land we're in.
      const bool arrived = world.you() != 0;
      const bool new_land =
          arrived && (!terrain || terrain->seed() != world.seed());
      // Building a land holds up the frame, so it's built behind the loading
      // screen, once that's on the screen.
      if (new_land && loading.covered()) {
        // A land this client doesn't know, from a newer server, looks like
        // the Meadows.
        land = world.land() < nanommo::Lands().size()
                   ? static_cast<int>(world.land())
                   : 0;
        terrain.emplace(world.seed(), nanommo::ShapeOf(content->world, land));
        renderer.set_terrain(*terrain, land);
        renderer.set_cubes(nanommo::GateCubes(*terrain, land));
        // The map is the world as it looks from above, drawn once here.
        land_map.Build(
            *terrain, land,
            renderer.Overhead(static_cast<int>(2.0f * terrain->half_size()) *
                              nanommo::LandMap::kPixelsPerMetre));
        std::cout << "nanommo client: in the " << nanommo::Lands()[land].name
                  << '\n';
        // What we picked, and where we walked to, were the last land's.
        target = 0;
        target_player = 0;
        destination.reset();
        loading.Lift();
      } else if (!arrived || new_land || next || connecting) {
        loading.Cover();
      } else if (loading.covering()) {
        loading.Lift();
      }
      in_world = arrived && terrain && terrain->seed() == world.seed();
    }

    // Asks the world to walk us there, around what's in the way.
    const auto walk_to = [&](float x, float z) {
      nanommo::protocol::Input walk = sent;
      walk.mutable_walk_to()->set_x(x);
      walk.mutable_walk_to()->set_z(z);
      connection->Send(walk);
      destination = Vector3{x, terrain->Height(x, z), z};
      walking_for = 0.0f;
    };

    if (in_world) {
      const nanommo::protocol::World& world = connection->world();
      const bool lobbied =
          nanommo::Lands()[land].battle && world.battle().lobby() > 0;
      if (lobbied != lobby.has_value()) {
        if (lobbied) {
          lobby.emplace(content->campus, *terrain);
        } else {
          lobby.reset();
        }
        prediction.set_built(lobby ? lobby->built() : nanommo::Built{});
      }
      // A world's parts fill in its snapshot, whichever frame each comes in.
      interpolation.Add(world, GetTime());
      // Each world from the server puts us where it has us, after the keys it
      // applied, and walks us again through those it hasn't yet.
      if (world.sent() != corrected_at) {
        corrected_at = world.sent();
        for (const nanommo::protocol::Player& player : world.players()) {
          if (player.id() == world.you()) {
            prediction.Correct(*terrain, player.x(), player.z(), world.acked(),
                               kInputTick);
          }
        }
      }
      prediction.Settle(GetFrameTime());
      // The camera follows us, which would make the world jump with each tick
      // if we were drawn where the last one left us.
      const bool steered = world.steered();
      prediction.Lead(*terrain, steered ? 0.0f : keys.x,
                      steered ? 0.0f : keys.z, keys_run, input_clock);
      std::vector<nanommo::Figure> figures = animator.Update(
          nanommo::Predicted(interpolation.Shown(world, GetTime()), prediction,
                             keys.x, keys.z, keys_run),
          GetFrameTime());
      // Ourselves where the prediction has us, as the interpolation draws the
      // others a moment ago.
      for (nanommo::Figure& figure : figures) {
        if (figure.you && prediction.placed()) {
          figure.position.x = prediction.shown_x();
          figure.position.z = prediction.shown_z();
        }
      }
      for (nanommo::Figure& figure : figures) {
        figure.position.y =
            lobby && lobby->Inside(figure.position.x, figure.position.z)
                ? lobby->floor()
                : terrain->Height(figure.position.x, figure.position.z);
      }
      const auto you = std::ranges::find_if(figures, &nanommo::Figure::you);
      dead = you != figures.end() && you->to == nanommo::protocol::MOTION_DEAD;
      if (you != figures.end() && nanommo::Lands()[land].battle) {
        rival_of = you->faction;
      }
      if (you != figures.end()) {
        camera.Update(you->position, nanommo::CameraTurn(GetFrameTime()),
                      nanommo::CameraTilt(), nanommo::CameraZoom(), *terrain);
        renderer.set_camera(camera.camera());
      }
      const Vector3 here =
          you != figures.end() ? you->position : Vector3{0.0f, 0.0f, 0.0f};
      if (destination) {
        walking_for += GetFrameTime();
        const bool there = std::hypot(here.x - destination->x,
                                      here.z - destination->z) < kThere;
        const bool stopped = walking_for > kSetOff && you != figures.end() &&
                             you->to == nanommo::protocol::MOTION_IDLE;
        if (there || stopped || dead) {
          destination.reset();
        }
      }
      for (const nanommo::protocol::Event& event : connection->TakeEvents()) {
        combat_text.Add(event, world.you());
        if (event.kind() == nanommo::protocol::EVENT_HIT) {
          renderer.Struck(event.monster(), event.player());
        }
      }
      combat_text.Update(GetFrameTime());
      nanommo::MarkQuestGivers(figures, *content, connection->quests());
      // The monster we picked, while it's alive and near enough to be sent.
      if (std::ranges::none_of(figures, [target](const nanommo::Figure& f) {
            return f.monster && f.id == target &&
                   f.to != nanommo::protocol::MOTION_DEAD;
          })) {
        target = 0;
      }
      // And the player, while we're duelling them, or they're alive in the
      // guild at war with ours, or a rival in Campus Martius.
      const nanommo::protocol::Duel& duel = connection->duel();
      const uint32_t opponent = duel.state() == nanommo::protocol::DUEL_FIGHTING
                                    ? duel.opponent_id()
                                    : 0;
      const std::string enemy = connection->guild().war().enemy();
      if (target_player != opponent &&
          std::ranges::none_of(figures, [&](const nanommo::Figure& f) {
            return f.id == target_player &&
                   nanommo::Enemy(f, enemy, rival_of) &&
                   f.to != nanommo::protocol::MOTION_DEAD;
          })) {
        target_player = 0;
      }
      renderer.set_figures(std::move(figures));
      // Campus Martius has no gates, and its standards change colour as
      // they're taken, so they're built again from the world each frame.
      if (lobby) {
        renderer.set_cubes(lobby->cubes());
      } else if (nanommo::Lands()[land].battle) {
        standards = nanommo::Banners(content->campus, world.battle(),
                                     content->factions);
        renderer.set_cubes(nanommo::StandardCubes(*terrain, standards));
      }
      renderer.set_ground(
          nanommo::GroundCubes(world, content->items, *terrain));
      // The sky the server sent, as much of it as the player wants.
      renderer.set_sky(world.sky(), {.day_night = settings.graphics.day_night,
                                     .weather = settings.graphics.weather});
      renderer.Animate(GetFrameTime());
      // We hear from where we stand, with the camera's right to our right.
      if (soundboard) {
        const Camera3D& eye = camera.camera();
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(
            Vector3Subtract(eye.target, eye.position), eye.up));
        std::map<uint64_t, nanommo::Gait> gaits;
        std::map<uint64_t, const nanommo::Figure*> walking;
        for (const nanommo::Figure& figure : renderer.figures()) {
          if (const std::optional<nanommo::Gait> gait =
                  renderer.GaitOf(figure)) {
            gaits[nanommo::Who(figure)] = *gait;
            walking[nanommo::Who(figure)] = &figure;
          }
        }
        for (const uint64_t who : footsteps.Update(gaits)) {
          const Vector3& at = walking.at(who)->position;
          soundboard->Step(nanommo::GroundAt(*terrain, land, at.x, at.z),
                           nanommo::Hear(at, here, right));
        }
        for (const nanommo::Figure& figure : casts.Update(renderer.figures())) {
          soundboard->Skill(figure.to_skill,
                            figure.target != 0 || figure.target_player != 0,
                            nanommo::Hear(figure.position, here, right));
        }
        // By the sea, if there's water a few steps from us, which the rain
        // falls on.
        bool by_water = false;
        for (const auto& [dx, dz] : {std::pair{0.0f, 0.0f},
                                     {8.0f, 0.0f},
                                     {-8.0f, 0.0f},
                                     {0.0f, 8.0f},
                                     {0.0f, -8.0f}}) {
          by_water = by_water || terrain->Height(here.x + dx, here.z + dz) <
                                     nanommo::Terrain::kSeaLevel;
        }
        nanommo::protocol::Sky sky = world.sky();
        if (!settings.graphics.day_night) {
          sky.set_day(0.5f);
        }
        hearing =
            nanommo::HearingOf(land, sky, by_water, settings.graphics.weather);
        hearing.fire = std::max(hearing.fire,
                                nanommo::Crackle(renderer.campfires(), here,
                                                 renderer.weather().wetness()));
        for (const nanommo::Bolt& bolt : renderer.weather().TakeBolts()) {
          if (ambience) {
            ambience->Thunder(Vector3Distance(bolt.at, here),
                              nanommo::Hear(bolt.at, here, right).pan);
          }
        }
      }
      // A click on an NPC opens their window, on a monster or a foe (a duel, a
      // war or Campus Martius) picks it, and on neither drops the pick. The
      // cursor shows which, and a tap is the click on touch.
      if (const std::optional<Vector2> pointer = nanommo::PointerPosition();
          pointer && !dead) {
        const Ray ray = GetScreenToWorldRay(*pointer, camera.camera());
        const nanommo::Figure* npc =
            nanommo::PickNpc(renderer.figures(), ray, here);
        const nanommo::Figure* monster =
            npc == nullptr ? nanommo::PickMonster(renderer.figures(), ray,
                                                  opponent, enemy, rival_of)
                           : nullptr;
        const std::optional<std::size_t> item =
            npc == nullptr && monster == nullptr
                ? nanommo::PickCube(renderer.ground(), ray, here)
                : std::nullopt;
        if (npc != nullptr) {
          pointing = nanommo::Pointing::kNpc;
        } else if (monster != nullptr) {
          pointing = nanommo::Pointing::kMonster;
        } else if (item) {
          pointing = nanommo::Pointing::kItem;
          pointed_item = world.ground(static_cast<int>(*item));
        }
        if (const nanommo::Figure* anyone =
                nanommo::PickAnyone(renderer.figures(), ray)) {
          pointed = nanommo::Who(*anyone);
        }
        if (nanommo::ClickedWorld()) {
          const std::optional<Vector3> water =
              npc == nullptr && monster == nullptr && !pointed_item &&
                      nanommo::RodReach(content->items,
                                        connection->inventory()) > 0.0f
                  ? nanommo::PickWater(*terrain, ray)
                  : std::nullopt;
          const bool fishing = std::ranges::any_of(
              world.players(), [&world](const nanommo::protocol::Player& p) {
                return p.id() == world.you() && p.has_fishing();
              });
          if (pointed_item) {
            pick_up = pointed_item->id();
          } else if (water) {
            nanommo::protocol::Input fish = sent;
            if (fishing) {
              fish.mutable_fish()->set_reel(true);
            } else {
              fish.mutable_fish()->mutable_cast()->set_x(water->x);
              fish.mutable_fish()->mutable_cast()->set_z(water->z);
            }
            connection->Send(fish);
          } else if (npc == nullptr) {
            // A tap on the ground walks there, so on a touch screen it keeps
            // what's picked.
            if (monster != nullptr || !nanommo::TouchScreen()) {
              const bool player = monster != nullptr && !monster->monster;
              target = monster != nullptr && !player ? monster->id : 0;
              target_player = player ? monster->id : 0;
            }
          } else if (npc->talks) {
            talk_window.Open(npc->id, npc->name);
          } else if (npc->faction != 0) {
            herald_window.Open(npc->id, npc->name, npc->faction);
          } else if (!npc->quests.empty()) {
            quest_window.Open(npc->id, npc->kind, npc->name, npc->quests);
          } else {
            trainer_window.Open(npc->id, npc->name, npc->teaches);
          }
        }
        // A double click on the ground, or a tap, walks there, around what's
        // in the way.
        if (npc == nullptr && monster == nullptr && !pointed_item &&
            nanommo::WalkHere()) {
          if (const std::optional<Vector3> ground =
                  nanommo::PickGround(*terrain, ray);
              ground && terrain->Walkable(ground->x, ground->z)) {
            walk_to(ground->x, ground->z);
          }
        }
      }
      // Escape closes what's on top, then lets go of the monster picked, and
      // then opens the menu.
      if (escape && !nanommo::Typing()) {
        if (menu.settings_open()) {
          menu.CloseSettings();
        } else if (menu.open()) {
          menu.Close();
        } else if (map_open) {
          map_open = false;
        } else if (*help_window.mutable_visible()) {
          help_window.Toggle();
        } else if (quest_log.visible()) {
          quest_log.Toggle();
        } else if (design_window.open()) {
          design_window.Close();
        } else if (talk_window.open() || trainer_window.open() ||
                   quest_window.open() || herald_window.open()) {
          talk_window.Close();
          trainer_window.Close();
          quest_window.Close();
          herald_window.Close();
        } else if (bag_window.visible()) {
          bag_window.Toggle();
        } else if (craft_window.visible()) {
          craft_window.Toggle();
        } else if (guild_window.visible()) {
          guild_window.Toggle();
        } else if (*character_screen.mutable_visible()) {
          character_screen.Toggle();
        } else if (target != 0 || target_player != 0) {
          target = 0;
          target_player = 0;
        } else {
          menu.Toggle();
        }
      }
      if (IsKeyPressed(KEY_M) && !nanommo::Typing()) {
        map_open = !map_open;
      }
      renderer.set_target(target, target_player);
      renderer.set_destination(destination);
      // A duel's flag, from its countdown on.
      std::optional<Vector3> flag;
      if (duel.has_flag()) {
        const float x = duel.flag().x();
        const float z = duel.flag().z();
        flag = Vector3{x, terrain->Height(x, z), z};
      }
      renderer.set_flag(flag);
      // The monsters' skills on their way, each where it was aimed.
      telegraphs.Update(world, GetFrameTime(), rival_of);
      renderer.set_telegraphs(telegraphs.shown());
      if (IsKeyPressed(KEY_C) && !nanommo::Typing()) {
        character_screen.Toggle();
      }
      if (IsKeyPressed(KEY_I) && !nanommo::Typing()) {
        bag_window.Toggle();
      }
      if (IsKeyPressed(KEY_G) && !nanommo::Typing()) {
        guild_window.Toggle();
      }
      if (IsKeyPressed(KEY_K) && !nanommo::Typing()) {
        craft_window.Toggle();
      }
      if (IsKeyPressed(KEY_H) && !nanommo::Typing()) {
        help_window.Toggle();
      }
      if (IsKeyPressed(KEY_T) && !nanommo::Typing()) {
        quest_log.Toggle();
      }
      if (IsKeyPressed(KEY_O) && !nanommo::Typing()) {
        if (menu.settings_open()) {
          menu.CloseSettings();
        } else {
          menu.OpenSettings();
        }
      }
      character_screen.Render(renderer);
      player_frame.Render(renderer);
      item_previews.Render(renderer);
    } else if (!entering) {
      // The character picked on the login screen, drawn before the frame.
      login_screen.Render(renderer);
    }

    // Before the frame is drawn, so that the frame we're back in is the dark
    // one, which hides our jump to the middle.
    death_screen.Update(GetFrameTime(), dead);

    // The world goes into a frame of its own, which the screen gets from there.
    if (in_world) {
      renderer.set_cel_shading(settings.graphics.cel_shading);
      renderer.set_shadows(settings.graphics.shadows);
      renderer.set_clear(loading.clear());
      post.Begin(settings.graphics);
      renderer.Draw();
      post.End();
    }
    BeginDrawing();
    if (in_world) {
      post.Draw();
    } else {
      renderer.Clear();
    }
    gui.Begin(settings.ui.scale);
    if (in_world) {
      if (layout.touch) {
        nanommo::DrawStick(nanommo::TouchFingers(), layout.controls);
      }
      nanommo::DrawNameplates(renderer.figures(), renderer.camera(),
                              telegraphs.shown(),
                              connection->guild().war().enemy(), rival_of,
                              {.settings = settings.ui.nameplates,
                               .pointed = pointed,
                               .target = target,
                               .target_player = target_player});
      nanommo::DrawCombatText(combat_text, renderer.figures(),
                              renderer.camera());
      if (pointed_item) {
        if (const auto item =
                content->items.by_id.find(pointed_item->stack().item());
            item != content->items.by_id.end()) {
          ImGui::SetTooltip(
              "%s", nanommo::NameOf(item->second,
                                    nanommo::CountOf(pointed_item->stack()))
                        .c_str());
        }
      }
      // Over the nameplates, and under the windows.
      if (death_screen.Build(dead, connection->world().respawn())) {
        nanommo::protocol::Input respawn = sent;
        respawn.set_respawn(true);
        connection->Send(respawn);
      }
      if (layout.compass_shown) {
        nanommo::DrawCompass(
            nanommo::Heading(renderer.camera()),
            nanommo::CompassMarks(renderer.figures(), land, target, destination,
                                  standards),
            layout.compass);
      }
      if (player_frame.Draw(renderer.figures(), connection->world(),
                            layout.player_frame.min)) {
        character_screen.Toggle();
      }
      // A touch screen has no Escape, so a tap on the target's frame lets go
      // of it.
      if (nanommo::DrawTargetFrame(renderer.figures(), target, target_player,
                                   layout.target_frame.min) &&
          layout.touch) {
        target = 0;
        target_player = 0;
      }
      // In Campus Martius on a computer, a boss's bar goes under the board,
      // where it would go elsewhere. On a touch screen the board's at the top.
      float bar = 0.0f;
      if (board) {
        bar = nanommo::DrawBattleBoard(connection->world().battle(), *content,
                                       layout.board);
      }
      if (const nanommo::Figure* boss =
              nanommo::ShownBoss(renderer.figures(), target)) {
        nanommo::DrawBossBar(*boss, content->monsters, layout.boss_bar,
                             layout.touch ? 0.0f : bar);
      }
      // With the skills the player's designed, once they know them.
      if (hotbar.Know(content->skills, connection->world())) {
        hotbar.Arrange(settings.ui.hotbar);
      }
      // Along the bottom on a computer, and round the attack button on a
      // touch screen.
      if (const std::optional<uint32_t> skill =
              layout.touch
                  ? hotbar.BuildArcs(renderer.figures(), connection->world(),
                                     target, target_player, layout.controls)
                  : hotbar.Build(renderer.figures(), connection->world(),
                                 target, target_player, layout.hotbar)) {
        nanommo::protocol::Input use = sent;
        use.set_skill(*skill);
        connection->Send(use);
        destination.reset();
      }
      if (hotbar.TakeRearranged()) {
        settings.ui.hotbar = hotbar.Order();
      }
      if (settings.ui.minimap &&
          land_map.DrawMinimap(
              renderer.figures(), target, destination,
              nanommo::Heading(renderer.camera()),
              settings.ui.minimap_turns ? nanommo::MinimapTurn::kWithCamera
                                        : nanommo::MinimapTurn::kNorthUp,
              layout.minimap.min, layout.minimap_radius, standards)) {
        map_open = !map_open;
      }
      // Without the minimap, what goes under it goes up into the corner.
      const float under =
          settings.ui.minimap ? land_map.minimap_bottom() : 0.0f;
      const float right = layout.minimap.max.x - nanommo::Ui(6.0f);
      // A touch screen has room for the first quest, under the buttons,
      // while the chat's closed.
      if (!layout.touch) {
        if (nanommo::DrawQuestTracker(*content, connection->quests(),
                                      {right, under}, false)) {
          quest_log.Open();
        }
      } else if (!chat_window.open() &&
                 nanommo::DrawQuestTracker(*content, connection->quests(),
                                           layout.quests, true)) {
        quest_log.Open();
      }
      // Tab shows the map for as long as it's held, unless M left it open.
      bool map_held = IsKeyDown(KEY_TAB) && !nanommo::Typing();
      if (const std::optional<nanommo::Place> place =
              land_map.DrawMap(renderer.figures(), target, destination,
                               nanommo::Heading(renderer.camera()),
                               map_open ? &map_open : &map_held, standards);
          place && terrain->Walkable(place->x, place->z)) {
        walk_to(place->x, place->z);
      }
      // On a computer the game's events have a window of their own while it's
      // open, and the chat shows them otherwise.
      const bool events_apart = settings.ui.events && !layout.touch;
      if (events_apart) {
        nanommo::BuildEvents(connection->chat(), *content, layout.events,
                             &settings.ui.events);
      }
      chat_window.set_events(!events_apart);
      chat_window.set_game_master(connection->world().has_game_master());
      if (const std::optional<std::string> line = chat_window.Build(
              connection->chat(), *content, layout.chat, layout.chat_button)) {
        // With what we sent last, so that we keep moving as we were.
        nanommo::protocol::Input say = sent;
        if (const std::optional<std::string> to_guild =
                nanommo::GuildLine(*line)) {
          say.mutable_guild()->set_say(*to_guild);
        } else if (const std::optional<std::string> trader =
                       nanommo::TradeName(*line)) {
          say.mutable_trade()->set_ask(*trader);
        } else if (const std::optional<std::string> war =
                       nanommo::WarName(*line)) {
          say.mutable_guild()->set_war(*war);
        } else if (std::optional<nanommo::protocol::DuelAction> duel =
                       nanommo::DuelLine(*line)) {
          *say.mutable_duel() = *std::move(duel);
        } else if (std::optional<nanommo::protocol::Report> report =
                       nanommo::ReportLine(*line)) {
          *say.mutable_report() = *std::move(report);
        } else if (!connection->world().has_game_master() ||
                   !nanommo::GameMasterLine(*line, say)) {
          // A command the game doesn't know brings up the ones it does, and
          // stays out of the chat.
          if (line->starts_with('/')) {
            chat_window.ShowHelp();
          } else {
            say.set_say(*line);
          }
        }
        connection->Send(say);
      }
      if (const std::optional<nanommo::protocol::Talk> talk =
              talk_window.Build(renderer.figures())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_talk() = *talk;
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::Learn> learn =
              trainer_window.Build(renderer.figures(), connection->world())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_learn() = *learn;
        connection->Send(ask);
      }
      if (chat_window.TakeDesign()) {
        design_window.Open();
      }
      if (const std::optional<nanommo::protocol::Design> design =
              design_window.Build(renderer.figures())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_design() = *design;
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::Input> herald =
              herald_window.Build(renderer.figures(),
                                  connection->world().battle(),
                                  static_cast<int64_t>(std::time(nullptr)))) {
        nanommo::protocol::Input ask = sent;
        ask.MergeFrom(*herald);
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::Input> quest =
              quest_window.Build(renderer.figures(), connection->quests())) {
        nanommo::protocol::Input ask = sent;
        ask.MergeFrom(*quest);
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::Input> given_up =
              quest_log.Build(connection->quests())) {
        nanommo::protocol::Input ask = sent;
        ask.MergeFrom(*given_up);
        connection->Send(ask);
      }
      // What the player does with their items, in either window, goes with
      // what we sent last, like a line of chat.
      // The bag as it'll be, with what we've just done in it already.
      const nanommo::protocol::Inventory bag =
          predicted_bag.Shown(connection->inventory(), GetFrameTime());
      std::optional<nanommo::protocol::ItemAction> item =
          character_screen.Build(renderer.figures(), connection->world(), bag);
      // A trade that opens opens the bag too, to drag what's offered from.
      if (!connection->trade().partner().empty() && !trading) {
        *bag_window.mutable_visible() = true;
      }
      trading = !connection->trade().partner().empty();
      if (std::optional<nanommo::protocol::ItemAction> in_bag =
              bag_window.Build(bag, connection->trade().yours())) {
        item = std::move(in_bag);
      }
      if (pick_up != 0 && !item) {
        item.emplace().set_pick_up(pick_up);
      }
      if (item) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_item() = *item;
        connection->Send(ask);
        predicted_bag.Act(bag, *item);
      }
      if (const std::optional<nanommo::protocol::CraftAction> craft =
              craft_window.Build(bag, connection->quests(),
                                 connection->world().crafting())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_craft() = *craft;
        connection->Send(ask);
      }
      if (std::optional<nanommo::protocol::GuildInvite> invite =
              connection->TakeInvite()) {
        guild_window.Invited(*std::move(invite));
      }
      if (const std::optional<nanommo::protocol::GuildAction> guild =
              guild_window.Build(connection->guild(),
                                 connection->world().you())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_guild() = *guild;
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::TradeAction> trade =
              trade_window.Build(connection->trade())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_trade() = *trade;
        connection->Send(ask);
      }
      if (const std::optional<nanommo::protocol::DuelAction> answer =
              duel_window.Build(connection->duel())) {
        nanommo::protocol::Input ask = sent;
        *ask.mutable_duel() = *answer;
        connection->Send(ask);
      }
      help_window.Build();
      const nanommo::OpenWindows windows{
          .character = character_screen.mutable_visible(),
          .bag = bag_window.mutable_visible(),
          .quests = quest_log.mutable_visible(),
          .guild = guild_window.mutable_visible(),
          .crafting = craft_window.mutable_visible(),
          .map = &map_open,
          .help = help_window.mutable_visible()};
      menu.BuildButtons(windows, layout.buttons);
      bool reset_hotbar = false;
      switch (menu.Build(settings, &reset_hotbar, windows)) {
        case nanommo::Menu::Choice::kLogOut:
          connection.reset();
          next.reset();
          offline = started_offline;
          break;
        case nanommo::Menu::Choice::kQuit:
          window->Close();
          break;
        case nanommo::Menu::Choice::kNothing:
          break;
      }
      if (reset_hotbar) {
        hotbar = nanommo::Hotbar(content->skills);
      }
    } else if (!connection && !entering && !offline) {
      login_screen.set_server_note(nanommo::ServerNote(login_screen.server()));
      login_screen.set_connecting(connecting);
      std::optional<nanommo::protocol::LoginRequest> request =
          login_screen.Build();
      offline = login_screen.TakeOffline();
      // The login that waited goes on once the player trusts the authority
      // they compared, which replaces one trusted before, with servers made
      // again to check with it.
      absl::Status answered;
      switch (login_screen.TakeAnswer()) {
        case nanommo::LoginScreen::Answer::kTrust:
          if (waiting) {
            answered = nanommo::TrustServerAuthority(waiting->address,
                                                     waiting->learned);
            servers.reset();
            request = std::move(waiting->request);
          }
          waiting.reset();
          break;
        case nanommo::LoginScreen::Answer::kCancel:
          waiting.reset();
          break;
        case nanommo::LoginScreen::Answer::kNone:
          break;
      }
      if (!answered.ok()) {
        request.reset();
        login_screen.ShowError(std::string(answered.message()));
      }
      if (request && !connecting) {
        struct Asked {
          std::shared_ptr<nanommo::Servers> servers;
          absl::Status made;
          absl::StatusOr<nanommo::protocol::LoginReply> reply;
          std::optional<absl::StatusOr<nanommo::ServerAuthority>> met;
          std::optional<nanommo::SavedAuthority> trusted;
        };
        const std::string address = login_screen.server();
        connecting = true;
        queue.Start(
            [servers = address == servers_at ? servers : nullptr, address,
             udp = args.udp, request = *request] {
              Asked asked;
              asked.servers = servers;
              // The servers are made again for another address, and an
              // address that isn't one is the player's to put right.
              if (!asked.servers) {
                absl::StatusOr<std::unique_ptr<nanommo::Servers>> created =
                    nanommo::Servers::Create(address, udp);
                if (absl::IsNotFound(created.status()) ||
                    absl::IsDataLoss(created.status())) {
                  // A server the client hasn't met, or one whose saved
                  // authority holds no certificate, which the player is asked
                  // about again.
                  asked.met = nanommo::LearnServerAuthority(address);
                  asked.trusted = nanommo::TrustedFor(address);
                  return asked;
                }
                if (!created.ok()) {
                  asked.made = created.status();
                  return asked;
                }
                asked.servers = *std::move(created);
              }
              asked.reply = asked.servers->Ask(request);
              if (absl::IsUnauthenticated(asked.reply.status())) {
                asked.trusted = nanommo::TrustedFor(address);
              }
              // Another authority than the one the player trusted, which is
              // theirs to decide on, with the server's owner.
              if (asked.trusted) {
                asked.met = nanommo::LearnServerAuthority(address);
              }
              return asked;
            },
            [&connecting, &servers, &servers_at, &waiting, &login_screen,
             &settings, &entering, &world_name, &loading, address,
             request = *request](Asked asked) {
              connecting = false;
              servers = std::move(asked.servers);
              servers_at = address;
              // The authority the server at the address sends now, for the
              // player to compare with what its owner hands out, beside the
              // one they trusted before, if there's one, while the login
              // waits.
              if (asked.met) {
                if (!asked.met->ok()) {
                  login_screen.ShowError(absl::Substitute(
                      nanommo::Tr("Couldn't reach the server: $0"),
                      asked.met->status().message()));
                  return;
                }
                if (asked.trusted) {
                  login_screen.ShowChanged(address, asked.trusted->day,
                                           asked.trusted->fingerprint,
                                           (*asked.met)->fingerprint);
                } else {
                  login_screen.AskTrust(address, (*asked.met)->fingerprint);
                }
                waiting = PendingLogin{.request = request,
                                       .address = address,
                                       .learned = **std::move(asked.met)};
              } else if (!asked.made.ok()) {
                login_screen.ShowError(
                    absl::IsInvalidArgument(asked.made)
                        ? std::string(asked.made.message())
                        : absl::Substitute(
                              nanommo::Tr("Couldn't reach the server: $0"),
                              asked.made.message()));
              } else if (!asked.reply.ok()) {
                login_screen.ShowError(absl::Substitute(
                    nanommo::Tr("Couldn't reach the server: $0"),
                    asked.reply.status().message()));
              } else {
                // The Server row starts with the address of the last login
                // that succeeded, once the settings are saved.
                if (!request.username().empty() && asked.reply->ok()) {
                  settings.servers.last = servers_at;
                }
                // A token for the character picked: into its world, behind
                // the loading screen. Anything else, the screen shows.
                const std::optional<nanommo::protocol::WorldListing>& world =
                    login_screen.world();
                if (request.enter() && asked.reply->ok() && world) {
                  entering = asked.reply->token();
                  world_name = world->name();
                  loading.Cover();
                } else {
                  login_screen.Show(*asked.reply);
                }
              }
            });
      }
    }
    // Offline, there's nothing to log in to, so we go straight in, and
    // logging out starts a world afresh.
    if (offline && !connection && !entering) {
      entering = "offline";
      world_name = nanommo::Tr("Offline");
      loading.Cover();
    }
    // Back on the login screen, there's nothing to cover.
    if (!connection && !entering) {
      loading = nanommo::Loading();
    }
    // While our world hasn't come, we're entering it; once it has, the
    // screen says which land it's in, in that land's sky.
    if (connection && connection->world().you() != 0) {
      const uint32_t shown = connection->world().land();
      const int arriving =
          shown < nanommo::Lands().size() ? static_cast<int>(shown) : 0;
      nanommo::DrawLoadingScreen(
          loading.cover(), nanommo::LookOf(arriving).atmosphere.sky,
          absl::Substitute(nanommo::Tr("The $0"),
                           nanommo::LandName(nanommo::Lands()[arriving].name)),
          world_name);
    } else {
      nanommo::DrawLoadingScreen(loading.cover(),
                                 nanommo::LookOf(land).atmosphere.sky,
                                 world_name, nanommo::Tr("Entering the world"));
    }
    nanommo::UpdateCursor(pointing);
    // Once a slider lets go, so that a drag across one writes once.
    if (settings != saved && !ImGui::IsAnyItemActive()) {
      if (const absl::Status written =
              nanommo::SaveSettings(settings_path, settings);
          !written.ok()) {
        std::cerr << "nanommo client: " << written << "\n";
      }
      saved = settings;
    }
    // The bar a text field types through goes over the HUD.
    nanommo::DrawTyping();
    // Held upright, a phone gets a card asking for it on its side.
    if (layout.portrait) {
      nanommo::DrawSideways(static_cast<float>(GetTime()));
    }
    gui.End();
    EndDrawing();
    loading.Update(GetFrameTime());

    if (music) {
      switch (jukebox.Update(GetFrameTime(), in_world, music->playing())) {
        case nanommo::Jukebox::Cue::kStart:
          music->Play();
          break;
        case nanommo::Jukebox::Cue::kStop:
          music->Stop();
          break;
        case nanommo::Jukebox::Cue::kNothing:
          break;
      }
      music->SetVolume(nanommo::Gain(settings.sound.music) * jukebox.volume());
      music->Update();
    }
    // Out of the world, it fades to quiet.
    if (ambience_stream) {
      if (!in_world) {
        hearing = nanommo::Hearing();
      }
      ambience_stream->SetVolume(nanommo::Gain(settings.sound.effects));
      ambience_stream->Feed([&](std::span<float> left, std::span<float> right) {
        ambience->Fill(left, right, hearing);
      });
    }
    if (soundboard) {
      soundboard->set_volume(nanommo::Gain(settings.sound.effects));
      switch (passage.Update(loading.covering(), in_world)) {
        case nanommo::Passage::Cue::kDeparture:
          soundboard->Departure();
          break;
        case nanommo::Passage::Cue::kArrival:
          soundboard->Arrival(land);
          break;
        case nanommo::Passage::Cue::kNothing:
          break;
      }
    }
    // The master volume covers each sound the game makes.
    if (audio) {
      SetMasterVolume(
          settings.sound.muted ? 0.0f : nanommo::Gain(settings.sound.master));
    }
  }
  return 0;
}
