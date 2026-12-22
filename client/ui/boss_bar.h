#ifndef NANOMMO_CLIENT_UI_BOSS_BAR_H_
#define NANOMMO_CLIENT_UI_BOSS_BAR_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "common/content/monsters.h"

namespace nanommo {

/// In meters, and longer than a boss's leash.
inline constexpr float kBossBarReach = 30.0f;

/// The picked monster if it's a boss, or else the nearest hurt boss.
const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target);

/// Where a kind of boss changes, as shares of its health.
std::vector<float> PhasesOf(const MonsterTable& monsters, uint32_t kind);

/// The top is in pixels from the top of the screen.
void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place, float top = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BOSS_BAR_H_
