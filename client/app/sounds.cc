#include "client/app/sounds.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "client/render/login_scene.h"
#include "client/scenery/campfires.h"
#include "client/scenery/fireworks.h"
#include "client/scenery/weather.h"
#include "client/sound/foley.h"
#include "client/sound/lute.h"
#include "client/sound/recordings.h"
#include "client/sound/tune.h"
#include "client/sound/violin.h"

namespace nanommo {
namespace {

// Time budget per frame for rendering takes without a worker thread, in
// seconds.
constexpr float kWork = 0.004f;

// Loops of the musicians in the world.
constexpr std::array kTunes = {"violin", "lute"};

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
  if (!songs_.empty()) {
    programs_.emplace(songs_, content.world,
                      static_cast<uint32_t>(std::time(nullptr)));
  }
  output_.reset();
  soundboard_ = std::make_unique<Soundboard>(
      content, kMade, SkillRecordings(content.skills),
      LoadMono(SoundsFolder() + "/teleport.ogg"));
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
       .toppled = renderer.toppled(),
       .devices = renderer.devices_heard(),
       .gait = [&](const Figure& figure) { return renderer.GaitOf(figure); },
       .ground = ground,
       .ears = here,
       .right = right,
       .space = hall ? Space::kHall : Space::kOpen},
      GetFrameTime());
}

void Sounds::Hear(Renderer& renderer, const Terrain& terrain, int land,
                  Vector3 here, const Camera3D& eye, const protocol::Sky& sky) {
  // They pile up until they are taken.
  const std::vector<Fireworks::Report> reports =
      renderer.fireworks().TakeReports();
  if (!soundboard_) {
    return;
  }
  const Vector3 right = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(eye.target, eye.position), eye.up));
  for (const Fireworks::Report& report : reports) {
    soundboard_->Firework(report, here, right);
  }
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
  song_ = index;
}

void Sounds::PlayMusic(Programs& programs, float seconds, bool in_world,
                       const Programs::Place& place, float gain) {
  if (coming_ && Fetch(songs_[*coming_]) != SongFile::kComing) {
    PlaySong(*coming_);
    coming_.reset();
  }
  switch (jukebox_.Update(seconds, {.in_world = in_world,
                                    .coming = coming_.has_value(),
                                    .playing = music_ && music_->playing(),
                                    .fits = programs.Has(place, song_)})) {
    case Jukebox::Cue::kChange:
      leaving_ = std::move(music_);
      coming_ = programs.Next(place);
      break;
    case Jukebox::Cue::kStart:
      coming_ = programs.Next(place);
      break;
    case Jukebox::Cue::kStop:
      music_.reset();
      break;
    case Jukebox::Cue::kNothing:
      break;
  }
  if (jukebox_.leaving() == 0.0f) {
    leaving_.reset();
  }
  if (music_) {
    music_->SetVolume(gain * jukebox_.volume());
    music_->Update();
  }
  if (leaving_) {
    leaving_->SetVolume(gain * jukebox_.leaving());
    leaving_->Update();
  }
}

void Sounds::Accompany(const cinematics::Cinematic* cinematic) {
  if (cinematic == nullptr || cinematic->song().empty()) {
    score_song_.clear();
    return;
  }
  score_song_ = absl::StrCat(MusicFolder(), "/", cinematic->song(), ".ogg");
  score_from_ = cinematic->song_from();
  score_volume_ = cinematic->volume() > 0.0f ? cinematic->volume() : 1.0f;
}

void Sounds::PlayScore(float seconds, float gain) {
  if (!score_song_.empty() && !score_.sounds() &&
      score_song_ != score_loaded_ && Fetch(score_song_) != SongFile::kComing) {
    // Also for a song that doesn't load, which is tried once.
    score_loaded_ = score_song_;
    score_music_.reset();
    if (absl::StatusOr<std::unique_ptr<Track>> song =
            Track::Load(*audio_, score_song_);
        song.ok()) {
      score_music_ = *std::move(song);
      score_music_->Play();
      score_music_->Seek(score_from_);
    } else {
      std::cerr << "nanommo client: " << song.status() << "\n";
    }
  }
  score_.Update(seconds, score_song_ == score_loaded_,
                score_music_ && score_music_->playing());
  if (score_music_) {
    score_music_->SetVolume(gain * score_volume_ * score_.song());
    score_music_->Update();
  }
  if (score_song_.empty() && !score_.sounds()) {
    score_music_.reset();
    score_loaded_.clear();
  }
}

void Sounds::Duck(float seconds, const SoundSettings& sound) {
  float tune = 0.0f;
  for (const char* name : kTunes) {
    tune = std::max(tune, loops_->VolumeOf(name));
  }
  // The sliders can have the tune quieter than the music.
  constexpr float kQuietest = 1e-3f;
  const float louder =
      Gain(sound.effects) / std::max(Gain(sound.music), kQuietest);
  ducking_.Update(seconds, tune * std::min(louder, 1.0f));
}

void Sounds::Play(float seconds, bool in_world, bool covering,
                  const Programs::Place& place, const SoundSettings& sound) {
  if (audio_) {
    PlayScore(seconds, Gain(sound.music));
    Duck(seconds, sound);
  }
  if (programs_) {
    PlayMusic(*programs_, seconds, in_world, place,
              Gain(sound.music) * score_.music() * ducking_.music());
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
        soundboard_->Arrival(place.land);
        break;
      case Passage::Cue::kNothing:
        break;
    }
  }
  if (audio_) {
    SetMasterVolume(sound.muted ? 0.0f : Gain(sound.master));
  }
}

void Sounds::PickUp() {
  if (soundboard_) {
    soundboard_->PickUp();
  }
}

void Sounds::Mention() {
  if (soundboard_) {
    soundboard_->Mention();
  }
}

}  // namespace nanommo
