// Renders films with the game's renderer, see docs/cinema.md.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/daylight.h"
#include "client/scenery/lobby.h"
#include "client/sound/ambience.h"
#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/mixer.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "client/sound/synth.h"
#include "client/sound/takes.h"
#include "common/content/content.h"
#include "common/terrain/blight.h"
#include "common/terrain/lands.h"
#include "tools/cinema/film.h"

namespace {

using nanommo::cinema::Shot;

struct Options {
  std::string out;
  int width = 1920;
  int height = 1080;
  float fps = 30.0f;
  bool tall = false;
  /// Seconds into each shot for a single frame, or -1 for the film.
  float still = -1.0f;
};

// Playback rate in slow motion. sqrt, or quarter speed would drop the pitch by
// two octaves.
float Rate(float speed) { return std::clamp(std::sqrt(speed), 0.4f, 1.0f); }

void WriteWave(const std::string& path, const std::vector<float>& left,
               const std::vector<float>& right) {
  std::ofstream file(path, std::ios::binary);
  const auto u32 = [&](uint32_t v) {
    file.write(reinterpret_cast<char*>(&v), 4);
  };
  const auto u16 = [&](uint16_t v) {
    file.write(reinterpret_cast<char*>(&v), 2);
  };
  const uint32_t bytes = static_cast<uint32_t>(left.size() * 4);
  file.write("RIFF", 4);
  u32(36 + bytes);
  file.write("WAVEfmt ", 8);
  u32(16), u16(1), u16(2), u32(nanommo::kRate), u32(nanommo::kRate * 4);
  u16(4), u16(16);
  file.write("data", 4);
  u32(bytes);
  for (size_t i = 0; i < left.size(); ++i) {
    for (const float s : {left[i], right[i]}) {
      u16(static_cast<uint16_t>(
          static_cast<int16_t>(std::clamp(s, -1.0f, 1.0f) * 32767.0f)));
    }
  }
}

// Resamples the mixer output for slow motion.
class Slowed {
 public:
  explicit Slowed(nanommo::Mixer& mixer) : mixer_(mixer) {}

  void Add(float rate, std::span<float> left, std::span<float> right) {
    for (std::size_t i = 0; i < left.size(); ++i) {
      at_ += rate;
      while (at_ >= 1.0f) {
        at_ -= 1.0f;
        before_ = next_;
        next_ = Next();
      }
      left[i] += Lerp(before_.x, next_.x, at_);
      right[i] += Lerp(before_.y, next_.y, at_);
    }
  }

 private:
  // Reads in blocks of 64, since Fill() locks the mixer.
  Vector2 Next() {
    if (used_ == left_.size()) {
      mixer_.Fill(left_, right_);
      used_ = 0;
    }
    const Vector2 sample = {left_[used_], right_[used_]};
    ++used_;
    return sample;
  }

