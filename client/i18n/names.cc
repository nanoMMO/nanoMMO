#include "client/i18n/names.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "common/content/quests.h"
#include "common/protocol/messages.h"

namespace nanommo {

const char* NameOf(const items::Item& item) {
  return Tr(absl::StrCat("item ", item.id()), item.name().c_str());
}

const char* NameOf(const skills::Skill& skill) {
  return Tr(absl::StrCat("skill ", skill.id()), skill.name().c_str());
}

const char* NameOf(const skills::Part& part) {
  return Tr(absl::StrCat("part ", part.id()), part.name().c_str());
}

const char* NameOf(const skills::Beat& beat) {
  return Tr(absl::StrCat("beat ", beat.id()), beat.name().c_str());
}

const char* NameOf(const monsters::Kind& kind) {
  return Tr(absl::StrCat("monster ", kind.id()), kind.name().c_str());
}

const char* NameOf(const npcs::Kind& kind) {
  return Tr(absl::StrCat("npc ", kind.id()), kind.name().c_str());
}

const char* NameOf(const quests::Quest& quest) {
  return Tr(absl::StrCat("quest ", quest.id()), quest.name().c_str());
}

const char* NameOf(const recipes::Recipe& recipe) {
  return Tr(absl::StrCat("recipe ", recipe.id()), recipe.name().c_str());
}

const char* NameOf(const factions::Faction& faction) {
  return Tr(absl::StrCat("faction ", faction.id()), faction.name().c_str());
}

const char* NameOf(const campus::Point& point) {
  return Tr(absl::StrCat("point ", point.id()), point.name().c_str());
}

const char* NameOf(const resources::Resource& resource) {
  return Tr(absl::StrCat("resource ", resource.id()), resource.name().c_str());
}

const char* NameOf(const figures::Hair& hair) {
  return Tr("hair", hair.name().c_str());
}

const char* NameOf(const rig::Build& build) {
  return Tr("build", build.name().c_str());
}

const char* NameOf(uint32_t kind, const monsters::Skill& skill) {
  return Tr(absl::StrCat("monster ", kind, " skill ", skill.id()),
            skill.name().c_str());
}

const char* TextOf(const quests::Quest& quest) {
  return Tr(absl::StrCat("quest ", quest.id()), quest.text().c_str());
}

const char* ThanksOf(const quests::Quest& quest) {
  return quest.thanks().empty()
             ? TextOf(quest)
             : Tr(absl::StrCat("quest ", quest.id()), quest.thanks().c_str());
}

const char* PageOf(const quests::Quest& quest, const quests::Meet& meet,
                   int page) {
  return Tr(absl::StrCat("quest ", quest.id()), meet.text(page).c_str());
}

const char* GiverOf(const Content& content, const quests::Quest& quest) {
  const auto giver = content.npcs.kinds.find(quest.giver());
  return giver != content.npcs.kinds.end() ? NameOf(giver->second)
                                           : Tr("someone");
}

std::string PersonOf(const Content& content, const quests::Quest& quest,
                     const quests::Meet& meet) {
  const auto kind = content.npcs.kinds.find(meet.npc());
  const char* name =
      kind != content.npcs.kinds.end() ? NameOf(kind->second) : Tr("someone");
  const auto spawn =
      std::ranges::find_if(content.npcs.spawns, [&](const npcs::Spawn& stands) {
        return stands.kind() == meet.npc() && !stands.where().empty() &&
               TakesPlaceIn(quest, stands.land());
      });
  if (spawn == content.npcs.spawns.end()) {
    return name;
  }
  return absl::Substitute(
      Tr("$0, $1"), name,
      Tr(absl::StrCat("npc ", meet.npc()), spawn->where().c_str()));
}

const char* PlaceOf(const quests::Quest& quest, const quests::Visit& visit) {
  return Tr(absl::StrCat("quest ", quest.id()), visit.where().c_str());
}

std::string PlaceWithLand(const quests::Quest& quest,
                          const quests::Visit& visit) {
  return absl::Substitute(Tr("$0, $1"), PlaceOf(quest, visit),
                          LandName(visit.land()));
}

const char* TextOf(const npcs::Kind& kind, const npcs::Line& line) {
  return Tr(absl::StrCat("npc ", kind.id()), line.text().c_str());
}

const char* GoalOf(const dungeon::Stage& stage) {
  return Tr("stage", stage.goal().c_str());
}

cinematics::Cinematic Translated(cinematics::Cinematic cinematic,
                                 const NpcTable& npcs) {
  const std::string context = absl::StrCat("cinematic ", cinematic.id());
  for (cinema::Shot& shot : *cinematic.mutable_shots()) {
    for (cinema::Line& line : *shot.mutable_lines()) {
      line.set_text(Tr(context, line.text().c_str()));
      const auto speaker = npcs.kinds.find(line.npc());
      if (!line.who().empty()) {
        line.set_who(Tr(context, line.who().c_str()));
      } else if (speaker != npcs.kinds.end()) {
        line.set_who(NameOf(speaker->second));
      }
    }
  }
  return cinematic;
}

const char* NameOf(items::Slot slot) {
  switch (slot) {
    case items::SLOT_MAIN_HAND:
      return Tr("main hand");
    case items::SLOT_OFF_HAND:
      return Tr("off hand");
    case items::SLOT_HEAD:
      return Tr("head");
    case items::SLOT_BODY:
      return Tr("body");
    case items::SLOT_LEGS:
      return Tr("legs");
    case items::SLOT_FEET:
      return Tr("feet");
    case items::SLOT_PET:
      return Tr("pet");
    case items::SLOT_BACK:
      return Tr("back");
    case items::SLOT_MOUNT:
      return Tr("mount");
    default:
      return Tr("nowhere");
  }
}

const char* RuleOf(skills::Skill::Grip grip) {
  switch (grip) {
    case skills::Skill::TWO_HANDED:
      return Tr("Takes a weapon held in both hands.");
    case skills::Skill::PAIR:
      return Tr("Takes a weapon in each hand.");
    default:
      return "";
  }
}

const char* NameOf(recipes::Profession profession) {
  switch (profession) {
    case recipes::WEAPONSMITHING:
      return Tr("Weaponsmithing");
    case recipes::ALCHEMY:
      return Tr("Alchemy");
    case recipes::FISHING:
      return Tr("Fishing");
    case recipes::MINING:
      return Tr("Mining");
    case recipes::HERBALISM:
      return Tr("Herbalism");
    default:
      return Tr("Armorsmithing");
  }
}

std::string NameOf(const monsters::Kind& kind, uint32_t count) {
  const auto [one, many] = Counted(kind);
  return absl::Substitute(TrN(absl::StrCat("monster ", kind.id()), one.c_str(),
                              many.c_str(), count),
                          count);
}

std::string CorruptedNameOf(const monsters::Kind& kind) {
  // Translators: $0 is a monster of each gender. Use words that don't change
  // with it.
  return absl::Substitute(Tr("Corrupted $0"), NameOf(kind));
}

std::string NameOf(const items::Item& item, uint32_t count) {
  const auto [one, many] = Counted(item);
  return absl::Substitute(
      TrN(absl::StrCat("item ", item.id()), one.c_str(), many.c_str(), count),
      count);
}

std::string LandName(std::string_view land) {
  return Tr("land", std::string(land).c_str());
}

std::string TownName(std::string_view town) {
  return Tr("town", std::string(town).c_str());
}

std::string CrossingName(std::string_view crossing) {
  return Tr("crossing", std::string(crossing).c_str());
}

std::string LandTitle(const Land& land) {
  const std::string name = LandName(land.name);
  // Translators: $0 is the land's name, which this makes a title.
  return land.proper ? name : absl::Substitute(Tr("The $0"), name);
}

}  // namespace nanommo
