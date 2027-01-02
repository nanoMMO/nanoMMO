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

/// Minimum telegraph, the time players have to leave the skill's area.
inline constexpr std::chrono::milliseconds kShortestTelegraph{500};

/// CheckContent() checks the lands of spawns and camps.
absl::StatusOr<MonsterTable> ParseMonsters(std::string_view text);

/// The names of the lands where a kind spawns, in the order of the file.
std::vector<std::string> LandsOf(const MonsterTable& table, uint32_t kind);

/// Material of a kind, from its look or else its body.
monsters::Material MaterialOf(const MonsterTable& monsters,
                              const monsters::Kind& kind);

/// Checks the pieces of a body against its parts and its rig.
absl::Status CheckPieces(const monsters::Body& body, const rig::Rig& rig);

/// Whether `place` is in the area of a skill cast from `from`. yaw is in
/// radians, with 0 toward +z.
bool InShape(const monsters::Skill& skill, Position from, float yaw,
             Position place);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_MONSTERS_H_
