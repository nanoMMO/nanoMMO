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

/// A drag's payload, with -1 as the slot from the skills window.
inline constexpr char kSkillPayload[] = "SKILL";
struct DraggedSkill {
  int slot = -1;
  uint32_t skill = 0;
  ImVec2 grab;
};

ImU32 SkillColor(const skills::Skill& skill);

std::string SkillLine(const skills::Skill& skill);

/// A null skill is an empty slot, or one this character hasn't learned.
struct HotbarSlot {
  const skills::Skill* skill = nullptr;
  bool swing = false;
  /// A skill that hits one monster, while none is picked.
  bool no_target = false;
  /// In milliseconds until it's ready, or 0.
  uint32_t cooling = 0;
};

/// The swing on Space and the skills on 1 to 9, with a second row on Shift.
class Hotbar {
 public:
  static constexpr int kRow = 9;
  static constexpr int kMostSlots = 2 * kRow;

  /// The skills must outlive the bar. An emote goes on it by its EmoteSkill id.
  explicit Hotbar(const SkillTable& skills,
                  const std::map<uint32_t, skills::Emote>& emotes = {});

  const std::map<uint32_t, skills::Skill>& emotes() const { return emotes_; }

  /// A skill of the content or of the player's design, or null.
  const skills::Skill* Find(uint32_t id) const;

  /// From the lowest level up, then the designed ones.
  std::vector<const skills::Skill*> Learnt(const protocol::World& world) const;

  /// Such as 3 or s3, or std::nullopt while it's off the bar.
  std::optional<std::string> KeyOf(uint32_t skill) const;

  /// Swaps with the skill there, and a slot below 0 takes it off the bar.
  void Place(uint32_t skill, int slot);

  void Add(uint32_t skill);

  void Remove(int slot);

  /// The swing first. A foe in a duel or a war counts as a target.
  std::vector<HotbarSlot> Slots(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player = 0) const;

  /// Arranged, it has both rows and none of what the fight shows on them.
  std::optional<uint32_t> Build(const std::vector<Figure>& figures,
                                const protocol::World& world, uint32_t target,
                                uint32_t target_player, Vector2 bottom_middle,
                                bool arranged = false);

  std::optional<uint32_t> BuildArcs(const std::vector<Figure>& figures,
                                    const protocol::World& world,
                                    uint32_t target, uint32_t target_player,
                                    const TouchControls& controls);

  /// Returns the skills learned since the last call.
  std::vector<uint32_t> Know(const protocol::World& world);

  /// By slot after the swing, 0 for an empty one, up to the last that's full.
  std::vector<uint32_t> Order() const;

  /// Leaves out a skill the content doesn't have.
  void Arrange(const std::vector<uint32_t>& order);

  bool TakeRearranged();

  const Box& box() const { return box_; }

 private:
  Box box_;
  const SkillTable* skills_;
  std::set<uint32_t> barred_;
  /// On Space, or 0.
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
