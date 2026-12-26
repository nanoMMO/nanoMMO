# Quests

Quest givers are NPCs who ask for kills of one monster kind, or for a visit to a few people. Quests
are entries in `data/quests.txtpb`, with a name, the NPC kind of the giver, what they say, the goal,
and the experience, gold and prizes (see [The quests file](#the-quests-file)). A new quest of either sort
needs no code.

| Quest | Giver | Asks for | Gives |
|---|---|---|---|
| New in Kindlewick | The storyteller, Meadows, from the start | The storyteller, then the guard, the healer and the merchant | 100 experience, 50 gold |
| Webs by the Road | The guard, Meadows | 3 Spiders past the gate | 150 experience, 2 Health Potions |
| Ash and Bone | The ash warden, Ashlands | 5 Ash Skeletons | 400 experience, the Ash Buckler |
| Rest for the Crypt | The healers, Meadows and Ashlands | 4 Crypt Skeletons | 600 experience, 3 Health Potions |

An NPC with a quest for the player shows a gold `!` (to take) or `?` (to turn in) over its head, and
a click opens its quests. An NPC left to meet has a speech bubble instead, over its head, on the
minimap, on the map with its name, and on the compass. Quests in progress are tracked under the
minimap, with kill counts or with the people left to meet and where they stand, and T opens the
Quests tab of the menu (`QuestLog`, `client/ui/quest_window.h`).

- The client sends `Input`'s `take` or `turn_in` once, with the NPC id and the quest id. The world
  checks that the NPC is of the kind of the giver, in the same land and within talking reach, and
  that the quest can be taken or turned in, or says why not in a chat line from nobody.
- A click on an NPC left to meet opens `TalkWindow` (`client/ui/talk_window.h`) on what it says, a
  page at a time. The client sends `Input`'s `hear` once, with the NPC id and the quest id, as the
  last page shows. `Quests::Hear` checks reach, that the player is on the quest and that the person is
  in the current stage, counts each person once, and sends a chat line of progress. The last page
  also leads to the quests, wares or stories of the NPC.
- A character has the quests with `starts` from its first login, or from the next one if it is older
  than the quest ([Starting quests](#starting-quests)).
- Giving up sends `Input`'s `give_up` with the quest id, once, and needs no NPC near. The world
  removes the quest and its progress (`Quests::GiveUp`), and its giver shows a `!` again. Taking it again
  starts from zero. A quest the player isn't on is refused, and one turned in stays done.
- A kill counts for each quest in progress that asks for its kind, up to the count, with a chat line
  of progress, the last naming who to go back to. The killing blow counts, as for experience and
  loot.
- Turning in gives the experience, which heals at a new level as a kill does, and the gold and prizes
  into the bag, rolled as loot is. They go into a copy of the bag first, which means a bag without room for
  all of them gets none and the quest waits. A quest turned in is done and can't be taken again.
- A flag is a short name set on a player. Turning a quest in sets the flags in its `sets`, and a
  giver gives a quest to a player with the flags in its `needs` and none of those in its `unless`,
  which `Quests::Take` checks, while the client follows the same rule for the `!` and the quest
  window. An NPC's `lines` show over its quests by that rule too (`Meets`,
  `common/content/quests.h`).
- Quests go to their player alone, over TCP, as `World`'s `quests`, those in progress with their
  progress, those done and the player's flags, on joining and when they change, which moves them to
  their next revision.
- They are saved with the rest of the player (see [Saving players](saving.md)).

## People to meet

| Field of `meet` | Holds |
|---|---|
| `npc` | The NPC kind to meet, once per quest |
| `text` | What they say, a page per entry of up to 300 bytes (`kMostPage`), which fits the talk window of a phone |
| `stage` | From 0. The people of a stage can be met in either order, once all those of the lower stages have been met |

The tracker shows a person with the place they stand at, as in "Guard, by the road to the gate". The
place is the `where` of the NPC's spawn ([NPCs](npcs.md#the-schema)), beside its position, which
keeps the two together when an NPC moves. The marks in the world, on the maps and on the compass
follow the NPCs that the server sends.

The progress of a player is a mask with a bit per person, by the index in `meet`, saved in the
number that counts the kills of other quests. Entries are therefore appended and stay in order once
players have the quest. `Waiting` (`common/content/quests.h`) gives the people left in the current
stage, for the server, the client and the bots.

## Starting quests

A character gets a quest with `starts` as it enters the world (`Quests::GiveStarting`), whether it is
new or was made before the quest existed. The world then sets the flag `offered_<id>` on the player.
A player who gives the quest up keeps the flag, and gets the quest again from its giver when they
ask. Flags are saved with the quests, and a server from before this feature saves flags it doesn't
know as they came, along with the progress, which spares the database a migration.

## The quests file

The quests are in `data/quests.txtpb`, which is short enough to show whole.

??? note "common/content/quests.proto"

    ```protobuf
    --8<-- "common/content/quests.proto"
    ```

| Field | Holds |
|---|---|
| `id` | From 1, kept for good, as the progress of players is saved by it |
| `name`, `text` | The English name and what the giver says, translated as `quest <id>` ([Translations](translations.md)) |
| `giver` | The NPC kind that gives it and takes it back once it is done |
| `land` | The land of the giver and of the people to meet, for kinds that stand in several lands. Without it, the quest is given in all of them |
| `starts` | Whether characters have it from the start, once each ([Starting quests](#starting-quests)) |
| `kill` | The `monster` kind it asks for, and how many (`count`) |
| `meet` | The people it asks for in place of `kill`, up to 32 ([People to meet](#people-to-meet)) |
| `thanks` | What the giver says once the goal is reached, where `text` shows without it |
| `experience`, `gold`, `prizes` | What a player gets for it, with each prize an `item` and a `count` |
| `sets` | Flags, short names, which turning it in sets on the player |
| `needs`, `unless` | The flags a player has to have for the giver to give it, and those they mustn't have |

```protobuf
--8<-- "data/quests.txtpb"
```

### Checks

A quest has a giver, asks for either kills or people, and gives a positive count of each prize
(`common/content/quests.cc`). It asks for each person once, with at least one page of text. Across
files, its giver and people are in the NPCs file and stand in its land, the spawns of its people
have a `where`, its monster is in the monsters file and its prizes are in the items file. The
content graph also reports a quest with a person out of reach of a new player
([Content](content.md)).

The file goes into the content hash in full, which makes a change to it a client rebuild
([Content](content.md#client-hash)).
