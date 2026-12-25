#include "tools/cinema/shoot.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/strings/str_cat.h"

#include "client/figures/animator.h"
#include "client/render/camera.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/daylight.h"
#include "client/scenery/fireworks.h"
#include "client/scenery/lobby.h"
#include "common/terrain/blight.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/lands.h"
#include "tools/cinema/film.h"
#include "tools/cinema/soundtrack.h"

namespace nanommo::cinema {

namespace {

int DeckAt(const Terrain& terrain, float x, float z) {
  if (terrain.RoomWith(x, z, HouseRoom::kWall) >= 0) {
    return HouseRoom::kStorey;
  }
  return std::ranges::any_of(terrain.bridges(),
                             [&](const Bridge& bridge) {
                               return bridge.Away(x, z, 0.0f) == 0.0f;
                             })
             ? Bridge::kStorey
             : 0;
}

std::vector<Blighted> PatchesAt(const Shot& shot, float now) {
  std::vector<Blighted> patches;
  for (const Patch& patch : shot.patches()) {
    const float lasts = patch.spread_at() - patch.spreads_at();
    patches.push_back(
        {.id = static_cast<uint32_t>(patches.size()) + 1,
         .x = patch.at().x(),
         .z = patch.at().z(),
         .radius = patch.radius(),
         .grown = lasts > 0.0f ? std::clamp((now - patch.spreads_at()) / lasts,
                                            0.0f, 1.0f)
                               : 1.0f,
         .fog = patch.fog()});
  }
  return patches;
}

void PutOnDecks(const Shot& shot, const Terrain& terrain,
                protocol::World& world) {
  for (int k = 0; k < world.players_size(); ++k) {
    protocol::Player& player = *world.mutable_players(k);
    if (!shot.players(k).wades()) {
      player.set_storey(DeckAt(terrain, player.drawn_x(), player.drawn_z()));
    }
  }
  for (protocol::Monster& monster : *world.mutable_monsters()) {
    monster.set_storey(DeckAt(terrain, monster.drawn_x(), monster.drawn_z()));
  }
}

// What a shot changes of the land's atmosphere.
void Adjust(const Sky& given, Atmosphere& sky) {
  if (given.fog_near() > 0.0f) {
    sky.fog_near = given.fog_near();
  }
  if (given.fog_far() > 0.0f) {
    sky.fog_far = given.fog_far();
  }
  if (given.has_sun()) {
    sky.sun = {given.sun().x(), given.sun().y(), given.sun().z()};
  }
  if (given.light() > 0.0f) {
    for (float& c : sky.sunlight) {
      c *= given.light();
    }
    for (float& c : sky.ambient) {
      c *= given.light();
    }
  }
  if (given.has_cloudiness()) {
    sky.cloudiness = given.cloudiness();
  }
}

protocol::Sky SkyAt(const Shot& shot, protocol::Weather weather, float now) {
  const Sky& given = shot.sky();
  protocol::Sky sky;
  const float day = given.has_day() ? given.day() : 0.5f;
  sky.set_day(std::fmod(day + given.days() * now, 1.0f));
  sky.set_weather(weather);
  const float share = std::clamp(now / shot.seconds(), 0.0f, 1.0f);
  sky.set_strength(given.has_strength_to()
                       ? Lerp(given.strength(), given.strength_to(), share)
                       : given.strength());
  const bool gale =
      weather == protocol::WEATHER_STORM || weather == protocol::WEATHER_FIRE;
  sky.set_wind_x(given.has_wind_x() ? given.wind_x() : gale ? 5.0f : 1.2f);
  sky.set_wind_z(given.has_wind_z() ? given.wind_z() : gale ? 2.0f : 0.5f);
  return sky;
}

// Launches the shot's fireworks as their time comes.
class Pyrotechnician {
 public:
  Pyrotechnician(const Shot& shot, const Terrain& terrain)
      : shot_(shot), terrain_(terrain), lit_(shot.fireworks_size(), false) {}

  void Update(float game, Vector3 eye, Fireworks& fireworks) {
    for (int i = 0; i < shot_.fireworks_size(); ++i) {
      const Firework& firework = shot_.fireworks(i);
      const float since =
          game - firework.bursts() + fireworks.Find(firework.kind())->climbs();
      if (!lit_[i] && since >= 0.0f) {
        lit_[i] = true;
        fireworks.Launch(RocketOf(i, since, eye));
      }
    }
  }

