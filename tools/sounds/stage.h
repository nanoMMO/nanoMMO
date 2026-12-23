#ifndef NANOMMO_TOOLS_SOUNDS_STAGE_H_
#define NANOMMO_TOOLS_SOUNDS_STAGE_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "client/figures/animator.h"
#include "client/figures/blows.h"
#include "client/sound/foley.h"
#include "client/sound/soundboard.h"
#include "client/sound/soundscape.h"
#include "client/sound/synth.h"
#include "common/content/content.h"

namespace nanommo::sounds {

/// Scripted scene that yields figures by time, without a server or a window.
class Stage {
 public:
  /// Seconds.
  static constexpr float kStep = 1.0f / 60.0f;

  struct Act {
    enum class Kind { kStand, kGo, kCast, kSwing, kDie };
    /// Seconds from the start of the scene.
    float from = 0.0f;
    Kind kind = Kind::kStand;
    /// Destination of kGo, in meters.
    float x = 0.0f;
    float z = 0.0f;
    bool run = true;
    /// For kCast.
    uint32_t skill = 0;
    /// Monster id.
    uint32_t target = 0;
  };

  struct Actor {
    uint32_t id = 0;
    bool you = false;
    bool monster = false;
    uint32_t kind = 0;
    uint32_t weapon = 0;
    float x = 0.0f;
    float z = 0.0f;
    std::vector<Act> acts;
  };

  Stage(const Content& content, std::vector<Actor> actors);

  std::vector<Figure> At(float seconds) const;

  /// Player hits in (from, to]. `figures` are those at `to`.
  std::vector<Contact> Contacts(float from, float to,
                                const std::vector<Figure>& figures) const;

  /// Footfalls from the rig.
  std::optional<Gait> GaitOf(const Figure& figure) const;

 private:
  float SpeedOf(const Actor& actor, bool run) const;

  const Content& content_;
  std::vector<Actor> actors_;
};

/// Renders the scene through Soundboard and Mixer at 60 frames a second.
Stereo Render(const Content& content, const Stage& stage, Ground ground,
              float seconds);

/// Scene of 20 s with six players against two horses and a boar.
std::vector<Stage::Actor> MeadowsFight(const Content& content);

}  // namespace nanommo::sounds

#endif  // NANOMMO_TOOLS_SOUNDS_STAGE_H_
