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

#include "client/sound/synth.h"

namespace nanommo {

std::string MusicFolder();

/// As paths, in name order.
std::vector<std::string> Songs();

std::string SoundsFolder();

/// At kRate, or std::nullopt without the file. It needs no audio device.
std::optional<std::pair<Samples, Samples>> LoadStereo(const std::string& path);

/// The two channels as one.
std::optional<Samples> LoadMono(const std::string& path);

class Ambience;

/// Plays the sounds folder's recordings in place of the made sounds.
void UseRecordings(Ambience& ambience);

/// There's one, opened after the window and closed before it.
class AudioDevice {
 public:
  /// An error where there's no sound card, such as in a container.
  static absl::StatusOr<std::unique_ptr<AudioDevice>> Create();
  ~AudioDevice();

  AudioDevice(const AudioDevice&) = delete;
  AudioDevice& operator=(const AudioDevice&) = delete;

 private:
  AudioDevice() = default;
};

/// A sample of each channel in turn, as raylib takes them.
std::vector<float> Interleaved(const Samples& left, const Samples& right);

/// A song, streamed from its file as it plays.
class Track {
 public:
  /// Loading needs the device open.
  static absl::StatusOr<std::unique_ptr<Track>> Load(const AudioDevice& device,
                                                     const std::string& path);
  ~Track();

  Track(const Track&) = delete;
  Track& operator=(const Track&) = delete;

  void Play();

  bool playing() const;

  /// From 0 to 1.
  void SetVolume(float volume);

  /// Call it each frame, or the buffer runs dry and the track goes quiet.
  void Update();

 private:
  explicit Track(Music music) : music_(music) {}

  Music music_;
};

/// A sound on a few voices, which lets it play again before it's over.
class Clip {
 public:
  static std::unique_ptr<Clip> Load(const AudioDevice& device,
                                    const Samples& samples, int voices);
  static std::unique_ptr<Clip> Load(const AudioDevice& device,
                                    const Stereo& sound, int voices);
  ~Clip();

  Clip(const Clip&) = delete;
  Clip& operator=(const Clip&) = delete;

  /// The pan goes from -1 to 1, the right, and a pitch of 2 is an octave up.
  void Play(float volume, float pan, float pitch);

 private:
  explicit Clip(Sound sound) : sound_(sound) {}

  static std::unique_ptr<Clip> Voiced(const Wave& wave, int voices);

  Sound sound_;
  std::vector<Sound> voices_;
  std::size_t next_ = 0;
};

/// Sound made as it plays, such as the rain.
class Stream {
 public:
  static std::unique_ptr<Stream> Open(const AudioDevice& device);
  ~Stream();

  Stream(const Stream&) = delete;
  Stream& operator=(const Stream&) = delete;

  /// Call it each frame. It asks for the next of the left and the right.
  void Feed(
      const std::function<void(std::span<float>, std::span<float>)>& fill);

  /// From 0 to 1.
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
