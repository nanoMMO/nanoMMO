#include "client/app/sounds.h"

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <map>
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

namespace nanommo {
namespace {

std::unique_ptr<Soundboard> MakeSoundboard(const AudioDevice& audio,
                                           const Content& content) {
  return std::make_unique<Soundboard>(
      audio, content.skills, LoadMono(SoundsFolder() + "/teleport.ogg"));
}

}  // namespace

Sounds::Sounds(const Content& content) {
  Learn(content);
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
  soundboard_ = MakeSoundboard(*audio_, content);
  ambience_ =
      std::make_unique<Ambience>(static_cast<uint32_t>(std::time(nullptr)));
  UseRecordings(*ambience_);
  ambience_stream_ = Stream::Open(*audio_);
}

void Sounds::Reload(const Content& content) {
  if (audio_) {
    soundboard_ = MakeSoundboard(*audio_, content);
  }
  Learn(content);
}

void Sounds::Learn(const Content& content) {
  arms_.clear();
  for (const auto& [id, item] : content.items.by_id) {
    if (item.has_weapon()) {
      arms_[id] = ArmOf(item.look());
    }
  }
  foes_.clear();
  for (const auto& [id, kind] : content.monsters.kinds) {
    casts_.Swings(id, kind.look().swing(), kind.fight().swing_ms());
    const auto held = arms_.find(kind.look().holds());
    foes_[id] = {.substance = SubstanceOf(kind.look()),
                 .arm = held != arms_.end() ? held->second : Arm::kSword};
  }
  blows_.clear();
  for (const auto& [id, skill] : content.skills.by_id) {
    if (const std::vector<float> blows = BlowsOf(skill); !blows.empty()) {
      blows_[id] = blows.front();
    }
  }
}

SkillUse Sounds::UseOf(const Figure& figure,
                       const std::vector<Figure>& figures) const {
  SkillUse use = {.skill = figure.to_skill,
                  .target = figure.target != 0 || figure.target_player != 0,
                  .yours = figure.you};
  if (figure.monster) {
    const auto foe = foes_.find(figure.kind);
    if (foe != foes_.end()) {
      use.arm = foe->second.arm;
    }
    // Monsters swing at their own speed, so the delay comes from figure.hit.
    const auto blow = blows_.find(figure.to_skill);
    if (blow != blows_.end()) {
      use.in = std::max(figure.hit - blow->second, 0.0f);
    }
    return use;
  }
  if (const auto held = arms_.find(figure.weapon); held != arms_.end()) {
    use.arm = held->second;
  }
  if (figure.target_player != 0) {
    use.substance = Substance::kFlesh;
  }
  for (const Figure& other : figures) {
    if (other.monster && figure.target != 0 && other.id == figure.target) {
      const auto foe = foes_.find(other.kind);
      use.substance =
          foe != foes_.end() ? foe->second.substance : Substance::kFlesh;
    }
  }
  return use;
}

void Sounds::Hear(Renderer& renderer, const Terrain& terrain, int land,
                  Vector3 here, const Camera3D& eye, protocol::Sky sky,
                  const GraphicsSettings& graphics) {
  if (!soundboard_) {
    return;
  }
  const Vector3 right = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(eye.target, eye.position), eye.up));
  std::map<uint64_t, Gait> gaits;
  std::map<uint64_t, const Figure*> walking;
  for (const Figure& figure : renderer.figures()) {
    if (const std::optional<Gait> gait = renderer.GaitOf(figure)) {
      gaits[Who(figure)] = *gait;
      walking[Who(figure)] = &figure;
    }
  }
  for (const uint64_t who : footsteps_.Update(gaits)) {
    const Vector3& at = walking.at(who)->position;
    soundboard_->Step(
        GroundAt(terrain, land,
                 {.x = at.x, .z = at.z, .storey = walking.at(who)->storey}),
        nanommo::Hear(at, here, right));
  }
  for (const Figure& figure : casts_.Update(renderer.figures())) {
    soundboard_->Skill(UseOf(figure, renderer.figures()),
                       nanommo::Hear(figure.position, here, right));
  }
  for (const Figure& figure : renderer.figures()) {
    const Stow& stow = figure.stows[0];
    if (stow.changed && figure.weapon != 0) {
      soundboard_->Slide(!stow.hung(),
                         nanommo::Hear(figure.position, here, right));
    }
  }
  bool by_water = false;
  for (const auto& [dx, dz] : {std::pair{0.0f, 0.0f},
                               {8.0f, 0.0f},
                               {-8.0f, 0.0f},
                               {0.0f, 8.0f},
                               {0.0f, -8.0f}}) {
    by_water = by_water ||
               terrain.Height(here.x + dx, here.z + dz) < Terrain::kSeaLevel;
  }
  if (!graphics.day_night) {
    sky.set_day(0.5f);
  }
  hearing_ = HearingOf(land, sky, by_water, graphics.weather);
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
  for (const Bolt& bolt : renderer.weather().TakeBolts()) {
    if (ambience_) {
      ambience_->Thunder(Vector3Distance(bolt.at, here),
                         nanommo::Hear(bolt.at, here, right).pan);
    }
  }
}

void Sounds::HearLogin(LoginScene& scene) {
  constexpr float kLava = 0.6f;
  constexpr float kFire = 0.55f;
  constexpr float kWind = 0.2f;
  hearing_ = {.wind = kWind,
              .fire = kFire * scene.by_fire(),
              .lava = kLava * scene.by_lava()};
  at_login_ = true;
  for (const LoginScene::Thunder& thunder : scene.TakeThunder()) {
    if (ambience_) {
      ambience_->Thunder(thunder.away, thunder.pan);
    }
  }
  if (scene.TakePassed() && soundboard_) {
    soundboard_->Departure();
  }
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
    switch (jukebox_.Update(seconds, in_world, music_ && music_->playing())) {
      case Jukebox::Cue::kStart:
        PlaySong(playlist_->Next());
        break;
      case Jukebox::Cue::kStop:
        music_.reset();
        break;
      case Jukebox::Cue::kNothing:
        break;
    }
    if (music_) {
      music_->SetVolume(Gain(sound.music) * jukebox_.volume());
      music_->Update();
    }
  }
  if (ambience_stream_) {
    if (!in_world && !at_login_) {
      hearing_ = Hearing();
    }
    at_login_ = false;
    ambience_stream_->SetVolume(Gain(sound.effects));
    ambience_stream_->Feed([&](std::span<float> left, std::span<float> right) {
      ambience_->Fill(left, right, hearing_);
    });
  }
  if (soundboard_) {
    soundboard_->set_volume(Gain(sound.effects));
    soundboard_->Update(seconds);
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
