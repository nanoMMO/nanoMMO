#ifndef NANOMMO_CLIENT_UI_BOSS_BAR_H_
#define NANOMMO_CLIENT_UI_BOSS_BAR_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "client/ui/looks/fight.h"
#include "common/content/monsters.h"

namespace nanommo {

/// Meters. Longer than the leash of a boss.
inline constexpr float kBossBarReach = 30.0f;

/// The target if it's a boss, else the nearest damaged boss.
const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target);

/// Phase thresholds as fractions of the boss's health.
std::vector<float> PhasesOf(const MonsterTable& monsters, uint32_t kind);

looks::TargetFace FaceOf(const Figure& boss, const MonsterTable& monsters);

/// For a boss that isn't the target, while there is none.
void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BOSS_BAR_H_
