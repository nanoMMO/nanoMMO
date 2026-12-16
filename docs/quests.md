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
| `kill` | The `monster` kind it asks for, and how many (`count`) |
| `experience`, `prizes` | What a player gets for it, with each prize an `item` and a `count` |
| `sets` | Flags, short names, which turning it in sets on the player |
| `needs`, `unless` | The flags a player has to have for the giver to give it, and those they mustn't have |

```protobuf
--8<-- "data/quests.txtpb"
```

A quest has a giver, asks for kills and gives a positive count of each prize
(`common/content/quests.cc`). Across files, its giver is in the NPCs file, its monster in the
monsters file and its prizes in the items file.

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
