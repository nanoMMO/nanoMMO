#ifndef NANOMMO_CLIENT_CINEMATICS_CINEMA_H_
#define NANOMMO_CLIENT_CINEMATICS_CINEMA_H_

#include <optional>

#include <raylib.h>
#include "absl/status/status.h"

#include "client/cinematics/reel.h"
#include "client/cinematics/shot_view.h"
#include "client/figures/animator.h"
#include "client/render/renderer.h"
#include "client/render/standing_glass.h"
#include "client/render/wires.h"
#include "common/content/cinematics.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Plays a cinematic in the renderer of the game, over the land that the player
/// is in. The game goes on behind it, and the figures come back at the end.
///
/// ```
///   Reel      phase, shot, film time -----> CinemaScreen, Sounds
///     |
///     v       one for each shot
///   ShotView  figures, camera, sky -------> Renderer
/// ```
class Cinema {
 public:
  Cinema(Renderer& renderer, StandingGlass& glass)
      : renderer_(renderer), glass_(glass) {}

  /// Fails for a shot that names what the land hasn't got, before the screen
  /// gets dark. `you` plays the players with Player.you, and may be nullptr.
  /// The content and the terrain are those of the land, until idle().
  absl::Status Start(cinematics::Cinematic cinematic, const Content& content,
                     const Terrain& terrain, const protocol::Player* you);

  /// See Reel::JumpTo().
  void JumpTo(int shot);

  void Next() { reel_.Next(); }
  void Skip() { reel_.Skip(); }

  /// Back to the game without a fade. For a player who leaves the land.
  void Stop();

  /// Moves on, and hands the scene to the renderer while showing(). The look
  /// and the place are those of the wires, see StandingGlass::Update().
  void Update(float seconds, bool tall, WireLook own, Vector2 here);

  bool idle() const { return reel_.idle(); }
  /// Whether the player has to wait with the controls.
  bool playing() const {
    return !idle() && reel_.phase() != Reel::Phase::kReturning;
  }
  /// Whether the scene is in place of the game's.
  bool showing() const { return view_.has_value(); }
  const Reel& reel() const { return reel_; }
  /// Unset for the sky of the world.
  bool has_sky() const { return view_ && view_->sky().has_value(); }

 private:
  /// Leaves the land without figures and effects, as at the start of a shot.
  void Clear();
  cinema::ShotView& Open(int shot);

  Renderer& renderer_;
  StandingGlass& glass_;
  const Content* content_ = nullptr;
  const Terrain* terrain_ = nullptr;
  Reel reel_;
  /// Apart from the game's, which has the figures of the world.
  std::optional<Animator> animator_;
  std::optional<cinema::ShotView> view_;
  /// Index of the shot in view_.
  int shot_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_CINEMATICS_CINEMA_H_