 private:
  Rocket RocketOf(int i, float age, Vector3 eye) const {
    const Firework& firework = shot_.fireworks(i);
    Rocket rocket{.kind = firework.kind(),
                  .burst = Place(firework.at(), terrain_),
                  .size = firework.size() > 0.0f ? firework.size() : 1.0f,
                  .seed = static_cast<uint32_t>(i) + 1,
                  .age = age};
    Point below = firework.at();
    below.set_up(0.0f);
    rocket.from =
        Place(firework.has_from() ? firework.from() : below, terrain_);
    rocket.yaw = firework.has_yaw() ? firework.yaw() * DEG2RAD
                                    : std::atan2(eye.x - rocket.burst.x,
                                                 eye.z - rocket.burst.z);
    for (const uint32_t color : firework.colors()) {
      rocket.colors.push_back(GetColor(color));
    }
    return rocket;
  }

  const Shot& shot_;
  const Terrain& terrain_;
  std::vector<bool> lit_;
};

// Encodes frames with ffmpeg, which reads them from a pipe.
class Encoder {
 public:
  Encoder(std::string name, const Options& options)
      : name_(std::move(name)),
        bytes_(static_cast<std::size_t>(options.width) * options.height * 4) {
    const std::string encode = absl::StrCat(
        "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s ",
        options.width, "x", options.height, " -r ", options.fps,
        " -i - -vf vflip -c:v libx264 -preset fast -crf 14 -pix_fmt yuv420p ",
        name_, ".video.mp4");
#if defined(_WIN32)
    // Text mode on Windows would expand \n in the frames to \r\n.
    pipe_ = _popen(encode.c_str(), "wb");
#else
    pipe_ = popen(encode.c_str(), "w");
#endif
  }
  ~Encoder() { Close(); }

  Encoder(const Encoder&) = delete;
  Encoder& operator=(const Encoder&) = delete;

  bool open() const { return pipe_ != nullptr; }

  // Bottom row first, as OpenGL has it.
  void Add(const Image& frame) { fwrite(frame.data, 1, bytes_, pipe_); }

  // Joins the frames with the sound of a WAV file.
  absl::Status Finish(const std::string& sound) {
    Close();
    const std::string mux =
        absl::StrCat("ffmpeg -loglevel error -y -i ", name_, ".video.mp4 -i ",
                     sound, " -c:v copy -c:a aac -b:a 256k -shortest ", name_,
                     ".mp4 && rm ", name_, ".video.mp4");
    return std::system(mux.c_str()) == 0
               ? absl::OkStatus()
               : absl::InternalError(
                     absl::StrCat("couldn't add the sound to ", name_));
  }

 private:
  void Close() {
    if (pipe_ == nullptr) {
      return;
    }
#if defined(_WIN32)
    _pclose(pipe_);
#else
    pclose(pipe_);
#endif
    pipe_ = nullptr;
  }

  std::string name_;
  std::size_t bytes_;
  FILE* pipe_ = nullptr;
};

// The land, the figures and the camera of a shot, frame by frame.
class Scene {
 public:
  Scene(const Shot& shot, const Content& content, const Options& options)
      : shot_(shot),
        content_(content),
        options_(options),
        land_(LandOf(shot)),
        terrain_(TerrainOf(content.world, land_)),
        renderer_(content),
        animator_(content),
        picture_(LoadRenderTexture(options.width, options.height)),
        clock_(shot),
        stage_(shot, content),
        pyrotechnician_(shot, terrain_) {
    renderer_.set_terrain(terrain_, land_);
    renderer_.set_gates();
    renderer_.set_adjust([&shot](Atmosphere& sky) { Adjust(shot.sky(), sky); });
    // Same lightning in each render of the shot.
    renderer_.weather().set_seed(seed());
    if (shot.sky().has_wetness()) {
      renderer_.weather().set_wetness(shot.sky().wetness());
    }
  }
  ~Scene() { UnloadRenderTexture(picture_); }

  Scene(const Scene&) = delete;
  Scene& operator=(const Scene&) = delete;

  // Checks what the shot names, and builds its hall.
  absl::Status Prepare();

  // Moves the scene to the time of the clock.
  void Update();
  // Bottom row first. The caller unloads it.
  Image Draw();
  void Advance() { moved_ = clock_.Advance(1.0f / options_.fps); }

