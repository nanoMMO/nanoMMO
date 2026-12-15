#ifndef NANOMMO_CLIENT_UI_BOSS_BAR_H_
#define NANOMMO_CLIENT_UI_BOSS_BAR_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/platform/touch.h"
#include "common/content/monsters.h"

namespace nanommo {

/// In metres from you: a boss this near has its bar up, as you're in its
/// fight, or about to be. Its leash is less.
inline constexpr float kBossBarReach = 30.0f;

/// The boss whose bar is up: the monster you picked, if it's a boss, or else
/// the nearest boss within kBossBarReach, while it's alive. Or nullptr.
const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target);

/// The boss's bar under the target frame, with its name, health, a mark where
/// each later phase starts and the phase it's in. It's centred in place, no
/// wider, from top pixels down, as under Campus Martius's board on a computer.
void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place, float top = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BOSS_BAR_H_
