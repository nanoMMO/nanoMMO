#ifndef NANOMMO_CLIENT_SOUND_AUDIO_H_
#define NANOMMO_CLIENT_SOUND_AUDIO_H_

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"

#include "client/sound/mixer.h"
#include "client/sound/synth.h"

namespace nanommo {

std::string MusicFolder();

/// Song paths, sorted by name.
std::vector<std::string> Songs();

enum class SongFile { kReady, kComing, kMissing };

/// In a browser, downloads the song on the first call. Poll until it isn't
/// kComing.
SongFile Fetch(const std::string& song);

std::string SoundsFolder();

/// Resampled to kRate. nullopt if the file is missing. Works without an audio
/// device.
std::optional<std::pair<Samples, Samples>> LoadStereo(const std::string& path);

/// Downmix to mono.
std::optional<Samples> LoadMono(const std::string& path);

class Ambience;

/// Loads the weather recordings from the sounds folder.
void UseRecordings(Ambience& ambience);

/// raylib audio device. Single instance, opened after the window and closed
/// before it.
class AudioDevice {
 public:
  /// Unavailable without a sound card, such as in a container.
  static absl::StatusOr<std::unique_ptr<AudioDevice>> Create();
  ~AudioDevice();

  AudioDevice(const AudioDevice&) = delete;
  AudioDevice& operator=(const AudioDevice&) = delete;

 private:
  AudioDevice() = default;
};

/// Interleaved stereo for raylib.
std::vector<float> Interleaved(const Samples& left, const Samples& right);

/// Streamed music file.
class Track {
 public:
  /// Requires an open device.
  static absl::StatusOr<std::unique_ptr<Track>> Load(const AudioDevice& device,
                                                     const std::string& path);
  ~Track();

  Track(const Track&) = delete;
  Track& operator=(const Track&) = delete;

  void Play();

  bool playing() const;

  /// [0, 1].
  void SetVolume(float volume);

  /// Refills the buffers. Call once per frame.
  void Update();

 private:
  explicit Track(Music music) : music_(music) {}

  Music music_;
};

/// Plays a Mixer. raylib's device thread pulls samples from it, with a latency
/// of one device buffer. Single instance.
class Output {
 public:
  static std::unique_ptr<Output> Open(const AudioDevice& device, Mixer& mixer);
  ~Output();

  Output(const Output&) = delete;
  Output& operator=(const Output&) = delete;

  /// [0, 1].
  void SetVolume(float volume);

 private:
  explicit Output(AudioStream stream) : stream_(stream) {}

  AudioStream stream_;
};

/// Procedural stream filled from the main thread, for the ambience.
class Stream {
 public:
  static std::unique_ptr<Stream> Open(const AudioDevice& device);
  ~Stream();

  Stream(const Stream&) = delete;
  Stream& operator=(const Stream&) = delete;

  /// Call once per frame. `fill` writes the next samples of both channels.
  void Feed(
      const std::function<void(std::span<float>, std::span<float>)>& fill);

  /// [0, 1].
  void SetVolume(float volume);

 private:
  explicit Stream(AudioStream stream) : stream_(stream) {}

  AudioStream stream_;
  std::vector<float> left_;
  std::vector<float> right_;
  std::vector<float> both_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_AUDIO_H_
