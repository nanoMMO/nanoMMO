#include "client/ui/boss_bar.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kWidth = 520.0f;
constexpr float kHeight = 76.0f;

}  // namespace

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

void DrawBossBar(const Figure& boss, const MonsterTable& monsters,
                 const Box& place, float from) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const float width = std::min(Ui(kWidth), place.max.x - place.min.x);
  const float left = (place.min.x + place.max.x - width) / 2.0f;
  const float top = from > 0.0f ? from : place.min.y;
  looks::DrawTarget(draw, {left, top}, {left + width, top + Ui(kHeight)},
                    {.name = boss.name,
                     .level = static_cast<int>(boss.level),
                     .health = static_cast<int>(boss.health),
                     .most = static_cast<int>(boss.max_health),
                     .phases = PhasesOf(monsters, boss.kind),
                     .phase = static_cast<int>(boss.phase)});
}

}  // namespace nanommo
