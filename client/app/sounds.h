#ifndef NANOMMO_CLIENT_APP_SOUNDS_H_
#define NANOMMO_CLIENT_APP_SOUNDS_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/renderer.h"
#include "client/sound/ambience.h"
#include "client/sound/audio.h"
#include "client/sound/jukebox.h"
#include "client/sound/loops.h"
#include "client/sound/sound.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Music, ambience and sound effects. Silent without an audio device.
///
/// ```
///  figures, contacts --> Soundboard --> Mixer ------------------Output--->+
///  land, sky, fires, falls --> Hearing --> Ambience::Fill --+---Stream--->+
///  automatons, fountains --> HeardLoop --> Loops::Fill -----+             |
///  music/*.ogg --> Playlist, Jukebox ---------------------------Track---->+
///                                                                         |
///                        device <-- SetMasterVolume <-- raylib's mixer <--+
/// ```
///
/// Hear() attenuates by distance to the player, 1/d past kNear and 0 from kFar
/// on, or by Carries() for a loop, and pans by the angle to the camera's right.
/// The soundboard synthesizes its takes on a worker thread when they are first
/// needed, except for sounds/teleport.ogg. The violin's loop is synthesized on
/// another at startup, and is silent in a browser. The ambience is mixed per
/// frame.
class Sounds {
 public:
  explicit Sounds(const Content& content);

  void Reload(const Content& content);

  void Hear(Renderer& renderer, const Terrain& terrain, int land, Vector3 here,
            const Camera3D& eye, protocol::Sky sky,
            const GraphicsSettings& graphics);

  /// Hum of a terminal in use, from 0 to 1, at a distance in meters. Call after
  /// Hear().
  void Hum(float level, float away);

  /// Hear() behind the login screens, at a fixed time without weather.
  void HearLogin(Renderer& renderer, const Terrain& terrain, int land,
                 Vector3 here, const GraphicsSettings& graphics);

  void Play(float seconds, bool in_world, bool covering, int land,
            const SoundSettings& sound);

  void PickUp(bool gold);

  void Mention();

 private:
  std::unique_ptr<AudioDevice> audio_;
  /// Logs an error and stays silent if the file doesn't load.
  void PlaySong(size_t index);
  void Open(const Content& content);
  void HearFigures(Renderer& renderer, const Terrain& terrain, int land,
                   Vector3 here, Vector3 right);

  std::vector<std::string> songs_;
  std::optional<Playlist> playlist_;
  std::unique_ptr<Track> music_;
  Jukebox jukebox_;
  std::unique_ptr<Soundboard> soundboard_;
  /// Plays the mixer of soundboard_. Declared after it for the order of
  /// destruction.
  std::unique_ptr<Output> output_;
  Passage passage_;
  std::unique_ptr<Ambience> ambience_;
  std::unique_ptr<Loops> loops_;
  std::unique_ptr<Stream> ambience_stream_;
  Hearing hearing_;
  bool at_login_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SOUNDS_H_
