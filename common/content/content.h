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

/// What the servers and the clients read from the content folder.
struct Content {
  campus::Campus campus;
  std::map<uint32_t, skills::Emote> emotes;
  std::map<uint32_t, factions::Faction> factions;
  figures::Figures figures;
  ItemTable items;
  MonsterTable monsters;
  NpcTable npcs;
  std::map<uint32_t, quests::Quest> quests;
  std::map<uint32_t, recipes::Recipe> recipes;
  rig::Rig rig;
  SkillTable skills;
  world::World world;
};

absl::StatusOr<Content> ReadContent(const std::string& folder);

/// Checks references from one file to another, such as a recipe's items.
absl::Status CheckContent(const Content& content);

/// A hash of what the clients read, without what the server alone uses.
uint64_t ClientHash(const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CONTENT_H_
