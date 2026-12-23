#ifndef NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_
#define NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "client/platform/touch.h"

namespace nanommo::looks {

/// Points at scale 1.
inline constexpr float kFirstSlot = 88.0f;
inline constexpr float kSkillSlot = 62.0f;
inline constexpr float kSkillGap = 8.0f;
inline constexpr float kFirstGap = 12.0f;

struct SkillFace {
  /// Font Awesome code point from the content, used if SkillIcon() is empty.
  uint32_t icon = 0;
  std::string key;
  /// Remaining share of the cooldown, 1 right after use.
  float cooling = 0.0f;
  float seconds = 0.0f;
  /// Dimmed, because the skill needs a target or is being dragged.
  bool waits = false;
};

/// Name in icons.cc for a Font Awesome code point, empty if there's none.
std::string_view SkillIcon(uint32_t icon);

/// edge is the border color, transparent for none.
void DrawSkillBlock(ImDrawList* draw, ImVec2 min, ImVec2 max,
                    const SkillFace& face, ImU32 edge);
void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held);

struct HealthFace {
  int health = 0;
  int most = 1;
  int level = 1;
  /// [0, 1].
  float experience = 0.0f;
};

/// Health and experience, around the hotbar or in the corner of a phone.
void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                ImVec2 number_at, const HealthFace& face);

/// Points at scale 1, including the number.
inline constexpr ImVec2 kHealthOnTouch{290.0f, 60.0f};

struct TargetFace {
  std::string name;
  int level = 1;
  int health = 0;
  int most = 1;
  /// Health shares at which the phase changes.
  std::vector<float> phases;
  int phase = 0;
  /// The telegraphed attack and its progress, [0, 1].
  std::string cast;
  float wound = 0.0f;
};

/// Points at scale 1, including the skull of a boss.
inline constexpr ImVec2 kTargetSize{560.0f, 100.0f};
inline constexpr ImVec2 kTargetOnTouch{384.0f, 82.0f};

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face);

/// Points at scale 1.
inline constexpr float kMemberWide = 214.0f;
inline constexpr float kMember = 50.0f;
inline constexpr float kMemberSmall = 36.0f;

struct MemberFace {
  std::string name;
  float share = 1.0f;
  bool leader = false;
  ImU32 cloth = 0;
  uint32_t seed = 0;
};

/// Name, cloak in its color, and a health bar if hurt.
/// small leaves out the cloak.
void DrawMember(ImDrawList* draw, ImVec2 at, bool small,
                const MemberFace& face);

/// Points at scale 1.
inline constexpr ImVec2 kHood{50.0f, 52.0f};

/// Cloak above a health bar, a portrait on a phone.
void DrawHood(ImDrawList* draw, ImVec2 at, const MemberFace& face);

/// Touch stick, at rest or under a thumb.
struct StickFace {
  ImVec2 rest;
  float reach = 0.0f;
  std::optional<ImVec2> knob;
  bool running = false;
};
void DrawStick(ImDrawList* draw, const StickFace& face);

/// Button for the next page of skills, labeled with the current one.
void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held);

/// Number of new lines, on the corner of a button.
void DrawBadge(ImDrawList* draw, ImVec2 corner, const std::string& count);

/// HUD button with an icon of icons.cc.
void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, bool open, bool hovered);

/// Key label, as on the hotbar.
void DrawKeyCap(ImDrawList* draw, ImVec2 at, const std::string& key,
                uint32_t seed);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_
