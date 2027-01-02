#ifndef NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_
#define NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "client/platform/touch.h"
#include "common/content/factions.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo::looks {

/// Points at scale 1, like all sizes below.
inline constexpr float kSkillSlot = 62.0f;
inline constexpr float kSkillGap = 8.0f;

struct SkillFigure {
  /// Font Awesome code points from the content, used if SkillIcon() is empty.
  uint32_t icon = 0;
  /// In the corner, or 0.
  uint32_t mark = 0;
  ImU32 mark_color = 0;
};

SkillFigure FigureOf(const skills::Look& look);

struct SkillFace {
  SkillFigure figure;
  std::string key;
  /// Remaining share of the cooldown, 1 right after use.
  float cooling = 0.0f;
  float seconds = 0.0f;
  /// Dimmed, because the skill needs a target or is being dragged.
  bool waits = false;
  /// Holds an item, which the caller draws.
  bool holds_item = false;
  /// On the menu, whose wood is as dark as an empty slot over the world.
  bool on_wood = false;
};

/// Name in icons.cc for a Font Awesome code point, empty if there's none.
std::string_view SkillIcon(uint32_t icon);

/// The icon alone, for the dark pages of the menu.
void DrawSkillFigure(ImDrawList* draw, const SkillFigure& figure, ImVec2 middle,
                     float side, ImU32 color);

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
  /// Share of the dash's cooldown that has passed. 1 draws no line.
  float dash = 1.0f;
};

void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                ImVec2 number_at, const HealthFace& face);

inline constexpr ImVec2 kHealthOnTouch{290.0f, 60.0f};

/// Seconds that DrawCut() takes.
inline constexpr float kCuts = 0.95f;

/// One cut of a brush across the screen, from the top right to the bottom left,
/// `seconds` after the blow. `share` of the health lost sets its breadth.
void DrawCut(ImDrawList* draw, ImVec2 screen, float share, float seconds);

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
  /// Has its emblem before the name.
  const factions::Faction* faction = nullptr;
};

inline constexpr ImVec2 kTargetSize{560.0f, 100.0f};
/// Of a target that shares the panel with a boss.
inline constexpr float kTargetRow = 74.0f;
inline constexpr ImVec2 kTargetOnTouch{384.0f, 82.0f};

void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face);

/// One panel with a row each, as wide as `target`.
void DrawTargetOverBoss(ImDrawList* draw, const Box& target, const Box& boss,
                        const TargetFace& target_face,
                        const TargetFace& boss_face);

inline constexpr float kMemberWide = 214.0f;
inline constexpr float kMember = 36.0f;

struct MemberFace {
  std::string name;
  float share = 1.0f;
  bool leader = false;
  /// Of the hood.
  ImU32 cloth = 0;
  uint32_t seed = 0;
};

void DrawMember(ImDrawList* draw, ImVec2 at, const MemberFace& face);

inline constexpr ImVec2 kHood{50.0f, 52.0f};

void DrawHood(ImDrawList* draw, ImVec2 at, const MemberFace& face);

struct StickFace {
  ImVec2 rest;
  float reach = 0.0f;
  std::optional<ImVec2> knob;
  bool running = false;
};
void DrawStick(ImDrawList* draw, const StickFace& face);

void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held);

/// code is a glyph of Font Awesome.
void DrawGlyphDisc(ImDrawList* draw, ImVec2 centre, float radius, uint32_t code,
                   bool held);

void DrawBadge(ImDrawList* draw, ImVec2 corner, const std::string& count);

void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, bool open, bool hovered);

void DrawKeyCap(ImDrawList* draw, ImVec2 at, const std::string& key,
                uint32_t seed);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_FIGHT_H_
