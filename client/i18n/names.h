#ifndef NANOMMO_CLIENT_I18N_NAMES_H_
#define NANOMMO_CLIENT_I18N_NAMES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "common/content/content.h"

namespace nanommo {

/// Content names and quest words in the language in use. The content keeps them
/// in English, as ClientHash hashes them and servers say them, and they're
/// translated when shown, with a context such as "item 8" or "hair".
const char* NameOf(const items::Item& item);
const char* NameOf(const skills::Skill& skill);
const char* NameOf(const skills::Part& part);
const char* NameOf(const monsters::Kind& kind);
const char* NameOf(const npcs::Kind& kind);
const char* NameOf(const quests::Quest& quest);
const char* NameOf(const recipes::Recipe& recipe);
const char* NameOf(const factions::Faction& faction);
/// A standard in Campus Martius, "point 1".
const char* NameOf(const campus::Point& point);
const char* NameOf(const figures::Hair& hair);
const char* NameOf(const rig::Build& build);

/// A monster's skill, which is numbered among its kind's: "monster 4 skill 1".
const char* NameOf(uint32_t kind, const monsters::Skill& skill);

/// A slot of the bag, which the content's SlotName says in English, as the
/// servers do.
const char* NameOf(items::Slot slot);

/// A crafting profession, which the servers name in English too.
const char* NameOf(recipes::Profession profession);

/// What a quest's giver says, giving it.
const char* TextOf(const quests::Quest& quest);

/// A line of what an NPC says, over its quests.
const char* TextOf(const npcs::Kind& kind, const npcs::Line& line);

/// So many of a kind of monster, "3 Skeletons", which the template has as its
/// name after the count, with an s for more than one, as the English does.
std::string NameOf(const monsters::Kind& kind, uint32_t count);

/// So many of an item, "a Bone" or "3 Bones", which the template has as a
/// plural of its own, as the English does.
std::string NameOf(const items::Item& item, uint32_t count);

/// A land's name, by its English one, which the servers and the world file use:
/// one this client doesn't know stays as it is.
std::string LandName(std::string_view land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_NAMES_H_
