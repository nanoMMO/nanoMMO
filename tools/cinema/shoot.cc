#include "tools/cinema/shoot.h"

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

#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/cinematics/shot_view.h"
#include "client/cinematics/stage.h"
#include "client/figures/animator.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/lobby.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "tools/cinema/soundtrack.h"

namespace nanommo::cinema {

namespace {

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

// A shot in a renderer of its own, frame by frame.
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
        picture_(LoadRenderTexture(options.width, options.height)) {
    renderer_.set_terrain(terrain_, land_);
    renderer_.set_gates();
    // Same lightning in each render of the shot.
    renderer_.weather().set_seed(seed());
    view_.emplace(shot, content,
                  Studio{.renderer = renderer_,
                         .animator = animator_,
                         .glass = glass_,
                         .terrain = terrain_});
  }
  ~Scene() { UnloadRenderTexture(picture_); }

  Scene(const Scene&) = delete;
  Scene& operator=(const Scene&) = delete;

  // Checks what the shot names, and builds its hall.
  absl::Status Prepare();

  // Moves the scene to the time of the clock.
  void Update() { view_->Update(options_.tall); }
  // Bottom row first. The caller unloads it.
  Image Draw();
  void Advance() { view_->Advance(1.0f / options_.fps); }

  uint32_t seed() const {
    return static_cast<uint32_t>(std::hash<std::string>()(shot_.id()));
  }
  int land() const { return land_; }
  const Terrain& terrain() const { return terrain_; }
  const ShotView& view() const { return *view_; }
  Renderer& renderer() { return renderer_; }

 private:
  const Shot& shot_;
  const Content& content_;
  const Options& options_;
  int land_;
  Terrain terrain_;
  Renderer renderer_;
  std::optional<Lobby> lobby_;
  Animator animator_;
  PostProcess post_;
  RenderTexture2D picture_;
  StandingGlass glass_;
  std::optional<ShotView> view_;
};

absl::Status Scene::Prepare() {
  if (const absl::Status known = CheckScene(shot_, content_, renderer_);
      !known.ok()) {
    return known;
  }
  animator_.set_battle(shot_.lobby() || HasBattle(shot_));
  renderer_.set_battle(HasBattle(shot_));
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
  view_->set_lobby(&*lobby_, faction->first);
  renderer_.set_cubes({});
  renderer_.AddHall(lobby_->Model(faction->second),
                    content_.campus.lobby_look(), lobby_->floor());
  return absl::OkStatus();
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
      sound.Hear(scene.renderer(), SpeedAt(shot, scene.view().clock().film()),
                 scene.view().moved(), scene.view().sky());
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
            << " s of film, " << scene.view().clock().game() - shot.from()
            << " s of game, drawn in " << took << " s\n";
  return absl::OkStatus();
}

}  // namespace nanommo::cinema
