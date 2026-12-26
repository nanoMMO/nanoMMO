# Factions and Campus Martius

## Factions

Three factions are defined in `data/factions.txtpb`, each with an id, a colour and a herald,
which is an NPC kind (see [The factions file](#the-factions-file)).

| Id | Faction | Colour | Herald (NPC kind) |
|---|---|---|---|
| 1 | Concordia | `#4A90E2`, sky blue | Herald of Concordia (7) |
| 2 | Fortuna | `#E8C547`, gold | Herald of Fortuna (8) |
| 3 | Victoria | `#D93A49`, crimson | Herald of Victoria (9) |

A new character has none. The three heralds stand in the Meadows, round the open watchtower at the north-west of the town, and a click on
one within talking reach opens its window, whose Enlist and then Swear send the herald's id to the
world. The oath is permanent, and a herald turns away a player who is already sworn. The offline world
has the heralds with the same rules, though it doesn't save.

- Factions are hostile in Campus Martius alone (below). Elsewhere players hurt each other in duels
  and guild wars, and guilds have no faction, which lets guildmates be sworn to different ones.
- A sworn player has a diamond in the faction colour before their name over their head, and the
  faction's name on their Character tab. Both come with their name, once a second.
- Faction names are Latin and stay the same in each language, while the heralds' names are
  translated.
- The faction is part of the tick's save, and the saver writes it to `players.faction`, from schema
  V18, where it is still empty ([Saving players](saving.md)).

Why a faction is sworn once, at a herald, and why guilds have none, is
[decision 47](decisions/0047-a-faction-is-sworn-to-once-at-its-herald-and-means-nothing-in-a-fight-yet.md).

## Campus Martius

Campus Martius is a battlefield where the factions fight, run by another instance of the world.

| | |
|---|---|
| Hours | 19:00 UTC daily, with lobbies until 19:30 and the fight until 20:00 (`openings`, `lobby_minutes` and `minutes` in `data/campus.txtpb`) |
| Lobbies | a room for each faction, with six walls and six columns round its middle (`lobby` in `data/campus.txtpb`) |
| Level | all fight with the health and the extra damage of level 20, and with their own gear and skills (`level` in `data/campus.txtpb`) |
| Server | the world's instance with `NANOMMO_CAMPUS=1` ([Worlds](worlds.md#campus-martius)) |
| Land | `Campus Martius` in `data/world.txtpb`, the world's seed + 3000, canyons in a plateau of volcanic glass ([Canyons](island.md#canyons)) |
| Bases | 110 m from the center, Concordia's north, Fortuna's south-east, Victoria's south-west |
| Respawn | at your base, at full health, 10 s after death |
| Admin | can open it out of hours ([Deployment](deployment.md#campus-martius)) |

![The base of Concordia in Campus Martius from above, with its wall, arches, flags and towers among the canyons](screens/campus-martius.webp)

```
                 Concordia
               /     |     \
            Boar     |     Wolf        main canyons, 15 m wide
           /    \    |    /    \       side canyons, 12 m
          |       - Eagle -      |     passes, 8.5 m
          |      /   |    \      |
        Victoria     |     Fortuna
               \   Horse   /
```

A base is a round court 50 m across, behind a wall with an arch over each of its three ways out. A
main canyon goes from it to the Eagle in the middle, and one on each side to the boss that it shares
with the next base. From those bosses, narrow passes lead to the Eagle as well. The walls are too steep to climb,
and riding, flight and gates are off here, which leaves the canyons as the way for everyone. At a run
it takes about 40 s from a base to the Eagle.

Campus Martius opens with its lobbies, which hold the players of each faction in a separate room,
away from the field and the other factions, while they gather. A herald sends its own sworn
players to their lobby while more than a minute of the lobbies is left, and its window shows the
minutes left of them. As the lobbies close, the fight starts, which takes the players of all lobbies
to their faction's bases on the field (`Copies::Muster`). From then on the heralds send their players
straight to their base, until the last minute. The chat of everyone there counts down to the fight at multiples of five minutes and
at the last minute, and the board in the top left corner counts the players who wait in each lobby in
place of the scores. A player who dies in a lobby comes back in the middle of
its room.

A lobby is a round hall 80 m across. The `lobby` in `data/campus.txtpb` sets the walls and columns,
which the server stops players at (`RoomOf` in `server/world/field.cc`), and the drum, the dome and
its oculus, which the client builds over them with the masonry of the castle
(`client/scenery/castle/rotunda.cc`). Flags of the faction hang between the columns, and the emblem
is laid into the floor.

![The lobby of Victoria in Campus Martius, a round hall with a dome, with red flags between its columns and a laurel in the floor](screens/campus-lobby.webp)

Opened without lobbies, by `lobby_minutes` of 0 or by a game master's `/battle 0 10`, Campus
Martius starts with the fight. A herald's window shows the next opening while it is closed. As the field closes, everyone there
goes back to their world by the herald they came from, healed. A logout or a lost connection there
saves the player by their herald. The offline world has no Campus Martius.

Players of another faction are hostile there (`Rivals`, which `World::Hostile` checks beside
duellists and wars), and they can be picked like a monster. Players are anonymous in Campus Martius.
A flag in the color of their faction with its `emblem` (`data/factions.txtpb`) hangs over their heads
in place of a name. The flag has one cut, from `TraceFlag` in `client/figures/emblems.cc`, over the
heads, on the board, between the columns of the lobby, on the walls of the bases and behind the heralds
in the town. The target's frame has the name of the faction, and so do the lines in the chat
about kills. A blow kills as in a
war, for no experience or loot, while your own faction can't be hurt. Duels and guild wars go on as
elsewhere. The chat of everyone there gets the opening, kills, captures, a minute's warning, and at
the close the faction ahead on score, or a shared lead.

### Score

Scores and kills are kept in memory by `Field` (`server/world/field.h`) and start from zero at each
opening. The board in the top left corner lists the factions by score under the time that is left, each with its
emblem, kills and standing towers. In the lobby it counts the players who wait. The compass marks the
standards in the colors of their holders. A score wins nothing yet.

![The board of the battle over the one of the lobby](screens/board.webp)

| Event | Points | Constant |
|---|---|---|
| A rival killed | 1 | `kKillScore` |
| A standard taken | 10 | `kStandardScore` |
| A tower taken | 25 | `kTowerScore` |
| A base's last tower | 50 more | `kBaseScore` |

A guardian's kills count for no faction.

### Standards

Four standards (`points` in `campus.txtpb`) are the courts where the canyons meet, each held by its
boss, a [spider of bones](ai/spiders.md#spiders-of-bones) with ten legs and a person's skull. Its
heart and the stain of its bones have the color of the faction that it fights for, and a warden's glow
like embers. The Eagle is at the center, while the Wolf (between Concordia and Fortuna), the Horse
(Fortuna and Victoria) and the Boar (Victoria and Concordia) are 78 m out. The compass and the map
mark each one.

![The Guardian, a spider of bones with ten legs, in a canyon of Campus Martius](screens/guardian.webp)

| Boss | Health | Skills | Behaviour |
|---|---|---|---|
| Warden of Mars | 2,000 | the Bone Colossus's slam, and its sweep from 50% health | holds the standard at the opening, attacks within 11 m, goes home healed once its attackers are 12 m from the standard |
| Guardian | 3,000 | slam, sweep, and the Bone Lance from 40% health | rises 5 s (`kLies`) after a capture in the taker's colours, attacks the taker's rivals, can't be picked or hurt by its own faction |

A standard goes to the faction that dealt the most damage to its boss over the fight, whoever landed
the last blow, and a tie goes to the tied faction that struck last. Players who leave mid-fight still
count. Beating another faction's guardian the same way takes the standard over. The bosses give no
experience or loot.

### Towers

Five towers stand in each base (`towers` in `campus.txtpb`), two by the front arch, one by each side
arch and one in front of the place where the base's dead come back to defend them. A tower has 9,000
health and takes damage
from other factions' players alone, by a swing or a skill. It heals fully 60 s (`kMends`) after its last hit. Once its health runs out it falls to the faction that dealt the most
damage since it was last whole, with the standards' tie rule, and stays a stump until the next
opening. The last tower to fall breaks its base, which adds to the score and has no other effect. The map
and minimap draw towers as squares in their faction's colour, and a fallen one as an outline.
Players walk through towers.

A tower throws balls of energy at the players who hit it (`Battlefield::Defend`), one at a time.

| Value | Where | Now |
|---|---|---|
| Damage, before armor | `fight` of the kind in `monsters.txtpb` | 70 |
| Time between throws | `swing_ms` | 2.4 s |
| Time until the ball lands | `hit_ms` | 1.1 s |
| Reach | `reach` | 18 m |
| How long it remembers a player after their hit | `Field::kAnswers` | 6 s |

- The target is picked at random for each throw, out of the remembered players who are alive and within
  reach without a wall between. A ball misses a player who has left the reach by the time it lands.
- `Monster.target` has the player's id for the clients, which draw the ball on its way to them
  ([Buildings](buildings.md#towers-of-campus-martius)).

![A tower of Concordia throws at the players who attack it](screens/tower-throws.webp)

### Code and decisions

The standards' bosses and the towers are EnTT entities in the battle land's `Field`, beside its
players and monsters, and clients get them as monsters
([Networking](networking.md#campus-martiuss-messages)). The client's `Enemy` takes your faction into
account there.

| Decision | Topic |
|---|---|
| [48](decisions/0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md) | A world instance with one land, open on a schedule |
| [49](decisions/0049-players-go-to-campus-martius-by-their-herald-are-saved-by-them-and-sent-home-as-it-closes.md) | Going by a herald, being saved by them, sent home at the close |
| [50](decisions/0050-factions-are-enemies-in-campus-martius-alone-and-its-kills-are-kept-in-memory.md) | Factions hostile there alone, kills in memory |
| [53](decisions/0053-campus-martiuss-standards-bosses-are-entt-entities-with-the-monsters-ids.md) | Standards' bosses as EnTT entities with monster ids |
| [54](decisions/0054-a-standard-goes-to-the-faction-that-hurt-its-boss-most-and-a-guardian-holds-it-for-them.md) | Standards go to the top damage dealer, held by a guardian |
| [55](decisions/0055-towers-fall-to-the-faction-that-hurt-them-most-and-the-board-ranks-by-a-score.md) | Towers fall to the top damage dealer, the board ranks by score |

## The factions file

The factions are in `data/factions.txtpb`, shown whole here.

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

## The campus file

The battlefield is in `data/campus.txtpb`, shown whole here. How its servers run is in
[Worlds and lands](worlds.md#campus-martius).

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
