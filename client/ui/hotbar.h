#ifndef NANOMMO_CLIENT_UI_HOTBAR_H_
#define NANOMMO_CLIENT_UI_HOTBAR_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>

#include "client/figures/animator.h"
#include "client/platform/input.h"
#include "client/platform/touch.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Drag and drop payload. slot is -1 if dragged from the skills window.
inline constexpr char kSkillPayload[] = "SKILL";
struct DraggedSkill {
  int slot = -1;
  uint32_t skill = 0;
  ImVec2 grab;
};

/// What the skill does, and then the weapons that it takes, if it asks for
/// some.
std::vector<std::string> SkillLines(const skills::Skill& skill);

/// The lines as one paragraph.
std::string SkillText(const skills::Skill& skill);

/// skill is nullptr for an empty slot or a skill the character doesn't have.
struct HotbarSlot {
  const skills::Skill* skill = nullptr;
  /// The basic attack.
  bool swing = false;
  bool no_target = false;
  /// The server would refuse it with the weapons held.
  bool wrong_grip = false;
  /// Remaining cooldown in milliseconds, 0 if ready.
  uint32_t cooling = 0;
};

/// Two rows of slots, on 1 to 9 and 0, and on the same keys with Shift. The
/// basic attack is a skill like the others, and starts in the first slot.
class Hotbar {
 public:
  static constexpr int kRow = kHotbarKeys;
  static constexpr int kMostSlots = 2 * kRow;
  /// Points around the slots in box().
  static constexpr float kPadding = 12.0f;

  /// skills must outlive the hotbar. Emotes use their EmoteSkill ids. Starts
  /// as Arrange({}).
  explicit Hotbar(const SkillTable& skills,
                  const std::map<uint32_t, skills::Emote>& emotes = {},
                  const ResourceTable& resources = {});

  const std::map<uint32_t, skills::Skill>& emotes() const { return emotes_; }

  /// Includes designed skills. nullptr if unknown.
  const skills::Skill* Find(uint32_t id) const;

  /// The attack first, then by level, designed skills last.
  std::vector<const skills::Skill*> Learnt(const protocol::World& world) const;

  /// Whether the key that swung is still down.
  bool HoldsAttack(const Input& input) const {
    return attack_key_ && input.HotbarKeyHeld(*attack_key_);
  }

  /// "3", or "Shift 3" on the second row. nullopt if not on the bar.
  std::optional<std::string> KeyOf(uint32_t skill) const;

  /// Swaps with the skill in that slot. A negative slot removes it.
  void Place(uint32_t skill, int slot);

  void Add(uint32_t skill);

  void Remove(int slot);

  /// How the character holds its weapons, for the next Slots().
  void Hold(skills::Skill::Grip grip) { grip_ = grip; }

  /// All kMostSlots. A hostile player counts as a target.
  std::vector<HotbarSlot> Slots(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player = 0) const;

  /// With arranged, shows both rows without cooldowns, for the Skills tab.
  std::optional<uint32_t> Build(const Input& input,
                                const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player, Vector2 bottom_middle,
                                bool arranged = false);

  /// The attack has a disc wherever it is on the bar.
  std::optional<uint32_t> BuildArcs(const Fingers& fingers,
                                    const std::vector<Figure>& figures,
                                    const protocol::World& world,
                                    uint32_t target, uint32_t target_player,
                                    const TouchControls& controls);

  std::vector<uint32_t> Know(const protocol::World& world);

  /// Skill ids by slot, 0 for empty, trimmed at the end.
  std::vector<uint32_t> Order() const;

  /// An order of the rows of nine that followed a fixed attack.
  ///
  /// ```
  ///   attack  1 2 3 ... 9        -->  1 2 3 4 ... 0
  ///           Shift 1 ... 9      -->  Shift 1 ... 9
  /// ```
  std::vector<uint32_t> FromNine(const std::vector<uint32_t>& order) const;

  /// Restores Order(). Ignores ids missing from the content. A skill takes the
  /// slot of one it `replaces`, unless it has one already.
  void Arrange(const std::vector<uint32_t>& order);

  bool TakeRearranged();

  const Box& box() const { return box_; }

 private:
  HotbarSlot SlotOf(uint32_t id, const protocol::World& world,
                    bool picked) const;

  Box box_;
  const SkillTable* skills_;
  std::set<uint32_t> barred_;
  uint32_t attack_ = 0;
  skills::Skill::Grip grip_ = skills::Skill::ANY;
  // The slot.
  std::optional<int> attack_key_;
  std::array<uint32_t, kMostSlots> slots_{};
  std::map<uint32_t, skills::Skill> designed_;
  std::map<uint32_t, skills::Skill> emotes_;
  bool unfilled_ = false;
  std::optional<std::set<uint32_t>> learnt_;
  bool rearranged_ = false;
  std::size_t page_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HOTBAR_H_