  uint32_t seed() const {
    return static_cast<uint32_t>(std::hash<std::string>()(shot_.id()));
  }
  int land() const { return land_; }
  const Terrain& terrain() const { return terrain_; }
  const Clock& clock() const { return clock_; }
  Renderer& renderer() { return renderer_; }
  // Game time that the last frame took.
  float moved() const { return moved_; }
  // Unset in a shot with the land's default sky.
  std::optional<protocol::Sky> sky() const {
    return shot_.sky().has_day() || !shot_.sky().weather().empty()
               ? std::optional(SkyAt(shot_, weather_, clock_.film()))
               : std::nullopt;
  }

 private:
  std::vector<Figure> Figures();
  // Moves the camera of the game on by a frame.
  void Follow(const std::vector<Figure>& figures);
  float HeightOf(const Figure& figure) const;
  void TouchTerminal();

  const Shot& shot_;
  const Content& content_;
  const Options& options_;
  int land_;
  Terrain terrain_;
  Renderer renderer_;
  std::optional<Lobby> lobby_;
  protocol::Weather weather_ = protocol::WEATHER_CLEAR;
  Animator animator_;
  PostProcess post_;
  RenderTexture2D picture_;
  Clock clock_;
  Stage stage_;
  Pyrotechnician pyrotechnician_;
  StandingGlass glass_;
  // Of a shot with `follow`.
  FollowCamera follows_;
  bool touched_ = false;
  float moved_ = 0.0f;
};

absl::Status Scene::Prepare() {
  const int terminals = content_.world.lands(land_).terminals_size();
  if (shot_.has_touch() &&
      (shot_.touch().terminal() < 1 ||
       static_cast<int>(shot_.touch().terminal()) > terminals)) {
    return absl::InvalidArgumentError(
        absl::StrCat(shot_.land(), " has ", terminals, " terminals"));
  }
  if (!shot_.sky().weather().empty() &&
      !protocol::Weather_Parse("WEATHER_" + shot_.sky().weather(), &weather_)) {
    return absl::InvalidArgumentError(
        absl::StrCat("no weather called ", shot_.sky().weather()));
  }
  for (const Firework& firework : shot_.fireworks()) {
    if (renderer_.fireworks().Find(firework.kind()) == nullptr) {
      return absl::InvalidArgumentError(
          absl::StrCat("no firework called ", firework.kind()));
    }
  }
  if (!shot_.lobby()) {
    return absl::OkStatus();
  }
  const auto faction = shot_.lobby_faction() != 0
                           ? content_.factions.find(shot_.lobby_faction())
                           : content_.factions.begin();
  if (faction == content_.factions.end()) {
    return absl::InvalidArgumentError(
        absl::StrCat("there's no faction ", shot_.lobby_faction()));
  }
  lobby_.emplace(content_.campus, terrain_);
  renderer_.set_cubes({});
  renderer_.set_hall(std::make_unique<Castle>(lobby_->Model(faction->second),
                                              content_.campus.lobby_look(),
                                              lobby_->floor()));
  return absl::OkStatus();
}

float Scene::HeightOf(const Figure& figure) const {
  const Position at{
      .x = figure.position.x, .z = figure.position.z, .storey = figure.storey};
  if (figure.elevation > 0.0f) {
    return terrain_.Rest(at) + figure.elevation;
  }
  return lobby_ && lobby_->Inside(figure.position.x, figure.position.z)
             ? lobby_->floor()
             : terrain_.Height(at);
}

std::vector<Figure> Scene::Figures() {
  protocol::World world = stage_.At(clock_.game());
  Level(shot_, terrain_, world);
  PutOnDecks(shot_, terrain_, world);
  std::vector<Figure> figures = animator_.Update(world, moved_, &terrain_);
  for (Figure& figure : figures) {
    figure.position.y = HeightOf(figure);
  }
  return figures;
}

void Scene::Follow(const std::vector<Figure>& figures) {
  const cinema::Follow& follow = shot_.follow();
  const auto player = std::ranges::find_if(figures, [&](const Figure& figure) {
    return figure.id == follow.player() && !figure.monster && !figure.npc;
  });
  if (player == figures.end()) {
    return;
  }
  const float share = clock_.film() / shot_.seconds();
  follows_.Face(std::lerp(follow.yaw(), follow.yaw_end(), share) * DEG2RAD);
  const float tilt = follow.tilt() > 0.0f ? follow.tilt() : 22.0f;
  const float back = follow.back() > 0.0f ? follow.back() : 15.0f;
  follows_.Update(player->position, 0.0f, tilt * DEG2RAD - follows_.pitch(),
                  1.0f - back / follows_.wanted(), terrain_, renderer_.bulks(),
                  moved_, renderer_.inside());
}

void Scene::Update() {
  const float now = clock_.film();
  std::vector<Figure> figures = Figures();
  if (shot_.has_follow()) {
    Follow(figures);
  }
  renderer_.set_figures(std::move(figures));
  renderer_.set_blighted(PatchesAt(shot_, now));
  renderer_.set_camera(shot_.has_follow()
                           ? follows_.camera()
                           : CameraAt(shot_, now, options_.tall, terrain_),
                       shot_.has_follow());
  if (const std::optional<protocol::Sky> shown = sky()) {
    renderer_.set_sky(*shown,
                      {.day_night = shot_.sky().has_day(), .weather = true});
  }
  renderer_.Animate(moved_);
  pyrotechnician_.Update(clock_.game(), renderer_.camera().position,
                         renderer_.fireworks());
  TouchTerminal();
}

void Scene::TouchTerminal() {
  if (shot_.has_touch() && !touched_ && clock_.game() >= shot_.touch().at()) {
    touched_ = true;
    const int terminal = static_cast<int>(shot_.touch().terminal()) - 1;
    const auto& at = content_.world.lands(land_).terminals(terminal);
    glass_.Touch(terminal, {at.x(), at.z()});
  }
  glass_.Update(moved_, WireLook::kPicture, {}, renderer_.wires());
  renderer_.set_lit_pane(glass_.terminal(), glass_.lit());
}

Image Scene::Draw() {
  post_.Begin(Drawing{}, options_.width, options_.height);
  post_.set_sun(renderer_.camera(), renderer_.atmosphere());
  const auto flash = renderer_.flash();
  post_.set_flash(flash ? flash->light : WHITE, flash ? flash->dark : BLACK,
                  flash ? 1.0f : 0.0f);
  post_.set_aloft(renderer_.Aloft());
  post_.set_wires(renderer_.wires());
  renderer_.set_heat(post_.heat());
  renderer_.Draw();
  post_.End();
  post_.DrawOnto(picture_);
  return LoadImageFromTexture(picture_.texture);
}

void Still(Scene& scene, int frame, const std::string& path) {
  for (int k = 0; k < frame; ++k) {
    scene.Update();
    scene.Advance();
  }
  scene.Update();
  Image image = scene.Draw();
  ImageFlipVertical(&image);
  ExportImage(image, path.c_str());
  UnloadImage(image);
  scene.Advance();
}

}  // namespace

absl::Status Shoot(const Shot& shot, const Content& content,
                   const Options& options) {
  const auto started = std::chrono::steady_clock::now();
  Scene scene(shot, content, options);
  if (absl::Status ready = scene.Prepare(); !ready.ok()) {
    return ready;
  }
  const std::string name =
      absl::StrCat(options.out, "/", shot.id(), options.tall ? "-tall" : "");
  const int frames =
      static_cast<int>(std::lround(shot.seconds() * options.fps));
  if (options.still >= 0.0f) {
    const auto still =
        static_cast<int>(std::lround(options.still * options.fps));
    if (still < frames) {
      Still(scene, still, name + ".png");
    }
  } else {
    Encoder encoder(name, options);
    if (!encoder.open()) {
      return absl::UnavailableError("couldn't start ffmpeg");
    }
    Soundtrack sound(shot, content, scene.terrain(), scene.land(), options.fps,
                     scene.seed());
    for (int frame = 0; frame < frames; ++frame) {
      scene.Update();
      sound.Hear(scene.renderer(), SpeedAt(shot, scene.clock().film()),
                 scene.moved(), scene.sky());
      const Image image = scene.Draw();
      encoder.Add(image);
      UnloadImage(image);
      scene.Advance();
    }
    sound.Write(name + ".wav");
    if (absl::Status joined = encoder.Finish(name + ".wav"); !joined.ok()) {
      return joined;
    }
  }
  const float took =
      std::chrono::duration<float>(std::chrono::steady_clock::now() - started)
          .count();
  std::cout << shot.id() << ": " << frames << " frames, " << shot.seconds()
            << " s of film, " << scene.clock().game() - shot.from()
            << " s of game, drawn in " << took << " s\n";
  return absl::OkStatus();
}

}  // namespace nanommo::cinema
