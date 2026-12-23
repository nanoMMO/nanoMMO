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
#include "client/render/login_scene.h"
#include "client/render/renderer.h"
#include "client/sound/ambience.h"
#include "client/sound/audio.h"
#include "client/sound/jukebox.h"
#include "client/sound/sound.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "client/sound/strikes.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

// Signal path. Everything ends in the raylib mixer.
//
//   steps, skills --Hear()--> Heard{volume, pan} --> Soundboard --Clip-----+
//   land, sky, fires, falls --> Hearing --> Ambience::Fill ------Stream--->+
//   music/*.ogg --> Playlist, Jukebox ---------------------------Track---->+
//                                                                          |
//                                    device <-- SetMasterVolume <-- mixer -+
//
// Hear() attenuates by distance to the player, 1/d past kNear and 0 from kFar
// on, and pans by the angle to the camera's right. Clips are synthesized at
// startup, except for sounds/teleport.ogg. The ambience is mixed per frame.

/// Music, ambience and sound effects. Silent without an audio device.
class Sounds {
 public:
  explicit Sounds(const Content& content);

  void Reload(const Content& content);

  /// Updates the ambience and plays steps, skills and thunder for this frame.
  void Hear(Renderer& renderer, const Terrain& terrain, int land, Vector3 here,
            const Camera3D& eye, protocol::Sky sky,
            const GraphicsSettings& graphics);

  /// The same for the login scene.
  void HearLogin(LoginScene& scene);

  /// Once per frame. Streams the music and the ambience.
  void Play(float seconds, bool in_world, bool covering, int land,
            const SoundSettings& sound);

  /// Plays when a chat line mentions the player.
  void Mention();

 private:
  std::unique_ptr<AudioDevice> audio_;
  /// Logs an error and stays silent if the file doesn't load.
  void PlaySong(size_t index);
  /// Rebuilds arms_, foes_ and blows_.
  void Learn(const Content& content);
  SkillUse UseOf(const Figure& figure,
                 const std::vector<Figure>& figures) const;

  /// Material and weapon of a monster kind.
  struct Foe {
    Substance substance = Substance::kFlesh;
    Arm arm = Arm::kSword;
  };

  std::vector<std::string> songs_;
  std::optional<Playlist> playlist_;
  std::unique_ptr<Track> music_;
  Jukebox jukebox_;
  std::unique_ptr<Soundboard> soundboard_;
  Footsteps footsteps_;
  Casts casts_;
  std::map<uint32_t, Foe> foes_;
  /// By item id.
  std::map<uint32_t, Arm> arms_;
  /// Seconds from the start of a skill to its first hit, by skill id.
  std::map<uint32_t, float> blows_;
  Passage passage_;
  std::unique_ptr<Ambience> ambience_;
  std::unique_ptr<Stream> ambience_stream_;
  Hearing hearing_;
  bool at_login_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_SOUNDS_H_