  nanommo::Mixer& mixer_;
  std::array<float, 64> left_{};
  std::array<float, 64> right_{};
  std::size_t used_ = 64;
  float at_ = 0.0f;
  Vector2 before_{0.0f, 0.0f};
  Vector2 next_{0.0f, 0.0f};
};

void AddMusic(const Shot& shot, std::vector<float>& left,
              std::vector<float>& right) {
  std::string path =
      absl::StrCat(nanommo::MusicFolder(), "/", shot.song(), ".ogg");
  if (shot.song().empty()) {
    const std::vector<std::string> songs = nanommo::Songs();
    path = songs.empty() ? "" : songs.front();
  }
  Wave wave = LoadWave(path.c_str());
  if (!IsWaveValid(wave)) {
    std::cerr << "nanommo_cinema: no music "
              << (path.empty() ? "in " + nanommo::MusicFolder() : path) << '\n';
    return;
  }
  WaveFormat(&wave, nanommo::kRate, 32, 2);
  float* samples = LoadWaveSamples(wave);
  const size_t length = static_cast<size_t>(shot.seconds() * nanommo::kRate);
  left.resize(length, 0.0f);
  right.resize(length, 0.0f);
  const size_t start = static_cast<size_t>(shot.music_from() * nanommo::kRate);
  const float in = 2.0f * nanommo::kRate;
  const float out = 3.0f * nanommo::kRate;
  for (size_t i = 0; i < length && start + i < wave.frameCount; ++i) {
    const float fade = std::min({1.0f, static_cast<float>(i) / in,
                                 static_cast<float>(length - i) / out});
    const float gain = shot.music() * fade;
    left[i] += gain * samples[2 * (start + i)];
    right[i] += gain * samples[2 * (start + i) + 1];
  }
  UnloadWaveSamples(samples);
  UnloadWave(wave);
}

int DeckAt(const nanommo::Terrain& terrain, float x, float z) {
  return std::ranges::any_of(terrain.bridges(),
                             [&](const nanommo::Bridge& bridge) {
                               return bridge.Away(x, z, 0.0f) == 0.0f;
                             })
             ? nanommo::Bridge::kStorey
             : 0;
}

std::vector<nanommo::Blighted> PatchesAt(const nanommo::cinema::Shot& shot,
                                         float now) {
  std::vector<nanommo::Blighted> patches;
  for (const nanommo::cinema::Patch& patch : shot.patches()) {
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

void PutOnDecks(const Shot& shot, const nanommo::Terrain& terrain,
                nanommo::protocol::World& world) {
  for (int k = 0; k < world.players_size(); ++k) {
    nanommo::protocol::Player& player = *world.mutable_players(k);
    if (!shot.players(k).wades()) {
      player.set_storey(DeckAt(terrain, player.drawn_x(), player.drawn_z()));
    }
  }
  for (nanommo::protocol::Monster& monster : *world.mutable_monsters()) {
    monster.set_storey(DeckAt(terrain, monster.drawn_x(), monster.drawn_z()));
  }
}

int Shoot(const Shot& shot, const nanommo::Content& content,
          const Options& options) {
  const auto started = std::chrono::steady_clock::now();
  const int land = nanommo::cinema::LandOf(shot);
  const auto& terminals = content.world.lands(land).terminals();
  if (shot.has_touch() &&
      (shot.touch().terminal() < 1 ||
       static_cast<int>(shot.touch().terminal()) > terminals.size())) {
    std::cerr << "nanommo_cinema: " << shot.land() << " has "
              << terminals.size() << " terminals\n";
    return 1;
  }
  const nanommo::Terrain terrain =
      nanommo::cinema::TerrainOf(content.world, land);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(terrain, land);
  renderer.set_gates();
  std::optional<nanommo::Lobby> lobby;
  if (shot.lobby()) {
    lobby.emplace(content.campus, terrain);
    const auto faction = shot.lobby_faction() != 0
                             ? content.factions.find(shot.lobby_faction())
                             : content.factions.begin();
    if (faction == content.factions.end()) {
      std::cerr << "nanommo_cinema: there's no faction " << shot.lobby_faction()
                << "\n";
      return 1;
    }
    renderer.set_cubes({});
    renderer.set_hall(std::make_unique<nanommo::Castle>(
        lobby->Model(faction->second), content.campus.lobby_look(),
        lobby->floor()));
  }
  renderer.set_adjust([&shot](nanommo::Atmosphere& sky) {
    if (shot.sky().fog_near() > 0.0f) {
      sky.fog_near = shot.sky().fog_near();
    }
    if (shot.sky().fog_far() > 0.0f) {
      sky.fog_far = shot.sky().fog_far();
    }
    if (shot.sky().has_sun()) {
      const auto& sun = shot.sky().sun();
      sky.sun = {sun.x(), sun.y(), sun.z()};
    }
    if (shot.sky().light() > 0.0f) {
      for (float& c : sky.sunlight) {
        c *= shot.sky().light();
      }
      for (float& c : sky.ambient) {
        c *= shot.sky().light();
      }
    }
    if (shot.sky().has_cloudiness()) {
      sky.cloudiness = shot.sky().cloudiness();
    }
  });
  const bool skied = shot.sky().has_day() || !shot.sky().weather().empty();
  nanommo::protocol::Weather weather = nanommo::protocol::WEATHER_CLEAR;
  if (!shot.sky().weather().empty() &&
      !nanommo::protocol::Weather_Parse("WEATHER_" + shot.sky().weather(),
                                        &weather)) {
    std::cerr << "nanommo_cinema: no weather called " << shot.sky().weather()
              << '\n';
    return 1;
  }
  const auto sky_at = [&](float now) {
    nanommo::protocol::Sky sky;
    const float day = shot.sky().has_day() ? shot.sky().day() : 0.5f;
    sky.set_day(std::fmod(day + shot.sky().days() * now, 1.0f));
    sky.set_weather(weather);
    const float share = std::clamp(now / shot.seconds(), 0.0f, 1.0f);
    sky.set_strength(
        shot.sky().has_strength_to()
            ? Lerp(shot.sky().strength(), shot.sky().strength_to(), share)
            : shot.sky().strength());
    const bool gale = weather == nanommo::protocol::WEATHER_STORM ||
                      weather == nanommo::protocol::WEATHER_FIRE;
    sky.set_wind_x(shot.sky().has_wind_x() ? shot.sky().wind_x()
                   : gale                  ? 5.0f
                                           : 1.2f);
    sky.set_wind_z(shot.sky().has_wind_z() ? shot.sky().wind_z()
                   : gale                  ? 2.0f
                                           : 0.5f);
    return sky;
  };
  const nanommo::Showing showing = {.day_night = shot.sky().has_day(),
                                    .weather = true};
  // Same lightning in each render of the shot.
  const uint32_t shot_seed =
      static_cast<uint32_t>(std::hash<std::string>()(shot.id()));
  renderer.weather().set_seed(shot_seed);
  if (shot.sky().has_wetness()) {
    renderer.weather().set_wetness(shot.sky().wetness());
  }
  nanommo::Ambience ambience(shot_seed);
  nanommo::UseRecordings(ambience);
  std::vector<float> bed_left, bed_right;
  nanommo::Animator animator(content);
  nanommo::PostProcess post;
  const nanommo::GraphicsSettings graphics;
  renderer.set_style(graphics.style);
  renderer.set_poses(graphics.poses);
  const RenderTexture2D picture =
      LoadRenderTexture(options.width, options.height);

  const std::string name =
      absl::StrCat(options.out, "/", shot.id(), options.tall ? "-tall" : "");
  FILE* video = nullptr;
  if (options.still < 0.0f) {
    const std::string encode = absl::StrCat(
        "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgba -s ",
        options.width, "x", options.height, " -r ", options.fps,
        " -i - -vf vflip -c:v libx264 -preset fast -crf 14 -pix_fmt yuv420p ",
        name, ".video.mp4");
#if defined(_WIN32)
    // Text mode on Windows would expand \n in the frames to \r\n.
    video = _popen(encode.c_str(), "wb");
#else
    video = popen(encode.c_str(), "w");
#endif
    if (video == nullptr) {
      std::cerr << "nanommo_cinema: couldn't start ffmpeg\n";
      return 1;
    }
  }

  nanommo::cinema::Clock clock(shot);
  nanommo::cinema::Stage stage(shot, content);
  nanommo::Soundboard board(content, nanommo::Takes::On::kThread);
  Slowed slowed(board.mixer());
  std::vector<float> heard_left, heard_right;
  const int frames =
      static_cast<int>(std::lround(shot.seconds() * options.fps));
  const int still =
      options.still < 0.0f
          ? -1
          : static_cast<int>(std::lround(options.still * options.fps));
  nanommo::StandingGlass glass;
  bool touched = false;
  float moved = 0.0f;
  for (int frame = 0; frame < frames && (still < 0 || frame <= still);
       ++frame) {
    const float now = clock.film();
    const float game = clock.game();
    nanommo::protocol::World world = stage.At(game);
    nanommo::cinema::Level(shot, terrain, world);
    PutOnDecks(shot, terrain, world);
    std::vector<nanommo::Figure> figures =
        animator.Update(world, moved, &terrain);
    for (nanommo::Figure& figure : figures) {
      const nanommo::Position at{.x = figure.position.x,
                                 .z = figure.position.z,
                                 .storey = figure.storey};
      figure.position.y =
          figure.elevation > 0.0f ? terrain.Rest(at) + figure.elevation
          : lobby && lobby->Inside(figure.position.x, figure.position.z)
              ? lobby->floor()
              : terrain.Height(at);
    }
    renderer.set_figures(std::move(figures));
    renderer.set_blighted(PatchesAt(shot, now));
    const Camera3D camera =
        nanommo::cinema::CameraAt(shot, now, options.tall, terrain);
    renderer.set_camera(camera);
    if (skied) {
      renderer.set_sky(sky_at(now), showing);
    }
    renderer.Animate(moved);
    if (shot.has_touch() && !touched && game >= shot.touch().at()) {
      touched = true;
      const int terminal = static_cast<int>(shot.touch().terminal()) - 1;
      const auto& at = terminals[terminal];
      glass.Touch(terminal, {at.x(), at.z()});
    }
    glass.Update(moved, nanommo::WireLook::kPicture, {}, renderer.wires());
    renderer.set_lit_pane(glass.terminal(), glass.lit());

    // Heard where the camera looks, with its right to the right.
    const Vector3 to_the_right = Vector3Normalize(Vector3CrossProduct(
        Vector3Subtract(camera.target, camera.position), camera.up));
    if (video != nullptr) {
      board.Hear({.figures = renderer.figures(),
                  .contacts = renderer.contacts(),
                  .gait =
                      [&](const nanommo::Figure& figure) {
                        return renderer.GaitOf(figure);
                      },
                  .ground =
                      [&](const nanommo::Figure& figure) {
                        return nanommo::GroundAt(
                            terrain, land,
                            {.x = figure.position.x, .z = figure.position.z});
                      },
                  .ears = camera.target,
                  .right = to_the_right},
                 moved);
      board.takes().Finish();
      const std::size_t from = heard_left.size();
      const std::size_t to = static_cast<std::size_t>(
          std::lround((frame + 1) / options.fps * nanommo::kRate));
      heard_left.resize(to, 0.0f);
      heard_right.resize(to, 0.0f);
      slowed.Add(Rate(nanommo::cinema::SpeedAt(shot, now)),
                 std::span(heard_left).subspan(from),
                 std::span(heard_right).subspan(from));
    }

    if (still < 0 || frame == still) {
      post.Begin(graphics, options.width, options.height);
      post.set_sun(renderer.camera(), renderer.atmosphere());
      const auto flash = renderer.flash();
      post.set_flash(flash ? flash->light : WHITE, flash ? flash->dark : BLACK,
                     flash ? 1.0f : 0.0f);
      post.set_aloft(renderer.Aloft());
      post.set_wires(renderer.wires());
      renderer.set_heat(post.heat());
      renderer.Draw();
      post.End();
      post.DrawOnto(picture);
      Image image = LoadImageFromTexture(picture.texture);
      if (video != nullptr) {
        fwrite(image.data, 4,
               static_cast<size_t>(options.width) * options.height, video);
      } else {
        ImageFlipVertical(&image);
        ExportImage(image, absl::StrCat(name, ".png").c_str());
      }
      UnloadImage(image);
    }
    if (video != nullptr && skied) {
      const Vector3 ears = camera.target;
      for (const nanommo::Bolt& bolt : renderer.weather().TakeBolts()) {
        ambience.Thunder(Vector3Distance(bolt.at, ears),
                         nanommo::Hear(bolt.at, ears, to_the_right).pan);
      }
      bool by_water = false;
      for (const auto& [dx, dz] : {std::pair{0.0f, 0.0f},
                                   {8.0f, 0.0f},
                                   {-8.0f, 0.0f},
                                   {0.0f, 8.0f},
                                   {0.0f, -8.0f}}) {
        by_water = by_water || terrain.Height(ears.x + dx, ears.z + dz) <
                                   nanommo::Terrain::kSeaLevel;
      }
      const size_t from = bed_left.size();
      const size_t to = static_cast<size_t>(
          std::lround((frame + 1) / options.fps * nanommo::kRate));
      bed_left.resize(to, 0.0f);
      bed_right.resize(to, 0.0f);
      ambience.Fill(std::span(bed_left).subspan(from),
                    std::span(bed_right).subspan(from),
                    nanommo::HearingOf(land, sky_at(now), by_water, true));
    }
    moved = clock.Advance(1.0f / options.fps);
  }
  UnloadRenderTexture(picture);
  if (video != nullptr) {
#if defined(_WIN32)
    _pclose(video);
#else
    pclose(video);
#endif
    if (shot.music() > 0.0f) {
      AddMusic(shot, bed_left, bed_right);
    }
    bed_left.resize(heard_left.size(), 0.0f);
    bed_right.resize(heard_right.size(), 0.0f);
    for (std::size_t i = 0; i < heard_left.size(); ++i) {
      bed_left[i] += heard_left[i];
      bed_right[i] += heard_right[i];
    }
    // The sum may exceed 1.
    nanommo::Limit(bed_left);
    nanommo::Limit(bed_right);
    WriteWave(name + ".wav", bed_left, bed_right);
    const std::string mux =
        absl::StrCat("ffmpeg -loglevel error -y -i ", name, ".video.mp4 -i ",
                     name, ".wav -c:v copy -c:a aac -b:a 256k -shortest ", name,
                     ".mp4 && rm ", name, ".video.mp4");
    if (std::system(mux.c_str()) != 0) {
      std::cerr << "nanommo_cinema: couldn't add the sound to " << name << '\n';
      return 1;
    }
  }
  const float took =
      std::chrono::duration<float>(std::chrono::steady_clock::now() - started)
          .count();
  std::cout << shot.id() << ": " << frames << " frames, " << shot.seconds()
            << " s of film, " << clock.game() - shot.from()
            << " s of game, drawn in " << took << " s\n";
  return 0;
}

// Prints up to 12 of the highest places, or places at the shore, for a camera.
int Heights(const std::string& name, bool shore) {
  if (!nanommo::IsLand(name)) {
    std::cerr << "nanommo_cinema: no land called " << name << '\n';
    return 2;
  }
  const absl::StatusOr<nanommo::world::World> world =
      nanommo::ReadWorld(nanommo::ContentFolder());
  if (!world.ok()) {
    std::cerr << "nanommo_cinema: " << world.status().message() << '\n';
    return 1;
  }
  const int land = nanommo::LandNamed(name);
  const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(*world, land);
  struct Place {
    float x, z, height;
  };
  std::vector<Place> places;
  const float edge = terrain.half_size() - 4.0f;
  for (float x = -edge; x <= edge; x += 2.0f) {
    for (float z = -edge; z <= edge; z += 2.0f) {
      const float height = terrain.Height(x, z);
      if (!terrain.Walkable(x, z)) {
        continue;
      }
      // Dry ground with water within 6 m.
      const bool by_sea =
          height > 0.4f && height < 2.5f &&
          std::ranges::any_of(
              std::array<std::pair<float, float>, 4>{
                  {{6.0f, 0.0f}, {-6.0f, 0.0f}, {0.0f, 6.0f}, {0.0f, -6.0f}}},
              [&](const auto& d) {
                return terrain.Height(x + d.first, z + d.second) < -0.3f;
              });
      if (!shore || by_sea) {
        places.push_back({x, z, height});
      }
    }
  }
  std::ranges::sort(places, [](const Place& a, const Place& b) {
    return a.height > b.height;
  });
  std::vector<Place> kept;
  for (const Place& place : places) {
    if (std::ranges::none_of(kept, [&](const Place& k) {
          return std::hypot(k.x - place.x, k.z - place.z) < 25.0f;
        })) {
      kept.push_back(place);
    }
    if (kept.size() == 12) {
      break;
    }
  }
  for (const Place& place : kept) {
    std::cout << name << " x " << place.x << " z " << place.z << " height "
              << place.height << '\n';
  }
  return 0;
}

// Prints the flattest open places for a fight, best first.
int Scout(const std::string& name, float radius) {
  if (!nanommo::IsLand(name)) {
    std::cerr << "nanommo_cinema: no land called " << name << '\n';
    return 2;
  }
  const absl::StatusOr<nanommo::world::World> world =
      nanommo::ReadWorld(nanommo::ContentFolder());
  if (!world.ok()) {
    std::cerr << "nanommo_cinema: " << world.status().message() << '\n';
    return 1;
  }
  const int land = nanommo::LandNamed(name);
  const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(*world, land);
  struct Place {
    float x, z, rise;
  };
  std::vector<Place> places;
  const float edge = terrain.half_size() - radius - 4.0f;
  for (float x = -edge; x <= edge; x += 2.0f) {
    for (float z = -edge; z <= edge; z += 2.0f) {
      float low = 1e9f, high = -1e9f;
      bool open = true;
      for (float dx = -radius; dx <= radius && open; dx += 1.0f) {
        for (float dz = -radius; dz <= radius && open; dz += 1.0f) {
          if (dx * dx + dz * dz > radius * radius) {
            continue;
          }
          open = terrain.Walkable(x + dx, z + dz) &&
                 terrain.Height(x + dx, z + dz) > 0.3f;
          low = std::min(low, terrain.Height(x + dx, z + dz));
          high = std::max(high, terrain.Height(x + dx, z + dz));
        }
      }
      if (open) {
        places.push_back({x, z, high - low});
      }
    }
  }
  std::ranges::sort(places, {}, &Place::rise);
  std::vector<Place> kept;
  for (const Place& place : places) {
    if (std::ranges::none_of(kept, [&](const Place& k) {
          return std::hypot(k.x - place.x, k.z - place.z) < 2.0f * radius;
        })) {
      kept.push_back(place);
    }
    if (kept.size() == 12) {
      break;
    }
  }
  for (const Place& place : kept) {
    std::cout << name << " x " << place.x << " z " << place.z << " rise "
              << place.rise << " height " << terrain.Height(place.x, place.z)
              << '\n';
  }
  return 0;
}

int Check(const std::string& path) {
  const auto content = nanommo::ReadContent(nanommo::ContentFolder());
  const absl::StatusOr<nanommo::cinema::Film> film =
      nanommo::cinema::ReadFilm(path);
  for (const absl::Status& status : {content.status(), film.status()}) {
    if (!status.ok()) {
      std::cerr << "nanommo_cinema: " << status.message() << '\n';
      return 1;
    }
  }
  bool clear = true;
  for (const Shot& shot : film->shots()) {
    const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(
        content->world, nanommo::cinema::LandOf(shot));
    for (const std::string& line :
         nanommo::cinema::Overlaps(shot, *content, terrain)) {
      std::cout << line << '\n';
      clear = false;
    }
  }
  return clear ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 4 && std::string(argv[1]) == "scout") {
    return Scout(argv[2], std::strtof(argv[3], nullptr));
  }
  if (argc == 3 && std::string(argv[1]) == "check") {
    return Check(argv[2]);
  }
  if (argc == 3 &&
      (std::string(argv[1]) == "peaks" || std::string(argv[1]) == "shores")) {
    return Heights(argv[2], std::string(argv[1]) == "shores");
  }
  if (argc < 3) {
    std::cerr
        << "usage: nanommo_cinema <film.txtpb> <out dir> [key=value ...]\n"
           "       nanommo_cinema check <film.txtpb>\n"
           "       nanommo_cinema scout <land> <radius>\n";
    return 2;
  }
  Options options;
  options.out = argv[2];
  std::set<std::string> wanted;
  bool sized = false;
  for (int i = 3; i < argc; ++i) {
    const std::vector<std::string> pair = absl::StrSplit(argv[i], '=');
    if (pair.size() != 2) {
      std::cerr << "nanommo_cinema: not key=value: " << argv[i] << '\n';
      return 2;
    }
    const std::string& key = pair[0];
    const std::string& value = pair[1];
    if (key == "shots") {
      for (const auto& id : absl::StrSplit(value, ',')) {
        wanted.emplace(id);
      }
    } else if (key == "size") {
      sized = std::sscanf(value.c_str(), "%dx%d", &options.width,
                          &options.height) == 2;
    } else if (key == "fps") {
      options.fps = std::strtof(value.c_str(), nullptr);
    } else if (key == "tall") {
      options.tall = value == "1";
    } else if (key == "still") {
      options.still = std::strtof(value.c_str(), nullptr);
    } else {
      std::cerr << "nanommo_cinema: unknown key " << key << '\n';
      return 2;
    }
  }
  if (options.tall && !sized) {
    options.width = 1080;
    options.height = 1920;
  }

  const auto content = nanommo::ReadContent(nanommo::ContentFolder());
  if (!content.ok()) {
    std::cerr << "nanommo_cinema: " << content.status().message() << '\n';
    return 1;
  }
  const absl::StatusOr<nanommo::cinema::Film> film =
      nanommo::cinema::ReadFilm(argv[1]);
  if (!film.ok()) {
    std::cerr << "nanommo_cinema: " << film.status().message() << '\n';
    return 1;
  }
  // Hidden window for the GL context. Frames go to render textures.
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(320, 180, "nanoMMO cinema");
  if (!IsWindowReady()) {
    return 1;
  }
  SetTargetFPS(0);
  int failed = 0;
  for (const Shot& shot : film->shots()) {
    if (wanted.empty() || wanted.contains(shot.id())) {
      failed += Shoot(shot, *content, options);
    }
  }
  CloseWindow();
  return failed == 0 ? 0 : 1;
}
