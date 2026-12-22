#ifndef NANOMMO_CLIENT_APP_SOUNDS_H_
#define NANOMMO_CLIENT_APP_SOUNDS_H_

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/login_scene.h"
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

/// What the game plays. Without a sound card, as in a container, it's silent.
class Sounds {
 public:
  explicit Sounds(const Content& content);

  /// For content read again.
  void Reload(const Content& content);

  /// From where the player stands, under the sky as it's shown.
  void Hear(Renderer& renderer, const Terrain& terrain, int land, Vector3 here,
            const Camera3D& eye, protocol::Sky sky,
            const GraphicsSettings& graphics);

  /// From where the login screens' camera is, by the volcano or the campfire.
  void HearLogin(LoginScene& scene);

  /// Call it once the frame is drawn.
  void Play(float seconds, bool in_world, bool covering, int land,
            const SoundSettings& sound);

  /// For a chat line with the player's name in it.
  void Mention();

 private:
  std::unique_ptr<AudioDevice> audio_;
  /// Logs an error for one it can't load, and leaves the music quiet.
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
  bool at_login_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SOUNDS_H_
