# Monsters

Kinds of monster, where monsters live and the bodies they are drawn with are in
`data/monsters.txtpb`, whose schema is `common/content/monsters.proto`. How monsters wander, chase,
fight and respawn is in [Gameplay](gameplay.md#monsters-health-and-levels), and how the bosses fight
in [The world boss](gameplay.md#the-world-boss).

## The schema

??? note "common/content/monsters.proto"

    ```protobuf
    --8<-- "common/content/monsters.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, translated as `monster <id>` ([Translations](translations.md)) |
| `level`, `max_health`, `experience` | server | The level sent with its name, its health, and the experience its killer gets |
| `fight` | server | Reach, swing and hit times, damage, and in metres how far it sees, chases from its home (`leash`) and wanders |
| `loot`, `gold` | server | Items it drops, each with a `chance` and a count from `min` to `max`, and gold from `min` to `max` |
| `look` | client | Its `body` by name, `height`, `tint`, the item it `holds`, the skill it swings with (`swing`), `tower` (drawn in stones, without a body) or `spider` (walked on eight legs by the client's controller, see [The spider](spider.md#in-the-game)) |
| `skills` | both | Telegraphed blows, below |
| `phases` | both | The stages of a boss, below |
| `respawn_ms` | server | How long it lies dead, 10 s when unset |

The file also holds `spawns`, monsters with a fixed home `x` metres east and `z` metres south of the
middle of a land, `camps`, a `count` of a kind in places the land's seed picks, and `bodies`, the
parts of a body on the players' rig that a look names.

## An example

The Skeleton is the first monster of the Meadows, at level 1 with 50 health. It holds the Sword
(item 1) and swings with Strike (skill 5), sees players 3 m away and gives up 4 m from its home. It
drops one to three Bones (item 3) six times in ten, and gold from 1 to 5.

```protobuf
--8<-- "data/monsters.txtpb:skeleton"
```

## Skills

A monster's `skills` are telegraphed blows ([Monsters' skills](gameplay.md#monsters-skills)), which
it uses in place of a swing once one is ready, in the order of the file.

| Field | Read by | Meaning |
|---|---|---|
| `id` | both | Unique among its kind's skills |
| `name` | client | |
| `shape` | client | `CIRCLE` round the monster, or `CONE` in front of it, `arc` degrees wide |
| `size` | client | How far out the shape goes, in metres |
| `telegraph_ms` | client | How long the monster winds up, glowing, before the skill lands |
| `color` | client | |
| `damage` | server | |
| `cooldown_ms` | server | Counted from the start of the skill |
| `range` | server | How near its target has to be for the skill to start |

## Bosses

A kind with `phases` is a boss. A phase has the `health` it starts at, in percent of the most health
of the boss (the first at 100), its `skills`, as ids among the kind's, which the boss uses in that
phase and in the kind's order, and its `adds`, a count of a `kind` that appears round the boss as the
phase starts. The client marks phase starts on the boss bar, while skills, adds and `respawn_ms` are
the server's.

The Bone Colossus slams and sweeps from full health, adds its lance and three Skeletons at 60%, and
its storm and three Ash Skeletons at 30%.

```protobuf
--8<-- "data/monsters.txtpb:phases"
```

## Where they live

Three Ash Skeletons keep fixed homes round the middle of the Ashlands, the two bosses have theirs in
the Meadows, and camps spread the rest over their land. Campus Martius has its wardens, guardians and
towers from the [campus file](factions.md#campus-martius).

```protobuf
--8<-- "data/monsters.txtpb:homes"
```

## Checks

The servers and the client refuse a file whose monsters break these rules
(`common/content/monsters.cc`), with the kind or skill named in the error.

| Rule | Error |
|---|---|
| A skill has a size, a range above 0 and at most its size, and an arc when it is a cone | `<skill> has no size`, `is a cone without an arc`, `starts from <range> metres, outside its <size>` |
| A telegraph shows for at least 500 ms (`kShortestTelegraph`), and the cooldown lasts at least as long | `shows for <ms> ms, too short to step out of`, `cools down in <ms> ms, before it lands` |
| The first phase starts at 100%, and later ones below the one before and above 0 | `starts at <health>% of its health, not at 100%`, `starts at 0%, when it's dead`, `isn't below phase <i>'s` |
| A phase uses skills of its kind and calls up a positive count of a kind in the file | `uses a skill <id> it doesn't have`, `calls up a kind <id> that isn't in the file`, `calls up no <name>s` |
| Drop chances are above 0 and at most 1, and drop counts and gold go from less to more | `drops item <id> with a chance of <chance>`, `drops from <min> to <max>` |
| A fixed home leashes the monster short of the middle of its land, where players respawn | `could chase players in the middle of the <land>` |
| A body has a name of its own, and a look names a body in the file | `a body has the name "<name>", which is empty or another's`, `has a body "<name>" that isn't in the file` |

A kind keeps its id for good, as monsters go to clients by kind. The ids, names and looks of kinds,
their skills without `damage`, `cooldown_ms` and `range`, and the health their phases start at go
into the content hash, which makes a new look or name a client rebuild while damage, sight and leash
change with a restart of the world servers ([Content](content.md#client-hash)).
