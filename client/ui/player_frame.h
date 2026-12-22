#ifndef NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
#define NANOMMO_CLIENT_UI_PLAYER_FRAME_H_

#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/telegraphs.h"
#include "client/platform/touch.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/content/monsters.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Your face, level, health and experience.
class PlayerFrame {
 public:
  PlayerFrame() = default;

  static constexpr int kPortraitPixels = 192;

  /// Draws the portrait, before the frame.
  void Render(const Renderer& renderer);

  /// Returns whether the player clicked it.
  bool Draw(const std::vector<Figure>& figures, const protocol::World& world,
            const Box& place) const;

  bool DrawBeside(const std::vector<Figure>& figures,
                  const protocol::World& world, const Box& hotbar) const;

 private:
  Offscreen portrait_{kPortraitPixels, kPortraitPixels};
  bool rendered_ = false;
};

/// The monster you picked, or in a duel, the player.
class TargetFrame {
 public:
  void Render(const Renderer& renderer, uint32_t target,
              uint32_t target_player);

  /// The woodcut shows a boss's phases, and the blow a monster winds up.
  bool Draw(const std::vector<Figure>& figures, uint32_t target,
            uint32_t target_player, const Box& place,
            const MonsterTable& monsters,
            const std::map<uint32_t, Telegraph>& telegraphs) const;

 private:
  Offscreen portrait_{PlayerFrame::kPortraitPixels,
                      PlayerFrame::kPortraitPixels};
  uint32_t rendered_ = 0;
  bool monster_ = false;
};

/// For a figure standing at the middle, facing along z.
Camera3D PortraitCamera(const Figure& figure);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
