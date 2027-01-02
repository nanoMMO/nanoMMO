#ifndef NANOMMO_CLIENT_RENDER_TALK_VIEW_H_
#define NANOMMO_CLIENT_RENDER_TALK_VIEW_H_

#include <optional>
#include <span>

#include <raylib.h>

#include "client/render/camera.h"
#include "common/terrain/ground.h"

namespace nanommo {

/// What stands round two people who talk. `furniture` is what the camera stays
/// behind, such as stalls and lamp posts. `inside` is the house of the player
/// from HouseCut, or -1, and `aspect` the width of the picture over its height.
struct TalkPlace {
  const WorldGround& ground;
  std::span<const Bulk> bulks;
  std::span<const BoundingBox> furniture;
  int inside = -1;
  float aspect = 16.0f / 9.0f;
};

/// Whether both are in the picture, neither in front of the other, and `them`
/// with no wall before them and from the side or the front. They face the
/// player. Places of their feet.
bool ShowsBoth(const Camera3D& camera, Vector3 you, Vector3 them,
               const TalkPlace& place);

struct TalkTurn {
  float radians = 0.0f;
  /// The camera once it has turned.
  FollowCamera settled;
};

/// How the camera has to turn round the player to show both, or nullopt if it
/// does already or can't. Takes the shortest turn, or one up to 8 degrees
/// longer for each meter more between the camera and the player, and up to 40
/// degrees longer for each of the two who comes out from behind furniture.
/// Settles the camera in up to 36 directions, which takes up to 4 ms in a town.
///
/// ```
///      ####|  * now          them o
///      ####|  you o                \     * turned
///      ####|      \                 \  /
///      ####|       them              o you
/// ```
std::optional<TalkTurn> TurnToShowBoth(const FollowCamera& camera, Vector3 you,
                                       Vector3 them, const TalkPlace& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TALK_VIEW_H_
