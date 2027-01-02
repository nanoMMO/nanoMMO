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
one within talking reach opens a window, whose Enlist and then Swear send the herald's id to the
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
| Lobbies | a square room for each faction, with four walls and 16 columns in rows along them (`lobby` in `data/campus.txtpb`) |
| Level | all fight with the health and the extra damage of level 20, and with their gear and skills (`level` in `data/campus.txtpb`) |
| Server | the world's instance with `NANOMMO_CAMPUS=1` ([Worlds](worlds.md#campus-martius)) |
| Land | `Campus Martius` in `data/world.txtpb`, the world's seed + 3000, canyons in a plateau of volcanic glass ([Canyons](island.md#canyons)) |
| Bases | 110 m from the center, Concordia's north, Fortuna's south-east, Victoria's south-west |
| Respawn | at your base, at full health, 10 s after death |
| Admin | can open it out of hours ([Deployment](deployment.md#campus-martius)) |

![The base of Concordia in Campus Martius from above, with the walls, gate, yard, platform and towers among the canyons](screens/campus-martius.webp)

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

A base is a walled [fort](island.md#forts) of 44 by 40 m, whose gate faces the middle of the land. The yard is
open ground with two of the [towers](#towers). Stairs lead from there to a platform 2 m higher over the back of the
fort, with the other three and the place where the dead come back.

The three canyons of a base meet in front of the gate. One goes to the Eagle in the middle, and one on each
side to the boss that it shares with the next base. From those bosses, narrow passes lead to the Eagle as well. The
walls are too steep to climb, and riding, flight and gates are off here, which leaves the canyons as the way for
everyone. At a run it takes about 40 s from a base to the Eagle. The field lies under a blue sun in a dark sky, by
day as by night, and the floor is of the same volcanic glass as the walls.

Campus Martius opens with the lobbies, which hold the players of each faction in a separate room,
away from the field and the other factions, while they gather. A herald sends the sworn
players to their lobby while more than a minute of the lobbies is left, and the herald's window shows the
minutes left of them. As the lobbies close, the fight starts, which takes the players of all lobbies
to their faction's bases on the field (`Copies::Muster`). From then on the heralds send their players
straight to their base, until the last minute. The chat of everyone there counts down to the fight at multiples of five minutes and
at the last minute, and the board in the top left corner counts the players who wait in each lobby in
place of the scores. A player who dies in a lobby comes back in the middle of
the room.

A lobby is a square hall 72 m across. The `lobby` in `data/campus.txtpb` sets the walls and columns,
which the server stops players at (`RoomOf` in `server/world/field.cc`), and the drum, the vault and
the oculus, which the client builds over them with the masonry of the castle
(`client/scenery/castle/atrium.cc`). `AlongWalls` in `common/content/campus.h` spaces the columns evenly along the
walls, with one in each corner. The floor is of [a town's cobbles](castles.md#drawing), with bands in the color of
the faction on both sides of the columns, and the emblem is laid into the middle. The walls and the
columns are courses of beveled stones, and flags of the faction hang between them.

![The lobby of Victoria in Campus Martius, a square hall with red flags between the columns, a laurel in the floor and players in red cloaks and bronze armor](screens/campus-lobby.webp)

In a lobby and on the battlefield, players are seen in the uniform of their faction, which goes over the clothes they
wear and leaves their weapons, shields, pets and mounts as they are. Their heads are bare. Their stats come from what
they really wear, and their usual clothes are back as they leave Campus Martius.

| Faction | Uniform |
|---|---|
| Concordia | A blue gambeson, white trousers, navy boots and a blue cloak with an olive branch |
| Fortuna | A golden coat, dark trousers and boots, and a golden cloak with a wheel |
| Victoria | Bronze plate over red, and a red cloak with a laurel |

![The uniforms of Concordia, Fortuna and Victoria from the front and from behind](screens/uniforms.webp)

The client dresses the figures (`InUniform` in `common/content/factions.cc`, called by `Animator::Dressed`), while the
server and the messages go on with what each player wears. The clothes are ordinary items, which
the [Merchant](npcs.md#the-merchant) sells.

Opened without lobbies, by `lobby_minutes` of 0 or by a game master's `/battle 0 10`, Campus
Martius starts with the fight. A herald's window shows the next opening while it is closed. As the field closes, everyone there
goes back to their world by the herald they came from, healed. A logout or a lost connection there
saves the player by their herald. The offline world has no Campus Martius.

Players of another faction are hostile there (`Rivals`, which `World::Hostile` checks beside duellists and wars), and
they can be picked like a monster. Players are anonymous in Campus Martius, where uniforms tell the factions apart.
Rivals have the red crossed swords of an enemy over their heads, with a meter of their health but without a name
([The HUD](interface.md#the-hud)), and the heads of your faction stay free. The flags of a faction have one cut, from `TraceFlag` in
`client/figures/emblems.cc`, on the board, in the frame of a target, between the columns of the lobby, on the walls of
the bases and behind the heralds in the town. The target's frame has the name of the faction, and so do the lines in
the chat about kills. A blow kills as in a war, for no experience or loot, while your faction can't be hurt. Duels
and guild wars go on as elsewhere. The chat of everyone there gets the opening, kills, captures, a minute's warning,
and at the close the faction ahead on score, or a shared lead.

### Score

Scores and kills are kept in memory by `Field` (`server/world/field.h`) and start from zero at each
opening. The board in the top left corner has the factions under each other by score, with the time that is left over
them. A row has the flag, the score, a bar in the color of the faction, and the kills, the standing towers and the
standards that the faction holds. The bar is full for the faction ahead and shows the others as a share of that score.
In the lobby, the rows count the players who wait. A phone has the factions beside each other, without the bars. The
compass marks the standards in the colors of their holders. A score wins nothing yet.

![The board of the battle beside the one of the lobby](screens/board.webp)

| Event | Points | Constant |
|---|---|---|
| A rival killed | 1 | `kKillScore` |
| A standard taken | 10 | `kStandardScore` |
| A tower taken | 25 | `kTowerScore` |
| A base's last tower | 50 more | `kBaseScore` |

The kills of a guardian and of the small ones count for no faction.

### Standards

Four standards (`points` in `campus.txtpb`) are the courts where the canyons meet, each held by a
boss, a [spider of bones](ai/spiders.md#spiders-of-bones) with ten legs and a person's skull. The
heart and the stain of the bones have the color of the faction that it fights for, and a warden's glow
like embers. The Eagle is at the center, while the Wolf (between Concordia and Fortuna), the Horse
(Fortuna and Victoria) and the Boar (Victoria and Concordia) are 78 m out. The compass and the map
mark each one. The boss stands on a [platform](island.md#platforms-in-the-courts) with stairs on the four sides, and
players have to be up there with it to fight.

![The Warden of Mars behind the force field on the platform of the Eagle, with players of the three factions around it](screens/guardian.webp)

| Boss | Health | Skills | Behaviour |
|---|---|---|---|
| Warden of Mars | 2,000 | the slam of the Bone Colossus, and the sweep from 50% health | holds the standard at the opening, attacks within 11 m, goes home healed once the attackers are 12 m from the standard |
| Guardian | 3,000 | slam, sweep, and the Bone Lance from 40% health | rises 5 s (`kLies`) after a capture in the taker's colours, attacks the taker's rivals, can't be picked or hurt by that faction |

A standard goes to the faction that dealt the most damage to the boss over the fight, whoever landed
the last blow, and a tie goes to the tied faction that struck last. Players who leave mid-fight still
count. Beating another faction's guardian the same way takes the standard over. The bosses give no
experience or loot.

### Small guardians

The Guardian of a standard sends out small ones for the faction (`brood` in `campus.txtpb`). They march to the nearest
standard that the faction doesn't hold, and attack the players of the other factions on the way.

![Three small guardians of Concordia before the platform of the Eagle, with two players of Victoria in red cloaks fighting them and the Guardian inside the force field behind](screens/small-guardians.webp)

```
   held standard                               other standard
   ( guardian ) o  ---- Paths::Route() ---->  o ( boss )
                o                             waits there, and marches on
                start on a ring round         once the faction takes it
                the barrier
```

| Value | Where | Now |
|---|---|---|
| Group, and time between two | `count`, `every_s` | 3 every 30 s, the first 30 s after the capture |
| Alive at once, by standard | `most` | 6 |
| Life | `lasts_s` | 75 s |
| Health, damage before armor | `max_health`, `fight` of the Small Guardian in `monsters.txtpb` | 260, 10 every 1.3 s |
| Sight and speed | `sight`, `run_speed` | 11 m, 4.6 m/s, against 5.2 m/s of a player |

- They fall as another faction takes the standard that they came from.
- They hurt players alone, and barriers, bosses and towers take no damage from them. A kill gives no score, experience
  or loot on either side.
- One is a `Monster` with the `Side` of the faction and a `Spawned`, and fights by the code of the monsters.
  `Broods` (`server/world/broods.cc`) has the timers, the goals and the paths.
- A search for a path takes the longest of all this, and one runs per tick at most. After a fight or a wall, the way
  is searched again from where it stands, 2 s after the last search at the earliest.
- Paths don't know barriers and towers, and `Broods::KeepOut` moves a small guardian to their edge.

### Barriers

A boss rises inside a barrier (`barrier` of the standard in `campus.txtpb`), a hexagonal force field 14 m wide and 14 m
tall on the [platform](island.md#platforms-in-the-courts), which leaves 6 m to walk round it.
While the barrier stands, the boss takes no damage and doesn't act, and players can't walk through. A blow or a skill
aimed at the boss lands on the barrier (`Field::InFrontOf`).

```
                     health at 0
   standing  ----------------------->  broken
   hexagonal collider                  the boss fights and can be hurt
      ^      <-----------------------
      |       boss at full health for 60 s (kMends)
      |
   a new boss, 5 s after a capture
```

| Value | Where | Now |
|---|---|---|
| Health | `max_health` of the Barrier in `monsters.txtpb` | 2,400 |
| From the middle to a side | `girth` | 7 m, and 8.1 m to a corner |
| Height, in the picture alone | `height` of the look | 14 m |
| Healing without a hit | `Field::kMends` | all of it after 60 s |

- The barrier belongs to the holder of the standard, whose players can't hurt it. The one of a warden is open to
  all factions.
- Breaking it gives no points and doesn't count toward the standard, which goes by the damage to the boss. A faction
  that breaks the barrier still loses the standard to one that hurts the boss more.
- `Barriers` (`server/world/barriers.cc`) raises, breaks and restores them. A barrier is a `Tower` in the `Field` with
  the tag `Shields`, which gives it health and damage by faction from the code of the towers. It has no swing, and
  stays out of the tower counts.
- The collider is part of the scene (`Built`), as the columns of a lobby are. Clients make the same one from the
  snapshot (`BarriersIn`), since prediction would walk players through it and the server would pull them back. A
  player who is inside as a barrier rises is moved to the edge.
- `Hexagon` (`common/terrain/hexagon.h`) has the shape for the colliders and the picture. `Out` gives the distance
  from the middle along the closest side, which is all that a check against a wall takes. Two sides face along z,
  toward the stairs in the north and the south.
- The reach of a weapon counts from the circle inside the hexagon. The shortest, 1.6 m, still gets from outside of a
  corner to it, and a wider barrier would leave it short there. A walk to a place goes round by the circle
  through the corners (`Round`).
- The barrier takes the clicks and has the nameplate until the boss is free (`Figure::enclosed`).

`ForceFields` (`client/figures/force_fields.cc`) draws it as a wall of hexagonal tiles in the color of the faction, seven
along a side, with those at a corner folded round it. The tiles are one mesh and one draw call of 2,352 triangles, and
`force_field.vert` moves them.

| When | What the tiles do |
|---|---|
| It rises | They unfold from the foot up, over 1.2 s (`kRises`) |
| It stands | A few at a time catch the light as the eye passes, and bands of light go round the wall |
| A blow lands on it | A ring of light spreads from the place next to the attacker over 0.9 s (`kRings`). Four rings can run at once |
| The health falls | A share of the tiles as large as the lost health goes dark |
| It breaks | They burst outward from the foot up and go out within 1.6 s (`kBursts`) |

### Towers

Five towers stand in each base (`towers` in `campus.txtpb`), two in the yard on both sides of the way to the
stairs, and three on the platform (`storey: 1`) around the place where the base's dead come back to defend them. A
tower has 9,000 health and takes damage from other factions' players alone, by a swing or a skill. It heals fully 60 s (`kMends`)
after the last hit. Once the health runs out it falls to the faction that dealt the most damage since it was last
whole, with the standards' tie rule, and stays a stump until the next opening. The client drops stones off it on the
way there ([Buildings](buildings.md#towers-of-campus-martius)). The last tower to fall breaks the base, which adds to
the score and has no other effect. The map and minimap draw towers as squares in their faction's color, and a fallen
one as an outline.

A tower and the stump of one are solid for players over the `girth` of the kind, 1.5 m, by the colliders of the barriers
(`Barriers::Enclose`). Paths don't know them, and a walk to a place or a target goes round by their tangents
(`Round` in `server/world/walking.h`).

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
- `Monster.target` has the player's id for the clients, which draw the ball on the way to them
  ([Buildings](buildings.md#towers-of-campus-martius)).

![A tower of Concordia throws at the players who attack it](screens/tower-throws.webp)

### Code and decisions

The standards' bosses, their barriers and the towers are EnTT entities in the battle land's `Field`, beside the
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
| [76](decisions/0076-the-guardian-of-a-standard-sends-out-small-guardians-for-its-faction.md) | Guardians send out small ones for their faction |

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
| `color` | As 0xRRGGBBAA, the mark by the names of the players |
| `herald` | The NPC kind who swears players in |
| `emblem` | The figure on the flags and on the cloak of the uniform |
| `uniform` | Ids of the items that the players are seen in while they are in Campus Martius, at most one per slot, for the head, the body, the legs, the feet and the back |

```protobuf
--8<-- "data/factions.txtpb"
```

Heralds are ordinary NPC kinds, dressed in the colour of their faction in the NPCs file, and a
faction whose herald stands in no land can't be joined. A faction has a colour and a herald, which
no other faction shares (`common/content/factions.cc`). Across files, the herald is in the NPCs file,
the uniform is made of clothes from the items file and the faction has a base in Campus Martius.

## The campus file

The battlefield is in `data/campus.txtpb`, shown whole here. How the servers for it run is in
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
| `lobby` | The room of each faction's lobby, a `Room` with `sides` walls of `wall_thickness` whose corners are `size` metres from the middle, and `columns` pillars in rows along the walls, `ring` metres from the middle, `column_thickness` across and `column_height` tall, as the walls are. Over the columns are the windows of the `drum_height` and the vault of the `dome_height`, with an opening of the `oculus` |
| `lobby_look` | The colours of the room's `wall`, `floor` and `column`, as `0xRRGGBBAA` |
| `bases` | A `faction` id, and `x`, `z` in metres from the middle of the field, where the players of that faction enter and respawn |
| `points` | Standards, with `id`, `name`, `x`, `z`, the `storey` that the boss stands on, the `warden` boss kind that holds it at the opening, the `guardian` boss kind that holds it for a faction that takes it, and the kind of the `barrier` round either, or 0 |
| `towers` | A `faction`, `x`, `z` and the `kind`, the Tower, whose `fight` has the damage, reach and timing of the throws |
| `brood` | The small guardians, with their `kind`, 0 for none, the `count` of a group, the `most` alive by standard, the seconds between groups (`every_s`) and the seconds that one lasts (`lasts_s`) |
| `tower_look` | The `stone` of the towers, as `0xRRGGBBAA`, or the land's rock for 0 |

```protobuf
--8<-- "data/campus.txtpb"
```

`OpeningAt`, `ClosesAt`, `NextOpening`, `BaseOf` and `PointOf` in `common/content/campus.h` read the
file for the servers, for the herald window, which shows the next opening, and for the clients, which
name the standards. `OpeningAt` gives the opening under way at a time as an `Opening`, with the
second the fight starts (`fights`, 0 without lobbies) and the second it closes (`closes`), taking a
game master's call where it lasts longer than the schedule's opening. `RoomOf` in
`server/world/field.h` turns the `lobby` into the walls and columns that hold players in, and the
client's `Lobby` (`client/scenery/lobby.cc`) draws the same room on a cobbled floor, lifted
above the highest ground inside it.

Campus Martius opens at least once a day, at valid times of day, for a fight of a minute or more,
with the lobbies and the fight lasting a day at most together, and a base per faction at most, all for
a faction. Standards have an id and a name, with ids
unique (`common/content/campus.cc`). Across files, bases and towers are for factions in the factions
file, and all bases, standards and towers stand inside the clearing of the field (`clearing` of
Campus Martius in the [world file](world.md)). A standard has a warden and a guardian that are boss
kinds without adds, since adds are monsters of the world and the bosses of the standards aren't.
A tower is of a kind whose look is a `tower`, and a barrier of one whose look is a `barrier`.
The `brood` is of a kind that isn't a boss, with a `count` from 1 to `most`.

Both files go into the content hash in full ([Content](content.md#client-hash)).
