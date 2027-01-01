#ifndef NANOMMO_CLIENT_APP_SOUNDS_H_
#define NANOMMO_CLIENT_APP_SOUNDS_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/renderer.h"
#include "client/sound/ambience.h"
#include "client/sound/audio.h"
#include "client/sound/ducking.h"
#include "client/sound/jukebox.h"
#include "client/sound/loops.h"
#include "client/sound/score.h"
#include "client/sound/sound.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "common/content/cinematics.h"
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
///  music/*.ogg --> Programs, Jukebox -- x Score x Ducking ------Track---->+
///  song of a cinematic ------------------------- x Score -------Track---->+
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
            const Camera3D& eye, const protocol::Sky& sky);

  /// Hum of a terminal in use, from 0 to 1, at a distance in meters. Call after
  /// Hear().
  void Hum(float level, float away);

  /// Hear() behind the login screens, at a fixed time without weather.
  void HearLogin(Renderer& renderer, const Terrain& terrain, int land,
                 Vector3 here);

  /// Plays the song of a cinematic in place of the music, until nullptr. Call
  /// before Play().
  void Accompany(const cinematics::Cinematic* cinematic);

  void Play(float seconds, bool in_world, bool covering,
            const Programs::Place& place, const SoundSettings& sound);

  void PickUp();

  void Mention();

 private:
  std::unique_ptr<AudioDevice> audio_;
  /// Logs an error and stays silent if the file doesn't load.
  void PlaySong(size_t index);
  void PlayMusic(Programs& programs, float seconds, bool in_world,
                 const Programs::Place& place, float gain);
  void PlayScore(float seconds, float gain);
  /// Lowers the music near a musician who is heard over the effects.
  void Duck(float seconds, const SoundSettings& sound);
  void Open(const Content& content);
  void HearFigures(Renderer& renderer, const Terrain& terrain, int land,
                   Vector3 here, Vector3 right);

  std::vector<std::string> songs_;
  std::optional<Programs> programs_;
  /// The song to start once Fetch() has it.
  std::optional<size_t> coming_;
  size_t song_ = 0;
  std::unique_ptr<Track> music_;
  /// The song of the place before, as it fades out.
  std::unique_ptr<Track> leaving_;
  Jukebox jukebox_;
  /// Path of the song that is wanted, or empty, and that of score_music_.
  std::string score_song_;
  std::string score_loaded_;
  float score_from_ = 0.0f;
  float score_volume_ = 1.0f;
  std::unique_ptr<Track> score_music_;
  Score score_;
  Ducking ducking_;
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
