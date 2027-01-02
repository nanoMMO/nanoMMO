#include "client/sound/audio.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>  // NOLINT(build/c++17)
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/base/no_destructor.h"
#include "absl/memory/memory.h"
#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "absl/strings/str_split.h"
#endif

#include "client/platform/files.h"
#include "client/sound/ambience.h"

namespace nanommo {

std::string MusicFolder() { return AppFolder() + "music"; }

#ifdef __EMSCRIPTEN__

// The page's file system starts without the songs. NANOMMO_SONGS holds their
// names from the build, separated by commas.
std::vector<std::string> Songs() {
  std::vector<std::string> songs;
  for (std::string_view name :
       absl::StrSplit(NANOMMO_SONGS, ',', absl::SkipEmpty())) {
    songs.push_back(absl::StrCat(MusicFolder(), "/", name));
  }
  return songs;
}

SongFile Fetch(const std::string& song) {
  using File = std::pair<const std::string, SongFile>;
  // The elements stay in place, since the callbacks point to them.
  static absl::NoDestructor<std::map<std::string, SongFile>> files;
  const auto [file, first] = files->try_emplace(song, SongFile::kComing);
  if (first) {
    const std::string name = std::filesystem::path(song).filename().string();
    emscripten_async_wget_data(
        absl::StrCat("music/", name).c_str(), &*file,
        [](void* arg, void* data, int size) {
          auto& [path, state] = *static_cast<File*>(arg);
          std::error_code error;
          std::filesystem::create_directories(MusicFolder(), error);
          const bool saved = SaveFileData(path.c_str(), data, size);
          state = saved ? SongFile::kReady : SongFile::kMissing;
        },
        [](void* arg) {
          static_cast<File*>(arg)->second = SongFile::kMissing;
        });
  }
  return file->second;
}

#else

SongFile Fetch(const std::string& /*song*/) { return SongFile::kReady; }

std::vector<std::string> Songs() {
  std::vector<std::string> songs;
  // Phone builds have no music folder.
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(MusicFolder(), error)) {
    if (entry.path().extension() == ".ogg") {
      songs.push_back(entry.path().string());
    }
  }
  std::ranges::sort(songs);
  return songs;
}

#endif

std::optional<Samples> LoadMono(const std::string& path) {
  std::optional<std::pair<Samples, Samples>> both = LoadStereo(path);
  if (!both) {
    return std::nullopt;
  }
  Samples one(both->first.size());
  for (std::size_t i = 0; i < one.size(); ++i) {
    one[i] = 0.5f * (both->first[i] + both->second[i]);
  }
  return one;
}

void UseRecordings(Ambience& ambience) {
  if (auto rain = LoadStereo(SoundsFolder() + "/rain.ogg")) {
    ambience.UseRain(std::move(rain->first), std::move(rain->second));
  }
  if (auto fire = LoadStereo(SoundsFolder() + "/fire.ogg")) {
    ambience.UseFire(std::move(fire->first), std::move(fire->second));
  }
  if (auto gust = LoadStereo(SoundsFolder() + "/gust.ogg")) {
    ambience.UseGust(gust->first, gust->second);
  }
}

std::string SoundsFolder() { return AppFolder() + "sounds"; }

std::optional<std::pair<Samples, Samples>> LoadStereo(const std::string& path) {
  if (!Readable(path)) {
    return std::nullopt;
  }
  Wave wave = LoadWave(path.c_str());
  if (!IsWaveValid(wave)) {
    return std::nullopt;
  }
  WaveFormat(&wave, kRate, 32, 2);
  float* both = LoadWaveSamples(wave);
  std::pair<Samples, Samples> channels;
  channels.first.resize(wave.frameCount);
  channels.second.resize(wave.frameCount);
  for (std::size_t i = 0; i < wave.frameCount; ++i) {
    channels.first[i] = both[2 * i];
    channels.second[i] = both[2 * i + 1];
  }
  UnloadWaveSamples(both);
  UnloadWave(wave);
  return channels;
}

