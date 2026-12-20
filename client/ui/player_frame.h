#ifndef NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
#define NANOMMO_CLIENT_UI_PLAYER_FRAME_H_

#include <raylib.h>

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// You: your face in a ring, your level, your health and how far you are into
/// your level, beside the hotbar on a computer, and on a touch screen in the
/// top left, with your name.
class PlayerFrame {
 public:
  PlayerFrame() = default;

  /// The portrait's size, in pixels, twice what it's shown at on most
  /// screens, so that it's sharp on the rest.
  static constexpr int kPortraitPixels = 192;

  /// Draws your head and shoulders into the portrait, before the frame, as
  /// you look now.
  void Render(const Renderer& renderer);

  /// Draws the frame, from its top left corner. Returns whether the player
  /// clicked it, which opens the character window.
  bool Draw(const std::vector<Figure>& figures, const protocol::World& world,
            Vector2 corner) const;

  /// Draws it round the hotbar, by the box it was drawn in: the portrait on
  /// its left, and your health and experience over its slots. Returns whether
  /// the portrait was clicked.
  bool DrawBeside(const std::vector<Figure>& figures,
                  const protocol::World& world, const Box& hotbar) const;

 private:
  Offscreen portrait_{kPortraitPixels, kPortraitPixels};
  bool rendered_ = false;
};

/// The monster you picked, by its id, or in a duel, the player, by theirs,
/// with its face, name, level and health, from its top left corner, under the
/// compass, while there's one.
class TargetFrame {
 public:
  /// Draws the head of what's picked into the portrait, before the frame, as
  /// it looks now.
  void Render(const Renderer& renderer, uint32_t target,
              uint32_t target_player);

  /// Returns whether it was clicked.
  bool Draw(const std::vector<Figure>& figures, uint32_t target,
            uint32_t target_player, Vector2 corner) const;

 private:
  Offscreen portrait_{PlayerFrame::kPortraitPixels,
                      PlayerFrame::kPortraitPixels};
  // What the portrait has, by its id and whether it's a monster.
  uint32_t rendered_ = 0;
  bool monster_ = false;
};

/// Close up on the head of a figure, a little from one side, as portraits
/// are, for one standing at the middle facing along z, by its height.
Camera3D PortraitCamera(const Figure& figure);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
