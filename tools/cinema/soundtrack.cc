#include "tools/cinema/soundtrack.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"

#include "client/scenery/fireworks.h"
#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/soundscape.h"
#include "client/sound/synth.h"
#include "client/sound/takes.h"

namespace nanommo::cinema {

namespace {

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
  u32(16), u16(1), u16(2), u32(kRate), u32(kRate * 4);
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

bool ByWater(const Terrain& terrain, Vector3 at) {
  constexpr float kNear = 8.0f;
  return std::ranges::any_of(
      std::to_array<Vector2>({{0.0f, 0.0f},
                              {kNear, 0.0f},
                              {-kNear, 0.0f},
                              {0.0f, kNear},
                              {0.0f, -kNear}}),
      [&](Vector2 off) {
        return terrain.Height(at.x + off.x, at.z + off.y) < Terrain::kSeaLevel;
      });
}

}  // namespace

void Slowed::Add(float rate, std::span<float> left, std::span<float> right) {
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

// Reads in blocks of 64, since Fill() locks the mixer.
Vector2 Slowed::Next() {
  if (used_ == left_.size()) {
    mixer_.Fill(left_, right_);
    used_ = 0;
  }
  const Vector2 sample = {left_[used_], right_[used_]};
  ++used_;
  return sample;
}

Soundtrack::Soundtrack(const Shot& shot, const Content& content,
                       const Terrain& terrain, int land, float fps,
                       uint32_t seed)
    : shot_(shot),
      terrain_(terrain),
      land_(land),
      fps_(fps),
      ambience_(seed),
      board_(content, Takes::On::kThread),
      slowed_(board_.mixer()) {
  UseRecordings(ambience_);
}

void Soundtrack::Hear(Renderer& renderer, float speed, float seconds,
                      const std::optional<protocol::Sky>& sky) {
  const Camera3D& camera = renderer.camera();
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(
      Vector3Subtract(camera.target, camera.position), camera.up));
  board_.Hear(
      {.figures = renderer.figures(),
       .contacts = renderer.contacts(),
       .gait = [&](const Figure& figure) { return renderer.GaitOf(figure); },
       .ground =
           [&](const Figure& figure) {
             return GroundAt(terrain_, land_,
                             {.x = figure.position.x, .z = figure.position.z});
           },
       .ears = camera.target,
       .right = right},
      seconds);
  for (const Fireworks::Report& report : renderer.fireworks().TakeReports()) {
    board_.Firework(report, camera.position, right);
  }
  board_.takes().Finish();
  const std::size_t from = heard_.left.size();
  const auto to =
      static_cast<std::size_t>(std::lround(++frames_ / fps_ * kRate));
  heard_.Resize(to);
  slowed_.Add(Rate(speed), std::span(heard_.left).subspan(from),
              std::span(heard_.right).subspan(from));
  if (sky) {
    HearLand(renderer, *sky, right, to);
  }
}

void Soundtrack::HearLand(Renderer& renderer, const protocol::Sky& sky,
                          Vector3 right, std::size_t to) {
  const Vector3 ears = renderer.camera().target;
  for (const Bolt& bolt : renderer.weather().TakeBolts()) {
    ambience_.Thunder(Vector3Distance(bolt.at, ears),
                      nanommo::Hear(bolt.at, ears, right).pan);
  }
  const std::size_t from = bed_.left.size();
  bed_.Resize(to);
  ambience_.Fill(std::span(bed_.left).subspan(from),
                 std::span(bed_.right).subspan(from),
                 HearingOf(land_, sky, ByWater(terrain_, ears)));
}

void Soundtrack::AddMusic() {
  std::string path = absl::StrCat(MusicFolder(), "/", shot_.song(), ".ogg");
  if (shot_.song().empty()) {
    const std::vector<std::string> songs = Songs();
    path = songs.empty() ? "" : songs.front();
  }
  Wave wave = LoadWave(path.c_str());
  if (!IsWaveValid(wave)) {
    std::cerr << "nanommo_cinema: no music "
              << (path.empty() ? "in " + MusicFolder() : path) << '\n';
    return;
  }
  WaveFormat(&wave, kRate, 32, 2);
  float* samples = LoadWaveSamples(wave);
  const auto length = static_cast<std::size_t>(shot_.seconds() * kRate);
  bed_.Resize(length);
  const auto start = static_cast<std::size_t>(shot_.music_from() * kRate);
  const float in = 2.0f * kRate;
  const float out = 3.0f * kRate;
  for (std::size_t i = 0; i < length && start + i < wave.frameCount; ++i) {
    const float fade = std::min({1.0f, static_cast<float>(i) / in,
                                 static_cast<float>(length - i) / out});
    const float gain = shot_.music() * fade;
    bed_.left[i] += gain * samples[2 * (start + i)];
    bed_.right[i] += gain * samples[2 * (start + i) + 1];
  }
  UnloadWaveSamples(samples);
  UnloadWave(wave);
}

void Soundtrack::Write(const std::string& path) {
  if (shot_.music() > 0.0f) {
    AddMusic();
  }
  bed_.Resize(heard_.left.size());
  for (std::size_t i = 0; i < heard_.left.size(); ++i) {
    bed_.left[i] += heard_.left[i];
    bed_.right[i] += heard_.right[i];
  }
  // The sum may exceed 1.
  Limit(bed_.left);
  Limit(bed_.right);
  WriteWave(path, bed_.left, bed_.right);
}

}  // namespace nanommo::cinema
