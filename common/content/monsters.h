#ifndef NANOMMO_COMMON_CONTENT_MONSTERS_H_
#define NANOMMO_COMMON_CONTENT_MONSTERS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/monsters.pb.h"
#include "common/content/rig.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// The kinds of monster, by id, and where they spawn.
struct MonsterTable {
  std::map<uint32_t, monsters::Kind> kinds;
  std::vector<monsters::Spawn> spawns;
  std::vector<monsters::Camps> camps;
  /// The bodies the kinds' looks name, by their names.
  std::map<std::string, monsters::Body> bodies;
  /// The rigs the bodies name, by their names.
  std::map<std::string, rig::Rig> rigs;
};

/// The shortest a monster's skill shows before it lands: long enough to see
/// it coming, and step out.
inline constexpr std::chrono::milliseconds kShortestTelegraph{500};

/// The monsters in text format, or what's wrong, such as an unknown field, a
/// missing or shared id, loot, gold or phases out of order, bad skill timings,
/// a speed below zero, an unknown kind, body, rig or skill, a rig that doesn't
/// add up, or a leash reaching the land's middle. The lands of spawns and
/// camps are CheckContent's, which has the world file.
absl::StatusOr<MonsterTable> ParseMonsters(std::string_view text);

/// Whether the place is in the skill's shape, aimed from where the monster
/// stood, the way it faced, as a yaw: what it lands on, and what a player
/// steps out of.
bool InShape(const monsters::Skill& skill, Position from, float yaw,
             Position place);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_MONSTERS_H_
