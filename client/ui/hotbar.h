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

std::string SkillLine(const skills::Skill& skill);

/// skill is nullptr for an empty slot or a skill the character doesn't have.
struct HotbarSlot {
  const skills::Skill* skill = nullptr;
  bool swing = false;
  /// Single-target skill without a target.
  bool no_target = false;
  /// Remaining cooldown in milliseconds, 0 if ready.
  uint32_t cooling = 0;
};

/// Basic attack on Space, skills on 1 to 9 and on Shift+1 to Shift+9.
class Hotbar {
 public:
  static constexpr int kRow = 9;
  static constexpr int kMostSlots = 2 * kRow;

  /// skills must outlive the hotbar. Emotes use their EmoteSkill ids.
  explicit Hotbar(const SkillTable& skills,
                  const std::map<uint32_t, skills::Emote>& emotes = {});

  const std::map<uint32_t, skills::Skill>& emotes() const { return emotes_; }

  /// Looks up content skills and the player's designed
  /// ones. nullptr if unknown.
  const skills::Skill* Find(uint32_t id) const;

  /// By level, designed skills last.
  std::vector<const skills::Skill*> Learnt(const protocol::World& world) const;

  /// "3", or "Shift 3" on the second row. nullopt if not on the bar.
  std::optional<std::string> KeyOf(uint32_t skill) const;

  /// Swaps with the skill in that slot. A negative slot removes it.
  void Place(uint32_t skill, int slot);

  void Add(uint32_t skill);

  void Remove(int slot);

  /// Basic attack first. A hostile player counts as a target.
  std::vector<HotbarSlot> Slots(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player = 0) const;

  /// With arranged, shows both rows without cooldowns, for the Skills tab.
  std::optional<uint32_t> Build(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player, Vector2 bottom_middle,
                                bool arranged = false);

  std::optional<uint32_t> BuildArcs(const std::vector<Figure>& figures,
                                    const protocol::World& world,
                                    uint32_t target, uint32_t target_player,
                                    const TouchControls& controls);

  /// Skills learned since the last call.
  std::vector<uint32_t> Know(const protocol::World& world);

  /// Skill ids by slot after the basic attack, 0 for empty, trimmed at the end.
  std::vector<uint32_t> Order() const;

  /// Restores Order(). Ignores ids missing from the content.
  void Arrange(const std::vector<uint32_t>& order);

  bool TakeRearranged();

  const Box& box() const { return box_; }

 private:
  Box box_;
  const SkillTable* skills_;
  std::set<uint32_t> barred_;
  /// Basic attack on Space, 0 if none.
  uint32_t swing_ = 0;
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
