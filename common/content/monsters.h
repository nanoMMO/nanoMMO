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

struct MonsterTable {
  std::map<uint32_t, monsters::Kind> kinds;
  std::vector<monsters::Spawn> spawns;
  std::vector<monsters::Camps> camps;
  std::map<std::string, monsters::Body> bodies;
  std::map<std::string, rig::Rig> rigs;
};

/// The shortest a skill shows before it lands, for players to step out of it.
inline constexpr std::chrono::milliseconds kShortestTelegraph{500};

/// The lands of spawns and camps are left to CheckContent.
absl::StatusOr<MonsterTable> ParseMonsters(std::string_view text);

/// Checks a body's pieces against its parts and the rig it's on.
absl::Status CheckPieces(const monsters::Body& body, const rig::Rig& rig);

/// Whether the place is in the skill's shape, aimed from `from` along `yaw`.
bool InShape(const monsters::Skill& skill, Position from, float yaw,
             Position place);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_MONSTERS_H_
