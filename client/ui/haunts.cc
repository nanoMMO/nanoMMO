#include "client/ui/haunts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "client/ui/looks/chart.h"
#include "common/content/content.h"
#include "common/content/quests.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"

namespace nanommo {

namespace {

// Meters from the middle of a group to a home that joins it.
constexpr float kTogether = 12.0f;

float Between(Place a, Place b) { return std::hypot(a.x - b.x, a.z - b.z); }

std::vector<uint32_t> Wanted(const Content& content,
                             const protocol::Quests& yours) {
  std::vector<uint32_t> kinds;
  for (const auto& [id, saved] : yours.on()) {
    const auto quest = content.quests.find(id);
    if (quest != content.quests.end() && quest->second.has_kill() &&
        !Finished(quest->second, saved)) {
      kinds.push_back(quest->second.kill().monster());
    }
  }
  std::ranges::sort(kinds);
  return kinds;
}

}  // namespace

std::vector<looks::Haunt> HauntsOf(const std::vector<Home>& homes,
                                   uint32_t kind, float wander) {
  struct Group {
    Place middle;
    std::vector<Place> homes;
  };
  std::vector<Group> groups;
  for (const Home& home : homes) {
    if (home.kind != kind) {
      continue;
    }
    const Place at = PlaceOf(home.at);
    auto group = std::ranges::find_if(groups, [at](const Group& other) {
      return Between(other.middle, at) < kTogether;
    });
    if (group == groups.end()) {
      group = groups.insert(groups.end(), Group{});
    }
    group->homes.push_back(at);
    const float share = 1.0f / static_cast<float>(group->homes.size());
    group->middle.x = std::lerp(group->middle.x, at.x, share);
    group->middle.z = std::lerp(group->middle.z, at.z, share);
  }
  std::vector<looks::Haunt> haunts;
  haunts.reserve(groups.size());
  for (const Group& group : groups) {
    float farthest = 0.0f;
    for (const Place at : group.homes) {
      farthest = std::max(farthest, Between(group.middle, at));
    }
    haunts.push_back({.middle = group.middle, .radius = farthest + wander});
  }
  return haunts;
}

const std::vector<looks::Haunt>& Haunts::In(const Terrain& terrain, int land,
                                            const protocol::Quests& yours) {
  std::vector<uint32_t> wanted = Wanted(content_, yours);
  const std::pair here(land, terrain.seed());
  if (wanted == wanted_ && (wanted.empty() || known_ == here)) {
    return haunts_;
  }
  if (!wanted.empty() && known_ != here) {
    homes_ = HomesIn(terrain, land, content_.monsters);
    known_ = here;
  }
  haunts_.clear();
  for (const uint32_t kind : wanted) {
    const std::vector<looks::Haunt> found = HauntsOf(
        homes_, kind, content_.monsters.kinds.at(kind).fight().wander());
    haunts_.insert(haunts_.end(), found.begin(), found.end());
  }
  wanted_ = std::move(wanted);
  return haunts_;
}

}  // namespace nanommo
