#ifndef NANOMMO_CLIENT_UI_BOSS_BAR_H_
#define NANOMMO_CLIENT_UI_BOSS_BAR_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "common/content/monsters.h"

namespace nanommo {

/// The distance in metres within which a hurt boss has its bar up, which is
/// longer than its leash.
inline constexpr float kBossBarReach = 30.0f;

/// Returns the boss whose bar is up, which is the monster you picked if it's a
/// boss, or else the nearest hurt boss within kBossBarReach, while it's alive,
/// or nullptr.
const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target);

/// The boss's bar under the target frame, with its name, health, a mark where
/// each later phase starts and the phase it's in. It's centred in place, no
/// wider, from top pixels down, as under Campus Martius's board on a computer.
void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place, float top = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BOSS_BAR_H_
