#ifndef NANOMMO_CLIENT_BOSS_BAR_H_
#define NANOMMO_CLIENT_BOSS_BAR_H_

#include <cstdint>
#include <vector>

#include "client/animator.h"
#include "client/touch.h"
#include "common/content/monsters.h"

namespace nanommo {

/// In metres from you: a boss this near has its bar up, as you're in its
/// fight, or about to be. Its leash is less.
inline constexpr float kBossBarReach = 30.0f;

/// The boss whose bar is up: the monster you picked, if it's a boss, or else
/// the nearest boss within kBossBarReach, while it's alive. Or nullptr.
const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target);

/// The boss's bar, under the target's frame, with its name, its health, a
/// mark where each phase after the first starts, and the phase it's in. It's
/// in the middle of its place, no wider, or from top, in pixels from the top
/// of the screen, as under Campus Martius's board on a computer.
void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place, float top = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_BOSS_BAR_H_
