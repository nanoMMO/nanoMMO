#ifndef NANOMMO_CLIENT_I18N_NAMES_H_
#define NANOMMO_CLIENT_I18N_NAMES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "common/content/content.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// Content names, translated as they're shown. ClientHash hashes the English.
const char* NameOf(const items::Item& item);
const char* NameOf(const skills::Skill& skill);
const char* NameOf(const skills::Part& part);
const char* NameOf(const monsters::Kind& kind);
const char* NameOf(const npcs::Kind& kind);
const char* NameOf(const quests::Quest& quest);
const char* NameOf(const recipes::Recipe& recipe);
const char* NameOf(const factions::Faction& faction);
const char* NameOf(const campus::Point& point);
const char* NameOf(const figures::Hair& hair);
const char* NameOf(const rig::Build& build);

const char* NameOf(uint32_t kind, const monsters::Skill& skill);

const char* NameOf(items::Slot slot);

const char* NameOf(recipes::Profession profession);

/// What the quest's giver says.
const char* TextOf(const quests::Quest& quest);

const char* TextOf(const npcs::Kind& kind, const npcs::Line& line);

/// Such as "3 Skeletons".
std::string NameOf(const monsters::Kind& kind, uint32_t count);

/// Such as "a Bone" or "3 Bones".
std::string NameOf(const items::Item& item, uint32_t count);

/// By its English name. A land this client doesn't know stays as it is.
std::string LandName(std::string_view land);
std::string TownName(std::string_view town);

/// As over a map, such as "The Meadows".
std::string LandTitle(const Land& land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_NAMES_H_
