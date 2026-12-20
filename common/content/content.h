#ifndef NANOMMO_COMMON_CONTENT_CONTENT_H_
#define NANOMMO_COMMON_CONTENT_CONTENT_H_

#include <cstdint>
#include <map>
#include <string>

#include "absl/status/statusor.h"

#include "common/content/campus.h"
#include "common/content/factions.h"
#include "common/content/figures.h"
#include "common/content/items.h"
#include "common/content/monsters.h"
#include "common/content/npcs.h"
#include "common/content/quests.h"
#include "common/content/recipes.h"
#include "common/content/rig.h"
#include "common/content/skills.h"
#include "common/content/world.h"

namespace nanommo {

/// What the game is made of, which the world servers and the clients both
/// read from the content folder.
struct Content {
  /// When each world's Campus Martius opens, and the factions' bases in it.
  campus::Campus campus;
  /// The poses players strike with commands such as /wave, by id.
  std::map<uint32_t, skills::Emote> emotes;
  /// By id.
  std::map<uint32_t, factions::Faction> factions;
  figures::Figures figures;
  ItemTable items;
  MonsterTable monsters;
  NpcTable npcs;
  /// By id.
  std::map<uint32_t, quests::Quest> quests;
  /// By id.
  std::map<uint32_t, recipes::Recipe> recipes;
  /// The skeleton every person is built on, and how it moves.
  rig::Rig rig;
  SkillTable skills;
  /// What each land's island is like, and what stands on it.
  world::World world;
};

/// Reads each file in the folder, or says which file is wrong, and where.
absl::StatusOr<Content> ReadContent(const std::string& folder);

/// Errors across files, such as references to items, skills, monsters, NPCs,
/// factions or rig joints missing from their file, a recipe overfilling a slot,
/// or a Campus Martius base, standard or tower misplaced or of the wrong kind.
absl::Status CheckContent(const Content& content);

/// A fingerprint of what the clients read, so that a client can tell whether
/// a world has its content. What only the server reads, such as a weapon's
/// damage, stays out, so that changing it doesn't need a new client.
uint64_t ClientHash(const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CONTENT_H_
