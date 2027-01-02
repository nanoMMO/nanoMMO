#ifndef NANOMMO_CLIENT_I18N_NAMES_H_
#define NANOMMO_CLIENT_I18N_NAMES_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "common/content/content.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// Translated content names. ClientHash() hashes the English ones.
const char* NameOf(const items::Item& item);
const char* NameOf(const skills::Skill& skill);
const char* NameOf(const skills::Part& part);
const char* NameOf(const skills::Beat& beat);
const char* NameOf(const monsters::Kind& kind);
const char* NameOf(const npcs::Kind& kind);
const char* NameOf(const quests::Quest& quest);
const char* NameOf(const recipes::Recipe& recipe);
const char* NameOf(const factions::Faction& faction);
const char* NameOf(const campus::Point& point);
const char* NameOf(const resources::Resource& resource);
const char* NameOf(const figures::Hair& hair);
const char* NameOf(const rig::Build& build);

const char* NameOf(uint32_t kind, const monsters::Skill& skill);

const char* NameOf(items::Slot slot);

const char* NameOf(recipes::Profession profession);

/// "Takes a weapon in each hand.", or empty for ANY.
const char* RuleOf(skills::Skill::Grip grip);

const char* TextOf(const quests::Quest& quest);

/// What the giver says once the goal is reached.
const char* ThanksOf(const quests::Quest& quest);
const char* PageOf(const quests::Quest& quest, const quests::Meet& meet,
                   int page);

const char* GiverOf(const Content& content, const quests::Quest& quest);

/// "Guard, by the road to the gate", with the place from the NPC's spawn.
std::string PersonOf(const Content& content, const quests::Quest& quest,
                     const quests::Meet& meet);

const char* PlaceOf(const quests::Quest& quest, const quests::Visit& visit);

/// "The mill bridge, Meadows".
std::string PlaceWithLand(const quests::Quest& quest,
                          const quests::Visit& visit);

const char* TextOf(const npcs::Kind& kind, const npcs::Line& line);

/// What a stage of a dungeon asks for.
const char* GoalOf(const dungeon::Stage& stage);

/// With the lines and the names of the speakers in the player's language.
cinematics::Cinematic Translated(cinematics::Cinematic cinematic,
                                 const NpcTable& npcs);

std::string NameOf(const monsters::Kind& kind, uint32_t count);

/// "Corrupted Wild Horse".
std::string CorruptedNameOf(const monsters::Kind& kind);

/// "a Bone", "3 Bones".
std::string NameOf(const items::Item& item, uint32_t count);

/// Looked up by the English name, returned unchanged if unknown.
std::string LandName(std::string_view land);
std::string TownName(std::string_view town);
std::string CrossingName(std::string_view crossing);

/// With an article where the language needs one, as in "The Meadows".
std::string LandTitle(const Land& land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_NAMES_H_
