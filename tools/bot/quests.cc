#include "tools/bot/quests.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "common/content/quests.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

const protocol::Npc* NpcOf(uint32_t kind, const protocol::World& seen) {
  const auto found = std::ranges::find(seen.npcs(), kind, &protocol::Npc::kind);
  return found != seen.npcs().end() ? &*found : nullptr;
}

Errand At(Errand::Kind kind, const protocol::Npc& npc, uint32_t quest) {
  Errand errand{.kind = kind, .x = npc.drawn_x(), .z = npc.drawn_z()};
  errand.quest.set_npc(npc.id());
  errand.quest.set_quest(quest);
  return errand;
}

}  // namespace

std::optional<Errand> NextErrand(const Content& content,
                                 const protocol::Quests& quests,
                                 const protocol::World& seen, float x, float z,
                                 uint32_t roll) {
  std::optional<Errand> hunt;
  float nearest = kJoinTheFight;
  for (const protocol::Monster& monster : seen.monsters()) {
    const float distance =
        std::hypot(monster.drawn_x() - x, monster.drawn_z() - z);
    if (monster.phase() != 0 && monster.motion() != protocol::MOTION_DEAD &&
        distance <= nearest) {
      nearest = distance;
      hunt = Errand{.kind = Errand::Kind::kHunt,
                    .x = monster.drawn_x(),
                    .z = monster.drawn_z(),
                    .monster = monster.id()};
    }
  }
  if (hunt) {
    return hunt;
  }
  const std::string& land = Lands()[static_cast<int>(seen.land())].name;
  std::vector<std::pair<float, Errand>> hunts;
  std::vector<Errand> hears;
  for (const auto& [id, saved] : quests.on()) {
    const auto quest = content.quests.find(id);
    if (quest == content.quests.end() || !TakesPlaceIn(quest->second, land)) {
      continue;
    }
    if (Finished(quest->second, saved)) {
      if (const protocol::Npc* giver = NpcOf(quest->second.giver(), seen)) {
        return At(Errand::Kind::kTurnIn, *giver, id);
      }
      continue;
    }
    for (const int meet : Waiting(quest->second, saved)) {
      if (const protocol::Npc* npc =
              NpcOf(quest->second.meet(meet).npc(), seen)) {
        hears.push_back(At(Errand::Kind::kHear, *npc, id));
      }
    }
    if (!quest->second.has_kill()) {
      continue;
    }
    for (const protocol::Monster& monster : seen.monsters()) {
      if (monster.kind() == quest->second.kill().monster() &&
          monster.motion() != protocol::MOTION_DEAD) {
        hunts.emplace_back(
            std::hypot(monster.drawn_x() - x, monster.drawn_z() - z),
            Errand{.kind = Errand::Kind::kHunt,
                   .x = monster.drawn_x(),
                   .z = monster.drawn_z(),
                   .monster = monster.id()});
      }
    }
  }
  if (!hears.empty()) {
    return hears[roll % hears.size()];
  }
  if (!hunts.empty()) {
    std::ranges::sort(hunts, {}, &std::pair<float, Errand>::first);
    return hunts[roll % hunts.size()].second;
  }
  const std::set<std::string> flags(quests.flags().begin(),
                                    quests.flags().end());
  for (const auto& [id, quest] : content.quests) {
    if (quests.on().contains(id) ||
        std::ranges::find(quests.done(), id) != quests.done().end() ||
        !Meets(flags, quest.needs(), quest.unless()) ||
        !TakesPlaceIn(quest, land)) {
      continue;
    }
    if (const protocol::Npc* giver = NpcOf(quest.giver(), seen)) {
      return At(Errand::Kind::kTake, *giver, id);
    }
  }
  return std::nullopt;
}

bool Dead(const protocol::World& seen, uint32_t monster) {
  return std::ranges::any_of(
      seen.monsters(), [monster](const protocol::Monster& unit) {
        return unit.id() == monster && unit.motion() == protocol::MOTION_DEAD;
      });
}

}  // namespace nanommo