absl::StatusOr<std::unique_ptr<AudioDevice>> AudioDevice::Create() {
  InitAudioDevice();
  if (!IsAudioDeviceReady()) {
    return absl::UnavailableError("couldn't open the audio device");
  }
  return absl::WrapUnique(new AudioDevice());
}

AudioDevice::~AudioDevice() { CloseAudioDevice(); }

absl::StatusOr<std::unique_ptr<Track>> Track::Load(
    const AudioDevice& /*device*/, const std::string& path) {
  Music music = LoadMusicStream(path.c_str());
  if (!IsMusicValid(music)) {
    return absl::NotFoundError(absl::StrCat("couldn't load ", path));
  }
  // raylib loops music by default.
  music.looping = false;
  return absl::WrapUnique(new Track(music));
}

Track::~Track() { UnloadMusicStream(music_); }

void Track::Play() { PlayMusicStream(music_); }

bool Track::playing() const { return IsMusicStreamPlaying(music_); }

void Track::Seek(float seconds) {
  SeekMusicStream(
      music_, std::clamp(seconds, 0.0f, 0.95f * GetMusicTimeLength(music_)));
}

void Track::SetVolume(float volume) { SetMusicVolume(music_, volume); }

void Track::Update() { UpdateMusicStream(music_); }

std::vector<float> Interleaved(const Samples& left, const Samples& right) {
  std::vector<float> both(2 * left.size());
  for (std::size_t i = 0; i < left.size(); ++i) {
    both[2 * i] = left[i];
    both[2 * i + 1] = right[i];
  }
  return both;
}

namespace {

// AudioCallback has no user pointer.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
Mixer* playing = nullptr;

void Pull(void* buffer, unsigned int frames) {
  // Kept, since the audio thread shouldn't allocate.
  static absl::NoDestructor<std::vector<float>> left;
  static absl::NoDestructor<std::vector<float>> right;
  left->resize(frames);
  right->resize(frames);
  playing->Fill(*left, *right);
  auto* both = static_cast<float*>(buffer);
  for (std::size_t i = 0; i < frames; ++i) {
    both[2 * i] = (*left)[i];
    both[2 * i + 1] = (*right)[i];
  }
}

}  // namespace

std::unique_ptr<Output> Output::Open(const AudioDevice& /*device*/,
                                     Mixer& mixer) {
  playing = &mixer;
  auto output = absl::WrapUnique(new Output(LoadAudioStream(kRate, 32, 2)));
  SetAudioStreamCallback(output->stream_, Pull);
  PlayAudioStream(output->stream_);
  return output;
}

// UnloadAudioStream() waits for a running callback.
Output::~Output() {
  UnloadAudioStream(stream_);
  playing = nullptr;
}

void Output::SetVolume(float volume) { SetAudioStreamVolume(stream_, volume); }

namespace {

// Samples per channel, about 46 ms.
constexpr int kStreamBuffer = 2048;

}  // namespace

std::unique_ptr<Stream> Stream::Open(const AudioDevice& /*device*/) {
  SetAudioStreamBufferSizeDefault(kStreamBuffer);
  auto stream = absl::WrapUnique(new Stream(LoadAudioStream(kRate, 32, 2)));
  stream->left_.resize(kStreamBuffer);
  stream->right_.resize(kStreamBuffer);
  stream->both_.resize(2 * kStreamBuffer);
  PlayAudioStream(stream->stream_);
  return stream;
}

Stream::~Stream() { UnloadAudioStream(stream_); }

void Stream::Feed(
    const std::function<void(std::span<float>, std::span<float>)>& fill) {
  while (IsAudioStreamProcessed(stream_)) {
    std::fill(left_.begin(), left_.end(), 0.0f);
    std::fill(right_.begin(), right_.end(), 0.0f);
    fill(left_, right_);
    // Interleaved for raylib.
    for (std::size_t i = 0; i < left_.size(); ++i) {
      both_[2 * i] = left_[i];
      both_[2 * i + 1] = right_[i];
    }
    UpdateAudioStream(stream_, both_.data(), kStreamBuffer);
  }
}

void Stream::SetVolume(float volume) { SetAudioStreamVolume(stream_, volume); }

}  // namespace nanommo
