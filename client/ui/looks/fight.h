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

/// In points, at a scale of one.
inline constexpr float kFirstSlot = 88.0f;
inline constexpr float kSkillSlot = 62.0f;
inline constexpr float kSkillGap = 8.0f;
inline constexpr float kFirstGap = 12.0f;
inline constexpr float kMapSide = 236.0f;

struct SkillFace {
  /// The Font Awesome icon from the content, for one icons.cc doesn't draw.
  uint32_t icon = 0;
  std::string key;
  /// From 1, just used, to 0.
  float cooling = 0.0f;
  float seconds = 0.0f;
  /// For a target, or until it's dropped where it's dragged.
  bool waits = false;
};

/// The drawing for a skill's icon, or empty for none.
std::string_view SkillIcon(uint32_t icon);

/// With a rim in the edge's color, if it has one.
void DrawSkillBlock(ImDrawList* draw, ImVec2 min, ImVec2 max,
                    const SkillFace& face, ImU32 edge);
void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held);

struct HealthFace {
  int health = 0;
  int most = 1;
  int level = 1;
  /// From 0 to 1.
  float experience = 0.0f;
};

/// Over and under the skills' row, or in a phone's corner.
void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                ImVec2 number_right, const HealthFace& face);

/// In points, at a scale of one, with the number at its left.
inline constexpr ImVec2 kHealthOnTouch{290.0f, 60.0f};

struct TargetFace {
  std::string name;
  int level = 1;
  int health = 0;
  int most = 1;
  std::optional<ImTextureID> portrait;
  /// False for a bar as wide as its box.
  bool pictured = true;
  /// Where a boss changes, as shares of its health.
  std::vector<float> phases;
  int phase = 0;
  /// The blow it's winding up, with the share of the wait that's gone.
  std::string cast;
  float wound = 0.0f;
};

/// In points, at a scale of one, with the face at its left.
inline constexpr ImVec2 kTargetSize{560.0f, 100.0f};
inline constexpr ImVec2 kTargetOnTouch{384.0f, 82.0f};

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face);

/// In points, at a scale of one.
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

/// A cloak in their cloak's color, the name and their health. A small one
/// leaves the cloak out.
void DrawMember(ImDrawList* draw, ImVec2 at, bool small,
                const MemberFace& face);

/// In points, at a scale of one.
inline constexpr ImVec2 kHood{50.0f, 52.0f};

/// A cloak over its health, for a phone's row of them.
void DrawHood(ImDrawList* draw, ImVec2 at, const MemberFace& face);

/// Under a thumb, or where one can land.
struct StickFace {
  ImVec2 rest;
  float reach = 0.0f;
  std::optional<ImVec2> knob;
  bool running = false;
};
void DrawStick(ImDrawList* draw, const StickFace& face);

/// Turns to the next page of skills, with the page it's on under its cuts.
void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held);

/// How many lines are new, at a button's corner.
void DrawBadge(ImDrawList* draw, ImVec2 corner, const std::string& count);

/// A window's button in the corner, with its key under it.
void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, const std::string& key, bool open,
                      bool hovered);

/// A key, as on the skills.
void DrawKeyCap(ImDrawList* draw, ImVec2 at, const std::string& key,
                uint32_t seed);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_
