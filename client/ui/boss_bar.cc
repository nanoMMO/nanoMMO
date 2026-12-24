#include "client/ui/boss_bar.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <imgui.h>

#include "client/ui/looks/fight.h"
#include "client/ui/theme.h"

namespace nanommo {

const Figure* ShownBoss(const std::vector<Figure>& figures, uint32_t target) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const Figure* shown = nullptr;
  float nearest = kBossBarReach;
  for (const Figure& figure : figures) {
    if (!figure.monster || figure.phase == 0 ||
        figure.to == protocol::MOTION_DEAD) {
      continue;
    }
    if (figure.id == target) {
      return &figure;
    }
    if (you == figures.end() || figure.health >= figure.max_health) {
      continue;
    }
    const float away = std::hypot(figure.position.x - you->position.x,
                                  figure.position.z - you->position.z);
    if (away <= nearest) {
      shown = &figure;
      nearest = away;
    }
  }
  return shown;
}

std::vector<float> PhasesOf(const MonsterTable& monsters, uint32_t kind) {
  std::vector<float> phases;
  if (const auto found = monsters.kinds.find(kind);
      found != monsters.kinds.end()) {
    for (int i = 1; i < found->second.phases_size(); ++i) {
      phases.push_back(static_cast<float>(found->second.phases(i).health()) /
                       100.0f);
    }
  }
  return phases;
}

looks::TargetFace FaceOf(const Figure& boss, const MonsterTable& monsters) {
  return {.name = boss.name,
          .level = static_cast<int>(boss.level),
          .health = static_cast<int>(boss.health),
          .most = static_cast<int>(boss.max_health),
          .phases = PhasesOf(monsters, boss.kind),
          .phase = static_cast<int>(boss.phase)};
}

void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place) {
  looks::DrawTarget(ImGui::GetBackgroundDrawList(), {place.min.x, place.min.y},
                    {place.max.x, place.min.y + Ui(looks::kTargetRow)},
                    FaceOf(boss, monsters));
}

}  // namespace nanommo
