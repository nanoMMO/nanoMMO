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

namespace nanommo {

/// What the game is made of, which the world servers and the clients both
/// read from the content folder.
struct Content {
  /// When each world's Campus Martius opens, and the factions' bases in it.
  campus::Campus campus;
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
};

/// Reads each file in the folder, or says which file is wrong, and where.
absl::StatusOr<Content> ReadContent(const std::string& folder);

/// What the whole folder can tell is wrong, and no single file can: a monster
/// that drops or holds an item the items file doesn't have, or swings with a
/// skill the skills file doesn't have, a trainer that teaches a
/// skill the skills file doesn't have, a quest whose giver, monster or prize
/// isn't in its file, a recipe that takes or makes an item that isn't, or more
/// of one than go in a slot, a part of a figure, of an item or of a
/// monster's body on a joint the rig doesn't have, a faction whose herald isn't
/// in the NPCs file, or without a base in Campus Martius, or a base there for a
/// faction that isn't in the factions file, or out of the field's clearing, or
/// a standard out of it, or held by a boss the monsters file hasn't got, or
/// that calls up adds, or a tower for a faction that isn't in the factions
/// file, out of the field, or of a kind the monsters file hasn't got or doesn't
/// draw as a tower.
absl::Status CheckContent(const Content& content);

/// A fingerprint of what the clients read, so that a client can tell whether
/// a world has its content. What only the server reads, such as a weapon's
/// damage, stays out, so that changing it doesn't need a new client.
uint64_t ClientHash(const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CONTENT_H_
