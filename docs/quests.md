# Quests and recipes

Quests are in `data/quests.txtpb` and recipes in `data/recipes.txtpb`, both short enough to show
whole here. How players take and hand in quests is in [Quests](gameplay.md#quests), and how they
craft in [Crafting](gameplay.md#crafting).

## Quests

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

### People to meet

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

### Starting quests

A character gets a quest with `starts` as it enters the world (`Quests::GiveStarting`), whether it is
new or was made before the quest existed. The world then sets the flag `offered_<id>` on the player.
A player who gives the quest up keeps the flag, and gets the quest again from its giver when they
ask. Flags are saved with the quests, and a server from before this feature saves flags it doesn't
know as they came, along with the progress, which spares the database a migration.

### Checks

A quest has a giver, asks for either kills or people, and gives a positive count of each prize
(`common/content/quests.cc`). It asks for each person once, with at least one page of text. Across
files, its giver and people are in the NPCs file and stand in its land, the spawns of its people
have a `where`, its monster is in the monsters file and its prizes are in the items file. The
content graph also reports a quest with a person out of reach of a new player
([Content](content.md)).

## Recipes

??? note "common/content/recipes.proto"

    ```protobuf
    --8<-- "common/content/recipes.proto"
    ```

| Field | Holds |
|---|---|
| `id` | From 1, kept for good, as a client asks for a recipe by it |
| `name` | The English name, translated as `recipe <id>` |
| `inputs` | The items it takes, each an `item` and a `count`, which making it uses up |
| `output` | The item it makes, of the same shape |
| `seconds` | How long making it takes |
| `level` | The level in its profession a player needs, as players know all recipes at or below their level in each, which leaves no list per player to store |
| `profession` | `ARMOURSMITHING`, the default, `WEAPONSMITHING` or `ALCHEMY`, the craft a player levels in by making it |
| `experience` | What making it adds to the player's experience in its profession |

```protobuf
--8<-- "data/recipes.txtpb"
```

A recipe has a level, a duration and inputs, with a positive count of each item it takes and makes
(`common/content/recipes.cc`). Across files, its items are in the items file, each in a count of at
most a slot, which guarantees the output a slot that the inputs emptied.

Both files go into the content hash in full, which makes a change to either a client rebuild
([Content](content.md#client-hash)).
