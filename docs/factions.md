# Factions and Campus Martius

The factions are in `data/factions.txtpb` and their battlefield, Campus Martius, in
`data/campus.txtpb`, both shown whole here. How players swear to a faction and fight for the
standards is in [Factions](gameplay.md#factions), and how the Campus Martius servers run in
[Worlds and lands](worlds.md#campus-martius).

## Factions

??? note "common/content/factions.proto"

    ```protobuf
    --8<-- "common/content/factions.proto"
    ```

| Field | Holds |
|---|---|
| `id` | From 1, kept for good, as the faction of a player is saved by it |
| `name` | The English name, translated as `faction <id>` ([Translations](translations.md)) |
| `color` | As 0xRRGGBBAA, the mark by the names of its players |
| `herald` | The NPC kind who swears players in |

```protobuf
--8<-- "data/factions.txtpb"
```

Heralds are ordinary NPC kinds, dressed in the colour of their faction in the NPCs file, and a
faction whose herald stands in no land can't be joined. A faction has a colour and a herald, which
no other faction shares (`common/content/factions.cc`). Across files, its herald is in the NPCs file
and it has a base in Campus Martius.

## Campus Martius

??? note "common/content/campus.proto"

    ```protobuf
    --8<-- "common/content/campus.proto"
    ```

| Field | Holds |
|---|---|
| `openings` | `hour` and `minute`, UTC |
| `minutes` | How long the fight of each opening lasts |
| `lobby_minutes` | How long the lobbies last from the opening, before the fight, or 0 for an opening that starts with the fight |
| `level` | The level all players get their health and extra damage from in the lobbies and the fight, whatever their experience, or 0 to keep each player's. Their gear still counts, and `HealthOffTheField` scales the health back when they leave |
| `lobby` | The room of each faction's lobby, a `Room` with `sides` walls round a middle whose corners are `size` metres out, `wall_height` and `wall_thickness` in metres, and `columns` pillars on a `ring` of that radius, `column_thickness` across and `column_height` tall |
| `lobby_look` | The colours of the room's `wall`, `floor` and `column`, as `0xRRGGBBAA` |
| `bases` | A `faction` id, and `x`, `z` in metres from the middle of the field, where its players enter and respawn |
| `points` | Standards, with `id`, `name`, `x`, `z`, the `warden` boss kind that holds it at the opening and the `guardian` boss kind that holds it for a faction that takes it |
| `towers` | A `faction`, `x`, `z` and its `kind`, the Tower, whose `fight` has the damage, reach and timing of its throws |
| `tower_look` | The `stone` of the towers' bases and caps, as `0xRRGGBBAA`, or the land's rock for 0, and how far the towers show `cut` stone, from 0 to 1, which the client draws as courses of blocks |

```protobuf
--8<-- "data/campus.txtpb"
```

`OpeningAt`, `ClosesAt`, `NextOpening`, `BaseOf` and `PointOf` in `common/content/campus.h` read the
file for the servers, for the herald window, which shows the next opening, and for the clients, which
name the standards. `OpeningAt` gives the opening under way at a time as an `Opening`, with the
second its fight starts (`fights`, 0 without lobbies) and the second it closes (`closes`), taking a
game master's call where it lasts longer than the schedule's opening. `RoomOf` in
`server/world/walking.h` turns the `lobby` into the walls and columns that hold players in, and the
client's `Lobby` (`client/scenery/lobby.cc`) draws the same room as cubes on a cobbled floor, lifted
above the highest ground inside it.

Campus Martius opens at least once a day, at valid times of day, for a fight of a minute or more,
with its lobbies and fight lasting a day at most together, and a base per faction at most, all for
a faction. Standards have an id and a name, with ids
unique (`common/content/campus.cc`). Across files, bases and towers are for factions in the factions
file, and all bases, standards and towers stand inside the clearing of the field (`clearing` of
Campus Martius in the [world file](world.md)). A standard has a warden and a guardian that are boss
kinds without adds, since adds are monsters of the world and the bosses of the standards aren't,
and a tower is of a kind whose look is a tower.

Both files go into the content hash in full ([Content](content.md#client-hash)).
