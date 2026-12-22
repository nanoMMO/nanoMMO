#ifndef NANOMMO_CLIENT_UI_LOOKS_MODERN_FIGHT_H_
#define NANOMMO_CLIENT_UI_LOOKS_MODERN_FIGHT_H_

#include <string>

#include <imgui.h>

#include "client/platform/touch.h"
#include "client/ui/looks/fight.h"

/// What fight.h draws, in the modern look.
namespace nanommo::looks::modern {

void DrawSkill(ImDrawList* draw, ImVec2 min, ImVec2 max, const SkillFace& face,
               ImU32 edge);
void DrawSkillDisc(ImDrawList* draw, ImVec2 centre, float radius,
                   const SkillFace& face, bool held);
void DrawHealth(ImDrawList* draw, const Box& health, const Box& experience,
                const HealthFace& face);
void DrawTarget(ImDrawList* draw, ImVec2 min, ImVec2 max,
                const TargetFace& face);
void DrawMember(ImDrawList* draw, ImVec2 at, bool small,
                const MemberFace& face);
void DrawStick(ImDrawList* draw, const StickFace& face);
void DrawPageDisc(ImDrawList* draw, ImVec2 centre, float radius,
                  const std::string& page, bool held);
void DrawCornerButton(ImDrawList* draw, ImVec2 min, float side,
                      std::string_view icon, bool open, bool hovered);

}  // namespace nanommo::looks::modern

#endif  // NANOMMO_CLIENT_UI_LOOKS_MODERN_FIGHT_H_
