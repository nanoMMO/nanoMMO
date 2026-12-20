#ifndef NANOMMO_CLIENT_UI_HOTBAR_H_
#define NANOMMO_CLIENT_UI_HOTBAR_H_

#include <imgui.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What a skill dragged from the hotbar or the skills window carries, as the
/// payload kSkillPayload names: the bar's slot it came from, or -1 from the
/// window, the skill, and where on it the mouse took hold of it.
inline constexpr char kSkillPayload[] = "SKILL";
struct DraggedSkill {
  int slot = -1;
  uint32_t skill = 0;
  ImVec2 grab;
};

/// A skill's colour, which its icon's in: its first fx's, as it looks in the
/// world, or else the paper of the words.
ImU32 SkillColor(const skills::Skill& skill);

/// A line on what the skill is, under its name, as its tooltip and the skills
/// window show it.
std::string SkillLine(const skills::Skill& skill);

/// A skill in its slot, as both drawings of the hotbar show it: none in an
/// empty slot, or in one kept for a skill this character hasn't learnt, as
/// another of the player's might have.
struct HotbarSlot {
  const skills::Skill* skill = nullptr;
  /// The swing, on Space, or the attack button.
  bool swing = false;
  /// A skill that hits one monster, while none is picked, which shows red.
  bool no_target = false;
  /// How long until it's ready again, in milliseconds, or 0.
  uint32_t cooling = 0;
};

/// The swing on Space and the skills the player puts on 1 to 9, then a row
/// above on Shift, along the bottom on a computer or round the attack button
/// on touch. A skill goes on from the skills window, dragging one onto another
/// swaps them, and dropping one on the window takes it off. A player without
/// an order of their own gets the skills they've learnt, in level order.
class Hotbar {
 public:
  /// A row's worth of number keys.
  static constexpr int kRow = 9;
  static constexpr int kMostSlots = 2 * kRow;

  /// The skills, which live as long as the bar does, and the emotes, which go
  /// on it as skills do, by EmoteSkill of their ids.
  explicit Hotbar(const SkillTable& skills,
                  const std::map<uint32_t, skills::Emote>& emotes = {});

  /// The emotes as skills, by their ids where skills go, for the skills
  /// window.
  const std::map<uint32_t, skills::Skill>& emotes() const { return emotes_; }

  /// The skill, from the skills file, or one the player designed, by the name
  /// they gave it, or null.
  const skills::Skill* Find(uint32_t id) const;

  /// The skills the player has learnt that go on the bar, from the lowest
  /// level up, and the ones they designed after them. The swing, which is
  /// Space's, the swings that follow it and fishing's aren't among them.
  std::vector<const skills::Skill*> Learnt(const protocol::World& world) const;

  /// The key the skill's on, such as 3 or s3, or none while it's off the bar.
  std::optional<std::string> KeyOf(uint32_t skill) const;

  /// Puts the skill in the slot, from 0, swapping it with the one there when
  /// it was in another, and takes it off the bar for a slot below 0.
  void Place(uint32_t skill, int slot);

  /// Puts the skill in the first empty slot, while there's one and it isn't
  /// on the bar already.
  void Add(uint32_t skill);

  /// Empties the slot.
  void Remove(int slot);

  /// The swing first, when there's one, and then each of the bar's slots, a
  /// skill in each the player has learnt. A single-target skill is red until a
  /// target is picked, by id in target, or target_player for a duel or war
  /// foe, whom the server runs them up to.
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

  /// Keeps the names the player gave the skills they designed, as the world
  /// has them, and fills the bar with the skills they've learnt once, the
  /// first time the world says what those are after Arrange was given no
  /// order. Returns the skills for the bar learnt since it was last called,
  /// leaving out the ones the player knew when they came into the world.
  std::vector<uint32_t> Know(const protocol::World& world);

  /// The skills in the slots after the swing, by their ids, 0 for an empty
  /// one, up to the last that's full.
  std::vector<uint32_t> Order() const;

  /// Puts the skills in their slots, as the player left them, leaving out any
  /// the content doesn't have. With none, the bar fills as Know says.
  void Arrange(const std::vector<uint32_t>& order);

  /// Whether the slots have changed since this was last asked.
  bool TakeRearranged();

  /// Where the bar was drawn last, the slots and the room round them, for what
  /// goes beside and over it.
  const Box& box() const { return box_; }

 private:
  Box box_;
  const SkillTable* skills_;
  /// The skills that don't go on the bar: the swings that follow the swing,
  /// and fishing's, with the swing, which is Space's.
  std::set<uint32_t> barred_;
  /// The swing, on Space, or 0.
  uint32_t swing_ = 0;
  /// The skills in the slots, by id, 0 for an empty one.
  std::array<uint32_t, kMostSlots> slots_{};
  /// The skills the player designed, with the names they gave them.
  std::map<uint32_t, skills::Skill> designed_;
  std::map<uint32_t, skills::Skill> emotes_;
  /// Waiting to fill with the skills learnt, as Know does.
  bool unfilled_ = false;
  /// The skills for the bar the player knew when Know was last called, once
  /// the world has said.
  std::optional<std::set<uint32_t>> learnt_;
  bool rearranged_ = false;
  /// Which page of the skills the arcs show.
  std::size_t page_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HOTBAR_H_
