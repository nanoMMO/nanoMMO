#include "client/figures/held_poses.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

namespace nanommo {

namespace {

auto PoseOf(auto& figure) {
  return std::tie(figure.from, figure.from_skill, figure.from_time, figure.to,
                  figure.to_skill, figure.to_time, figure.blend, figure.stows,
                  figure.lean, figure.lean_yaw, figure.climb, figure.afloat,
                  figure.strokes, figure.aim, figure.leap, figure.glance,
                  figure.heed, figure.cold, figure.rush);
}

// Spreads the figures over the frames of a step.
float Offset(uint32_t id) {
  const float turns = 0.618034f * static_cast<float>(id % 1024);
  return turns - std::floor(turns);
}

}  // namespace

void HeldPoses::Hit(uint32_t monster, uint32_t player) {
  monsters_hit_.push_back(monster);
  players_hit_.push_back(player);
}

void HeldPoses::Apply(std::vector<Figure>& figures, float seconds) {
  if (rate_ <= 0.0f) {
    held_.clear();
    monsters_hit_.clear();
    players_hit_.clear();
    return;
  }
  const float step = 1.0f / rate_;
  for (auto& [who, held] : held_) {
    held.seen = false;
  }
  for (Figure& figure : figures) {
    const auto [entry, fresh] = held_.try_emplace(Who(figure));
    Held& held = entry->second;
    held.seen = true;
    held.left -= seconds;
    const bool hit =
        !figure.npc &&
        std::ranges::contains(figure.monster ? monsters_hit_ : players_hit_,
                              figure.id);
    const bool moved =
        std::get<3>(held.pose) != figure.to ||
        std::get<4>(held.pose) != figure.to_skill ||
        held.casts != figure.casts || held.emote != figure.emote ||
        held.stance != figure.stance || held.riding != figure.riding ||
        std::get<Leap>(held.pose).aloft != figure.leap.aloft ||
        std::get<Rush>(held.pose).count != figure.rush.count;
    if (!fresh && !hit && !moved && held.left > 0.0f) {
      PoseOf(figure) = held.pose;
      continue;
    }
    if (fresh) {
      held.left = step * Offset(figure.id);
    } else {
      held.left = hit || moved ? step : std::max(held.left + step, 0.0f);
    }
    held.pose = PoseOf(figure);
    held.casts = figure.casts;
    held.emote = figure.emote;
    held.stance = figure.stance;
    held.riding = figure.riding;
  }
  std::erase_if(held_, [](const auto& entry) { return !entry.second.seen; });
  monsters_hit_.clear();
  players_hit_.clear();
}

}  // namespace nanommo
