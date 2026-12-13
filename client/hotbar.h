#ifndef NANOMMO_CLIENT_HOTBAR_H_
#define NANOMMO_CLIENT_HOTBAR_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "client/animator.h"
#include "client/touch.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A skill in its slot, as both drawings of the hotbar show it.
struct HotbarSlot {
  const skills::Skill* skill = nullptr;
  /// The swing, on Space, or the attack button.
  bool swing = false;
  /// Whether the player knows it, and whether they've reached its level, so
  /// that a trainer would teach it.
  bool known = false;
  bool reached = false;
  /// A skill that hits one monster, while none is picked, which shows red.
  bool no_target = false;
  /// How long until it's ready again, in milliseconds, or 0.
  uint32_t cooling = 0;
};

/// The skills, the swing first, on Space, then the others, each on a number
/// key, 1 for the first, and so on, up to nine, and then a row above it, on
/// the same keys with Shift. On a computer they're along the bottom of the
/// screen, and on a touch screen, round the attack button.
/// They start in the order of their levels, and the player drags one onto
/// another on the bar to swap them.
class Hotbar {
 public:
  /// A row's worth of number keys.
  static constexpr int kRow = 9;
  static constexpr int kMostSlots = 2 * kRow;

  explicit Hotbar(const SkillTable& skills);

  /// Each skill in its slot, in the player's order, the swing first, with
  /// what it shows, or none until the player's level has come. A skill that
  /// hits one monster is red while they've picked none, by its id in target,
  /// or the player in target_player, an opponent in a duel or an enemy at
  /// war, as the server runs them up to the one they picked, however far.
  std::vector<HotbarSlot> Slots(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player = 0) const;

  /// Draws the bar, up from its bottom middle, with each skill's icon and its
  /// key, and how long until it's ready, or, while the player doesn't know it,
  /// the level it needs, or Learn once they've reached it. Returns the skill
  /// the player used, with its key or a click.
  std::optional<uint32_t> Build(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player, Vector2 bottom_middle);

  /// Draws the swing on the attack button, and the other skills on the arcs
  /// round it, a page at a time, as the bar draws them, and the page's button
  /// when there's more than one. Returns the skill the player tapped.
  std::optional<uint32_t> BuildArcs(const std::vector<Figure>& figures,
                                    const protocol::World& world,
                                    uint32_t target, uint32_t target_player,
                                    const TouchControls& controls);

  /// The skills after the swing, by their ids, in their slots' order.
  std::vector<uint32_t> Order() const;

  /// Puts the skills in the order, as the player left them: the ones it names
  /// first, in its order, and any it doesn't after them, as they were.
  void Arrange(const std::vector<uint32_t>& order);

  /// Whether the player has swapped two skills since this was last asked.
  bool TakeRearranged();

 private:
  std::vector<skills::Skill> slots_;
  /// Whether the first slot is the swing.
  bool swing_ = false;
  bool rearranged_ = false;
  /// Which page of the skills the arcs show.
  std::size_t page_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_HOTBAR_H_
