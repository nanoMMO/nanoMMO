#include "client/app/sounds.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"

#include "client/render/login_scene.h"
#include "client/scenery/campfires.h"
#include "client/scenery/weather.h"
#include "client/sound/foley.h"
#include "client/sound/lute.h"
#include "client/sound/tune.h"
#include "client/sound/violin.h"

namespace nanommo {
namespace {

// Time budget per frame for rendering takes without a worker thread, in
// seconds.
constexpr float kWork = 0.004f;

#if defined(__EMSCRIPTEN__)
constexpr Takes::On kMade = Takes::On::kWork;
#else
constexpr Takes::On kMade = Takes::On::kThread;
#endif

}  // namespace

Sounds::Sounds(const Content& content) {
  absl::StatusOr<std::unique_ptr<AudioDevice>> audio = AudioDevice::Create();
  if (!audio.ok()) {
    std::cerr << "nanommo client: " << audio.status() << "\n";
    return;
  }
  audio_ = *std::move(audio);
  songs_ = Songs();
  if (!songs_.empty()) {
    playlist_.emplace(songs_.size(), static_cast<uint32_t>(std::time(nullptr)));
  }
  Open(content);
  ambience_ =
      std::make_unique<Ambience>(static_cast<uint32_t>(std::time(nullptr)));
  UseRecordings(*ambience_);
  loops_ = std::make_unique<Loops>(static_cast<uint32_t>(std::time(nullptr)));
#if !defined(__EMSCRIPTEN__)
  loops_->Make("violin", [](const std::atomic<bool>& stop) {
    return ViolinSound(Waltz(), stop);
  });
  loops_->Make("lute", [](const std::atomic<bool>& stop) {
    return LuteSound(Lullaby(), stop);
  });
#endif
  ambience_stream_ = Stream::Open(*audio_);
}

void Sounds::Open(const Content& content) {
  output_.reset();
  soundboard_ = std::make_unique<Soundboard>(
      content, kMade, LoadMono(SoundsFolder() + "/teleport.ogg"));
  output_ = Output::Open(*audio_, soundboard_->mixer());
}

void Sounds::Reload(const Content& content) {
  if (audio_) {
    Open(content);
  }
}

void Sounds::HearFigures(Renderer& renderer, const Terrain& terrain, int land,
                         Vector3 here, Vector3 right) {
  const auto ground = [&](const Figure& figure) {
    return GroundAt(terrain, land,
                    {.x = figure.position.x,
                     .z = figure.position.z,
                     .storey = figure.storey});
  };
  const auto you = std::ranges::find_if(renderer.figures(), &Figure::you);
  const bool hall =
      you != renderer.figures().end() && ground(*you) == Ground::kStone;
  soundboard_->Hear(
      {.figures = renderer.figures(),
       .contacts = renderer.contacts(),
       .gait = [&](const Figure& figure) { return renderer.GaitOf(figure); },
       .ground = ground,
       .ears = here,
       .right = right,
       .space = hall ? Space::kHall : Space::kOpen},
      GetFrameTime());
}

void Sounds::Hear(Renderer& renderer, const Terrain& terrain, int land,
                  Vector3 here, const Camera3D& eye, const protocol::Sky& sky) {
  if (!soundboard_) {
    return;
  }
  const Vector3 right = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(eye.target, eye.position), eye.up));
  HearFigures(renderer, terrain, land, here, right);
  bool by_water = false;
  for (const auto& [dx, dz] : {std::pair{0.0f, 0.0f},
                               {8.0f, 0.0f},
                               {-8.0f, 0.0f},
                               {0.0f, 8.0f},
                               {0.0f, -8.0f}}) {
    by_water = by_water ||
               terrain.Height(here.x + dx, here.z + dz) < Terrain::kSeaLevel;
  }
  hearing_ = HearingOf(land, sky, by_water);
  hearing_.fire = std::max(
      hearing_.fire,
      Crackle(renderer.campfires(), here, renderer.weather().wetness()));
  float roar = 0.0f;
  for (const Plunge& plunge : renderer.plunges()) {
    roar = std::max(
        roar,
        1.0f - std::clamp((Vector3Distance(plunge.at, here) - 6.0f) / 30.0f,
                          0.0f, 1.0f));
  }
  if (BiomeOf(land).climate() == world::CLIMATE_VOLCANIC) {
    hearing_.lava = std::min(hearing_.lava + 0.5f * roar, 1.0f);
    hearing_.fire = std::max(hearing_.fire, 0.4f * roar);
  } else {
    hearing_.water = std::max(hearing_.water, roar);
    hearing_.downpour = std::max(hearing_.downpour, 0.5f * roar);
  }
  std::vector<HeardLoop> loops;
  for (const Playing& playing : renderer.playing()) {
    const Heard heard = nanommo::Hear(playing.at, here, right);
    loops.push_back({.name = playing.name,
                     .away = heard.away,
                     .pan = heard.pan,
                     .seconds = playing.seconds});
  }
  loops_->Hear(loops);
  for (const Bolt& bolt : renderer.weather().TakeBolts()) {
    if (ambience_) {
      ambience_->Thunder(Vector3Distance(bolt.at, here),
                         nanommo::Hear(bolt.at, here, right).pan);
    }
  }
}

