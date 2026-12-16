#ifndef NANOMMO_CLIENT_UI_HOTBAR_H_
#define NANOMMO_CLIENT_UI_HOTBAR_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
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

/// The skills, the swing on Space and the others on 1 to 9, then a row above on
/// Shift, along the bottom on a computer or round the attack button on touch.
/// They start in level order, and dragging one onto another swaps them.
class Hotbar {
 public:
  /// A row's worth of number keys.
  static constexpr int kRow = 9;
  static constexpr int kMostSlots = 2 * kRow;

  explicit Hotbar(const SkillTable& skills);

  /// Each skill in its slot in the player's order, or none before its level. A
  /// single-target skill is red until a target is picked, by id in target, or
  /// target_player for a duel or war foe, whom the server runs them up to.
  std::vector<HotbarSlot> Slots(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player = 0) const;

  /// Draws the bar up from its bottom middle, with icons, keys and cooldowns,
  /// or for a skill not yet known the level it needs, or Learn. Returns the
  /// skill used by key or click.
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

  /// Puts the skills the player's designed, as the world has them, after the
  /// others while there's room, with the names they gave them, and takes out
  /// those they haven't. Returns whether it put one in or took one out.
  bool Know(const SkillTable& skills, const protocol::World& world);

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

#endif  // NANOMMO_CLIENT_UI_HOTBAR_H_
