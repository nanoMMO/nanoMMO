#ifndef NANOMMO_SERVER_TESTING_TEST_CONTENT_H_
#define NANOMMO_SERVER_TESTING_TEST_CONTENT_H_

#include <cstdint>
#include <map>
#include <memory>
#include <utility>

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/content/monsters.h"
#include "common/content/npcs.h"
#include "common/content/quests.h"
#include "common/content/skills.h"

namespace nanommo::testing {
inline ItemTable Sword() {
  return *ParseItems(R"pb(
    starting { item: 1 }
    items {
      id: 1
      weapon { reach: 1.6 swing_ms: 2000 hit_ms: 900 damage: 15 }
      equip { slot: SLOT_MAIN_HAND }
    }
  )pb");
}

inline SkillTable Kick() {
  return *ParseSkills(R"pb(
    skills {
      id: 1
      name: "Kick"
      level: 2
      cooldown_ms: 6000
      effect { cast_ms: 1000 hit_ms: 500 reach: 1.4 damage: 10 push: 3 }
    }
  )pb");
}

inline ItemTable Gear() {
  return *ParseItems(R"pb(
    starting { item: 1 }
    starting { item: 2 count: 3 }
    items {
      id: 1
      name: "Sword"
      weapon { reach: 1.6 swing_ms: 2000 hit_ms: 900 damage: 15 }
      equip { slot: SLOT_MAIN_HAND }
    }
    items {
      id: 2
      name: "Potion"
      stack: 10
      use { heal: 40 cooldown_ms: 10000 }
    }
    items { id: 3 name: "Bone" stack: 50 }
    items {
      id: 4
      name: "Cap"
      equip {
        slot: SLOT_HEAD
        modifiers { stat: STAT_ARMOUR amount: 2 }
        modifiers { stat: STAT_HEALTH amount: 10 }
      }
    }
    items {
      id: 5
      name: "Blade"
      weapon { reach: 1.6 swing_ms: 2000 hit_ms: 900 damage: 20 }
      equip {
        slot: SLOT_MAIN_HAND
        modifiers { stat: STAT_DAMAGE amount: 1 }
      }
      rolls { stat: STAT_DAMAGE min: 2 max: 4 }
    }
  )pb");
}

inline NpcTable Townsfolk() {
  return *ParseNpcs(R"pb(
    kinds {
      id: 1
      name: "Guard"
      look { skin: 0xF1C49CFF }
    }
    kinds {
      id: 3
      name: "Healer"
      look { skin: 0xF1C49CFF }
    }
    kinds {
      id: 5
      name: "Storyteller"
      look { skin: 0xF1C49CFF }
    }
  )pb");
}

/// Quest 4, which players start with.
inline std::map<uint32_t, quests::Quest> Faces() {
  return *ParseQuests(R"pb(
    quests {
      id: 4
      name: "Faces"
      giver: 5
      land: "Meadows"
      starts: true
      meet { npc: 5 text: "Hello!" }
      meet { npc: 1 stage: 1 text: "Mind the gate." }
      meet { npc: 3 stage: 1 text: "Mind your health." }
      experience: 100
      gold: 50
    }
  )pb");
}

inline constexpr uint32_t kStrike = 100;

inline SkillTable WithStrike(SkillTable skills) {
  skills::Skill strike;
  strike.set_id(kStrike);
  strike.set_name("Strike");
  strike.set_level(1);
  strike.mutable_effect()->set_weapon(true);
  skills.by_id[kStrike] = strike;
  skills.starting.insert(kStrike);
  skills.attack = kStrike;
  return skills;
}

inline std::shared_ptr<const Content> With(
    ItemTable items, SkillTable skills = {}, MonsterTable monsters = {},
    std::map<uint32_t, quests::Quest> quests = {}) {
  return std::make_shared<const Content>(
      Content{.items = std::move(items),
              .monsters = std::move(monsters),
              .quests = std::move(quests),
              .skills = WithStrike(std::move(skills))});
}

inline std::map<uint32_t, quests::Quest> Bones() {
  return *ParseQuests(R"pb(
    quests {
      id: 1
      name: "Bones"
      giver: 1
      kill { monster: 1 count: 3 }
      experience: 100
      prizes { item: 2 count: 2 }
    }
  )pb");
}

inline monsters::Kind Skeleton() {
  return ParseMonsters(R"pb(
           kinds {
             id: 1
             name: "Skeleton"
             level: 1
             max_health: 50
             experience: 50
             fight {
               damage: 5
               swing_ms: 900
               hit_ms: 650
               reach: 1.2
               sight: 3
               leash: 4
               wander: 3
             }
           }
         )pb")
      ->kinds.at(1);
}

}  // namespace nanommo::testing

#endif  // NANOMMO_SERVER_TESTING_TEST_CONTENT_H_