void Sounds::Hum(float level, float away) {
  constexpr float kNear = 2.0f;
  constexpr float kFades = 16.0f;
  hearing_.hum =
      level * (1.0f - std::clamp((away - kNear) / kFades, 0.0f, 1.0f));
}

void Sounds::HearLogin(Renderer& renderer, const Terrain& terrain, int land,
                       Vector3 here) {
  Hear(renderer, terrain, land, here, renderer.camera(), renderer.shown_sky());
  at_login_ = true;
}

void Sounds::PlaySong(size_t index) {
  absl::StatusOr<std::unique_ptr<Track>> song =
      Track::Load(*audio_, songs_[index]);
  if (!song.ok()) {
    std::cerr << "nanommo client: " << song.status() << "\n";
    return;
  }
  music_ = *std::move(song);
  music_->Play();
}

void Sounds::Play(float seconds, bool in_world, bool covering, int land,
                  const SoundSettings& sound) {
  if (playlist_) {
    Playlist& playlist = *playlist_;
    if (const std::optional<size_t> song = coming_;
        song && Fetch(songs_[*song]) != SongFile::kComing) {
      coming_.reset();
      PlaySong(*song);
    }
    if (!coming_) {
      switch (jukebox_.Update(seconds, in_world, music_ && music_->playing())) {
        case Jukebox::Cue::kStart:
          coming_ = playlist.Next();
          break;
        case Jukebox::Cue::kStop:
          music_.reset();
          break;
        case Jukebox::Cue::kNothing:
          break;
      }
    }
    if (music_) {
      music_->SetVolume(Gain(sound.music) * jukebox_.volume());
      music_->Update();
    }
  }
  if (ambience_stream_) {
    if (!in_world && !at_login_) {
      hearing_ = Hearing();
      loops_->Hear({});
    }
    at_login_ = false;
    ambience_stream_->SetVolume(Gain(sound.effects));
    ambience_stream_->Feed([&](std::span<float> left, std::span<float> right) {
      ambience_->Fill(left, right, hearing_);
      loops_->Fill(left, right);
    });
  }
  if (soundboard_) {
    output_->SetVolume(Gain(sound.effects));
    soundboard_->takes().Work(kWork);
    switch (passage_.Update(covering, in_world)) {
      case Passage::Cue::kDeparture:
        soundboard_->Departure();
        break;
      case Passage::Cue::kArrival:
        soundboard_->Arrival(land);
        break;
      case Passage::Cue::kNothing:
        break;
    }
  }
  if (audio_) {
    SetMasterVolume(sound.muted ? 0.0f : Gain(sound.master));
  }
}

void Sounds::PickUp(bool gold) {
  if (soundboard_) {
    soundboard_->PickUp(gold);
  }
}

void Sounds::Mention() {
  if (soundboard_) {
    soundboard_->Mention();
  }
}

}  // namespace nanommo
