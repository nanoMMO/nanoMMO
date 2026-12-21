#ifndef NANOMMO_CLIENT_APP_SOUNDS_H_
#define NANOMMO_CLIENT_APP_SOUNDS_H_

#include <cstddef>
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
#include "client/sound/sound.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// What the game plays, which is the music, the weather and the time of day as
/// sound all the time, and the steps, the skills and the gates from where they
/// happen. Without a sound card, as in a container, the game plays on in
/// silence.
class Sounds {
 public:
  explicit Sounds(const Content& content);

  /// The skills' sounds and the monsters' swings, from content read again.
  void Reload(const Content& content);

  /// What the player hears of the world in this frame, from where they stand,
  /// with the eye's right to their right, under the sky as it's shown.
  void Hear(Renderer& renderer, const Terrain& terrain, int land, Vector3 here,
            const Camera3D& eye, protocol::Sky sky,
            const GraphicsSettings& graphics);

  /// Plays the music, the ambience and the passages through gates at the
  /// volumes of the settings, once the frame is drawn. Out of the world, the
  /// ambience fades to quiet.
  void Play(float seconds, bool in_world, bool covering, int land,
            const SoundSettings& sound);

  /// The chime of a line in the chat with the player's name in it.
  void Mention();

 private:
  std::unique_ptr<AudioDevice> audio_;
  /// Plays song `index`, or says why it can't and leaves the music quiet.
  void PlaySong(size_t index);

  std::vector<std::string> songs_;
  std::optional<Playlist> playlist_;
  std::unique_ptr<Track> music_;
  Jukebox jukebox_;
  std::unique_ptr<Soundboard> soundboard_;
  Footsteps footsteps_;
  Casts casts_;
  Passage passage_;
  std::unique_ptr<Ambience> ambience_;
  std::unique_ptr<Stream> ambience_stream_;
  Hearing hearing_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SOUNDS_H_
