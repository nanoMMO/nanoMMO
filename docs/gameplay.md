# Gameplay

## Making a character

A character's looks are indices into lists in the content, chosen once at creation and sent by worlds
with its name (see [Content](content.md) and
[decision 44](decisions/0044-looks-are-chosen-once-and-names-show-over-whoever-is-pointed-at-or-picked.md)).

![Choosing a build, skin tone, hairstyle and shirt color for Rowan](screens/new-character.webp)

| Look | List |
|---|---|
| Build | `builds` in `data/rig.txtpb` |
| Skin | `skins` in `data/figures.txtpb` |
| Hair | `hairs` in `data/figures.txtpb` |
| Hair color | `hair_colors` in `data/figures.txtpb` |
| Shirt | The player colours the Linen Shirt is dyed in |

New looks start from one of the `presets` in `data/figures.txtpb`, which the creation screen shows in a
row, and Random mixes them. Characters made before 0.94.0, and the bots, take their looks from their id,
while those made with 0.94.0 take the shirt alone from it.

## Swimming

Players walk into rivers, moats, lakes and the sea, and swim where the bed is deeper than the `floats`
of the land's `liquid` in `data/world.txtpb` ([World](world.md#water-and-lava)). The surface of the water
or lava is at a height of 0 (`Terrain::kSeaLevel`) in all lands.

| Where | Depth in the Meadows | Movement | Fighting |
|---|---|---|---|
| Wading | up to 1.3 m | From the full speed at the shore down to 0.7 of it (`pace`), in proportion to the depth | As on land |
| Swimming | over 1.3 m | 0.7 of the full speed, 1.26 m/s and 2.17 m/s with Shift | Refused |
| Diving | down to the bed | The same, with 1.2 m/s down (`dive`) and 1.4 m/s up (`rise`) | Refused |

V, which dashes on land, dives while it is held, and Space, which jumps on land, rises. Without either, a
diver floats up at 0.4 m/s (`buoyancy`). A touch screen shows two discs for them in place of the skills while
its player swims.
The camera follows a diver under the surface from 0.9 m down
([The view from under the water](figures.md#the-view-from-under-the-water)).

A player has a height over the place where they would stand or float (`Position::height` in
`common/terrain/coordinate.h`). It is 0 on foot and at the surface, and below 0 for a diver.

```
                 on foot             afloat              diving
  surface  0  ---+------------------ soles at -1.3 ----- + ----------
                 |  height 0         height 0            |
  ground   ------+                                       |  height < 0
                  \                                      v  soles
                   \_____________________________________________ bed
```

- `Terrain::Rest` is where the soles are at a height of 0, on the ground or 1.3 m under the surface.
  `Terrain::Clamped` keeps the height between the bed and 0, which lifts a diver who swims ashore.
- The server and the client's prediction move swimmers with one function, `WalkAlong` in
  `server/world/walking.h`, which takes the vertical input in [-1, 1].
- The height isn't saved. A player who logs out in the sea floats there on their return
  (`Terrain::Placed`).
- Attacks, skills, crafting, a cast of the fishing line and emotes are refused while swimming, and those
  under way end. A swimmer could otherwise shoot at monsters that can't come to them, and the skills
  have moves for feet on the ground. The mount is put away, and weapons go on the back.
- The reach of blows, trades and talks counts the difference in height (`World::Reaches`). A diver more
  than 1 m down (`Terrain::kSunk`) is out of reach from the bank and the surface, for monsters, duels and
  wars alike, and lag compensation goes by the height they had.
- A swimmer passes under a bridge while others walk over it. The bridge of Candlemere has piers, which
  are in the way.
- Click-to-move goes round water unless swimming saves two thirds of the way or more
  (`Paths::kSwimCost`), and doesn't cross lava.

#### The current at sea

A land ends 255.5 m from its middle along each axis. In the last 40 m (`current.from`) a current carries
swimmers back, at a speed that grows with the distance to 1.25 times the fastest swim
(`current.strongest`) at the edge. A player swimming out with Shift comes to a stop about 8 m before the
edge, and a player without input drifts back to where the current starts. The speed of the current is a
multiple of the swimmer's own, which keeps a faster player inside too.

#### Lava

The liquid of the Ashlands has a `burn`, which makes it lava. A player burns while their soles are under
its surface, from the first tick, and for 3 s (`lasts`) after they leave it. The rates are shares of
the player's full health a second, which gives all levels the same time.

| | Rate | Dead from full health in |
|---|---|---|
| At the surface or wading | 0.12 | 8 s |
| Diving | 0.24 | 4 s |
| On land, for 3 s | the last rate | |

Movement in lava is half as fast as in water (`pace: 0.35`). The damage shows as an ordinary hurt event
and the burning affliction, and the death names no monster.

#### Monsters and water

Monsters walk as deep as a player can stand, and those with `swims` in their `fight` go deeper. A
monster whose attackers all swim out of its reach evades. It walks home, heals to full and can't be
hit on its way, as past its leash. On a land of lava, monsters keep to `wading`.

## Jumping

Space jumps, 1.15 m high with the key held and lower when it is let go on the way up. A run carries a
player about 2.2 m over the ground in the 0.7 s of a full jump, with some steering in the air. The numbers
come from the land's `jump` in `data/world.txtpb` ([World](world.md#jumps)).

```
  height
  1.15 m          . - .
              .           .         rising  16 m/s2, times let_go once the key is up
           .                .       falling 21.6 m/s2
         .                   .
  0 ----+---------------------+---- 0.38 s up, 0.33 s down
      press                landing
```

- A press up to 0.12 s before a landing counts as the player lands (`early`), and so does one up to 0.1 s
  after a walk off an edge (`late`).
- A jump uses `Position::height`, the number a diver has below 0. `Fly` in `server/world/air.h` is the
  vertical step, and the server and the client's prediction both run it.
- Each solid has a height (`Footprint::top`, `RockTop` for boulders, `Terrain::TreeHeight` for trees). A
  body whose soles are over it passes over the solid, and a lower one is stopped at its side.
- Benches, crates, barrels, sacks, planters, carts, woodpiles, the rims of fountains, wells without a
  roof and boulders carry a player, who walks on the top as on a floor. Who stands with their middle past
  the edge slides off.
- Walls, houses, gates, market stalls, trees and terminals don't carry (`carries`), and are too high for a
  jump. Who falls on one from above slides off its nearest side to the ground at 5 m/s. The height of a
  building (`TallOf`) is the upper bound of the drawn one.
- Melee reaches 2 m above the ground, or above the solid that a player stands on (`Terrain::Within`), which
  ignores jumps. A monster beside a boulder has the reach to a player on it from the boulder's edge
  (`Terrain::Inset`), which leaves no boulder to fight from in safety.
- A landing takes the floor that is under the soles, in a castle too. A fall doesn't hurt.
- Whoever walks past the edge of a [floating island](island.md#floating-islands) falls, at up to 18 m/s
  (`fastest_fall`). Other floors stop a walker at their edge.
- Deep water takes 12 m/s off a fall. What is left of a faster one goes on as a dive, up to 2.6 m deep, and
  the diver floats up from there.
- The dead, those who sit, those in the middle of a skill or a swing and swimmers don't take off. Wading
  players do. A skill or a swing asked for in the air starts with the landing.
- Space held on the way out of deep water doesn't jump on the bank, which takes a fresh press.
- A mount jumps to `jump` times the height, 0.85 for the horse, which carries it about 4 m at a run.
- The height travels as `height_cm` with the position, as a diver's does, and the interpolation draws the
  others in the air along the same curve.

#### Jumping over a blow

A blow of a monster with a `low` in the monsters file runs along the ground, and misses a player who is
in the air with their soles higher than that. The Crypt Skeleton's Bone Sweep, the slams and sweeps of
the bosses, the Ash Skeleton's Ground Slam, the Living Armor's Halberd Sweep and the stomp of the
Woolly Mammoth have a `low` of 0.5 m, which a full jump is over for about 0.5 s. Standing on a crate is no
dodge, and the blows of players land as before.

The server decides by what the player saw. It keeps a low blow as it lands (`World::Strike`) until an input
arrives from a moment at which its player had that moment on the screen (`Input.seen`), then looks at
whether they were in the air (`World::Judge`).

```
  server   blow lands ---- snapshot --+            +-- input --> Judge()
                                      v            |
  client                           shows it --- in the air?
           |<------------- at most 200 ms ------------->|
```

Without such an input within 200 ms (`kMostRewind`) the blow lands, and a later one doesn't take it back.

## Dashing

V dashes 5.1 m further than a walk of the same 0.22 s would go, which is 5.8 m on the run and 5.1 m from a
stand. A double tap of a movement key within 0.22 s does the same. The way is that of the movement keys, or
straight ahead without them. The numbers come from the land's `dash` in `data/world.txtpb`
([World](world.md#dashes)).

```
  m/s
   46 |.
      |   ' .            2 * distance / lasts at the start
      |        ' .
    3 |-----------------'.------------ run
      +-------------------+----------> s
      press              0.22
```

- The speed of the dash falls linearly to 0 while the keys walk the player as usual, which leaves the speed
  of the run, or none, at its end.
- `DashAlong` in `server/world/dash.h` moves by the dash in steps of 0.2 m through `Walk`, with the walls,
  solids, slopes, castle floors and edges of a walk. A dash along a wall slides along it, and one in shallow
  water is as much shorter as the walk there is slower. `Move` calls it on the server and in the client's
  prediction.
- A dash leads off a [floating island](island.md#floating-islands) as a walk does, and into deep water, where
  it ends.
- In the air a dash keeps the height it has and the fall goes on after it. The 3 s of `cooldown`, which start
  with the dash, are longer than a jump and leave one dash per jump. A fall of more than 3 s from a floating
  island has time for a second one.
- The dead, swimmers, riders (`Pace::dash` is 0 on a mount) and those in the cast of a skill don't dash. For
  someone who sits, the press stands them up.
- A dash asked for in a normal swing starts after its last blow and cuts the rest of the swing. One asked for
  in a cast is dropped, and a skill asked for in a dash starts at its end.
- A blow that lands during a dash hits as it does at other times. A dash helps against a wind-up by leaving
  its area before the blow.
- The thin line under the health bar shows the share of the cooldown that has passed, and fades once it is
  full. On a touch screen the disc of the dash fills up in the same way.

## Monsters, health and levels

The skeletons of the Ashlands, the Crypt and Candlemere are on the player rig, and walk, run, stand and
fall as the players do. Their body in `data/monsters.txtpb` has a bone for each human one plus ribs, hips
and a head-sized skull, in an off white that the kind tints. A kind's look names the body, its height, the
item held in the right hand (drawn as a player's sword is) and the skill whose move it swings with.
Skeletons play Strike's move once per swing, timed for the monster's own hit. Until 0.116.7 they were
Quaternius's skeleton, a model with its own clips. The Meadows belong to animals, which have rigs with
four legs or more ([Monsters](monsters.md#creatures-on-their-own-rigs)), and to spiders, whose eight legs
the client walks with a custom gait and inverse kinematics ([Spiders](ai/spiders.md)).

| Kind | Level | Health | Experience | Damage | Swing, hit at | Reach | Sight | Leash | Wander | Gold |
|---|---|---|---|---|---|---|---|---|---|---|
| Skeleton | 1 | 50 | 50 | 5 | 0.9 s, 0.65 s | 1.2 m | 3 m | 4 m | 3 m | 1–5 |
| Ash Skeleton | 2 | 80 | 90 | 8 | 0.9 s, 0.65 s | 1.2 m | 4 m | 4 m | 3 m | 3–9 |
| Crypt Skeleton | 3 | 120 | 150 | 11 | 0.9 s, 0.65 s | 1.2 m | 5 m | 6 m | 2 m | 6–14 |
| Bone Colossus | 10 | 6000 | 800 | 18 | 1.6 s, 1.0 s | 3 m | 8 m | 20 m | 2 m | 40–90 |
| Spider | 1 | 40 | 40 | 4 | 0.9 s, 0.6 s | 1.6 m | 3 m | 4 m | 4 m | 1–4 |
| Brood Mother | 10 | 4000 | 600 | 16 | 1.4 s, 0.9 s | 3.5 m | 8 m | 20 m | 2 m | 30–70 |

The values come from the `fight` and `gold` of the kinds in `data/monsters.txtpb` (see
[Content](content.md)).

#### Spawning and wandering

The server spawns the fixed `spawns` of the monsters file and its `camps`, which place up to three
monsters apiece (`kCampLayout` in `server/world/monsters.cc`, skipping places that aren't walkable).

| Land | Fixed spawns | Camps |
|---|---|---|
| Meadows | the Brood Mother | 58 of Spiders, 23 of Wildcats, 19 of Grove Stags, 19 of Tusked Boars, 16 of Wild Horses, 14 of Blade Mantises, 12 of Mossback Tortoises, 6 of Woolly Mammoths |
| Ashlands | 3 Ash Skeletons round the middle, the Bone Colossus | 56 of Ash Skeletons, 28 of Skeletons, 16 of Cinder Scorpions, 16 of Ember Salamanders, 14 of Magma Beetles, 14 of Ash Raptors, 12 of Ash Drakes |
| Crypt | | 36 of Crypt Skeletons, 16 of Bone Hounds, 16 of Plague Rats, 14 of Grave Spiders, 12 of Tomb Centipedes |
| Candlemere | 8 Living Armors and 6 Sleepless Scholars in the castle | |

`Camps` places them from the land seed between the beach and the rock, at least 30 m from the middle
(`kCampsFromTheMiddle`), by throwing darts. A place in the sea or within 19 m of a camp already placed
(`kCampSpacing`) is thrown again, which spreads the camps evenly where uniform random places bunch up
and leave gaps.

In a land with a town, a place is also thrown again when one of its homes would be within 30 m of a gate
(`kHomeFromAGate`) or 15 m of the wall (`kHomeFromTheWall`). A hurt Wild Horse has the longest chase of
the creatures in camps, 26 m from its home and a reach of 1.8 m, which leaves a player who stands in a
gate out of reach of them all, while their wandering ends 12 m from home or sooner.

The counts in the table are what a kind asks for, and a land holds as many camps as it has room for. The
Meadows place 129 of their 167 on world seed 1 and 127 on seed 2, the Ashlands 156 of 156 and 144, and
the Crypt all 94 on both.

A monster at rest waits 2 to 6 s, walks at its kind's `walk_speed`, 1.8 m/s as a player when unset,
to a random place within the `wander` of its kind from its spawn, and rests again. Stopped by the sea or a tree, it rests and picks another place. The
random generator of the world takes a seed, which lets the tests pick theirs.

#### Near and far

A monster thinks on all ticks while it is in the cells some player is sent, their own and two each way,
which covers 64 m round them and some further (see
[What each player gets](networking.md#what-each-player-gets)). Further out no player is within its
sight or leash and no client receives it, which leaves it resting, wandering, cooling down and
waiting to respawn. It then thinks once a second (`World::kFarTicks`, 20 ticks), on a tick its id
picks, which spreads the far monsters over the twenty ticks
([decision 51](decisions/0051-monsters-think-once-a-second-far-from-every-player-and-look-for-players-in-the-cells-round-them.md)).

- `Monster.missed` holds the time since the monster last thought, which it gets in full at its next
  think, keeping its rest, cooldowns and respawn wait on world time.
- Players move before monsters in a tick, which wakes a monster in the tick a player comes near and
  sends it caught up.
- A boss thinks each tick wherever the players are, as its whole land hears it rise.
- A far monster takes a second in one step, in which it can walk up to 1.8 m at once, past a tree
  trunk, and it respawns up to a second after its wait ends. No player is near enough to see it.
- A thinking monster looks for a target among the players in its cell and the eight round it
  (`Around` in `server/net/interest.h`), since its sight is a few metres and a cell 32 m. A player who has
  hurt it is chased from its threat table wherever they are within its chase.
- `World::Step` goes through the players and then the monsters and has them act for the time that has
  passed, which is the [Update Method](https://gameprogrammingpatterns.com/update-method.html) pattern
  of Game Programming Patterns. The method is one of the world (`World::Act`), where the chapter gives
  one to the objects, and a far monster gets a second at once.

#### Corrupted ground

Patches of corrupted ground come up in the open country, stay a few minutes and go away again. A
player who stands on one loses a share of their health per second, which stops with the next step off
it. The server decides where they are (`Blights`, `server/world/blights.h`), per copy of a land and
with the random generator of its world.

```
  rests_s ----> rises_s ------> stays_s ------> rises_s ----> gone
  no patch      grown 0 to 1    grown 1         grown 1 to 0
```

The `grounds` of `data/corruption.txtpb` hold these numbers per group of lands.

| Field | Meadows, Ashlands, Candlemere | Crypt | Meaning |
|---|---|---|---|
| `most` | 2 | 1 | patches at once in a copy of the land |
| `radius` | 5.5 to 7 m | 4 to 5.5 m | from the middle to the furthest that the edge can be |
| `rests_s` | 60 to 240 s | 90 to 300 s | the wait before the next one, while fewer than `most` are up |
| `rises_s` | 9 s | 9 s | to its full size, and back |
| `stays_s` | 120 to 300 s | 90 to 200 s | at its full size |
| `clear` | town 14 m, roads 3 m, gates 14 m, buildings 6 m, spawns 11 m | roads 2 m, gates 12 m, buildings 4 m, spawns 8 m | the distance that its edge keeps, where `gates` counts for the middle of the land and NPCs as well, and `town` for the crossing |
| `near_roads` | 45 m | | the furthest that its edge is from a road, or 0 for anywhere |
| `hurts`, `hurts_ms` | 0.07, 1000 ms | 0.07, 1000 ms | the share of a player's maximum health that it takes, and how often |
| `fog` | 0.35 | 0 | the chance of fog over a patch, on one patch of a land at a time |

- `Blights::Fits` tries one random place per tick until one fits. It has to be walkable and
  fairly level, to lie at least 0.6 m above the water over its whole width, which keeps patches away
  from swimmers, and to keep the distances above from what stands in the land and from other patches.
- `StrengthAt` (`common/terrain/blight.h`) gives the outline of a patch from its id. A patch creeps in
  from one side, wide and full where it is oldest and narrower with deep bays where it is youngest. The
  server hurts by it and the client draws by it, which makes the ground that hurts the ground that
  shows.
- `World::Sicken` takes the health. The first loss comes `hurts_ms` after the player steps on it,
  which leaves a second for walking across an edge, and a player on the floor of a building is out of
  its reach.
- Paths go round a patch where they can. `Paths::Route` takes circles to shun, in which a step costs
  eight times as much (`kShunned`), as the paths of a land are shared by its copies while the patches
  are not. A player who walks with the keys goes where they like.
- `World.blights` lists the patches of the land once a second, with the place and the radius in
  centimeters and `grown` in percent. A client drops a patch that it hasn't heard of for three seconds.
- The bots step out of a patch before they do anything else (`StepOut`, `tools/bot/wander.h`).

## Fighting

Clicking a monster picks it, which draws a target frame with its name, level and health, and hangs a red
crystal over its head (`Crystal`, `client/ui/looks/crystal.h`). The crystal turns in 3.7 s, floats up and down
by a few pixels, and breaks into its eight facets as the target dies, which fly apart and fall for 0.7 s. It is
the mark of the target alone, and other monsters show their name or health as before. A click on the ground, Escape, its death or a change of land clears the
pick. Each input carries the pick (`Input.target`), which the world keeps as the target of the
player. The nameplate of a monster shows its level and health over its name, while the nameplate of
a player shows the name alone, since the target frame and the party's rows show theirs.

#### Strike

Strike is the attack that all players have. It is a skill of the hotbar, on 1 until its player moves it,
and a click on a monster in reach uses it too. A key or a button held down goes on attacking. It turns the player to the target, and out of reach first
runs them to 0.8 of the reach (`World::kCloseIn`), which keeps a monster that steps back within it.
The run goes straight while the line to the target is clear, and otherwise along the shortest way
over the walkable squares round a tree, a rock or a wall, as a walk to a place does, found again
each half second as the target moves (`World::kChaseAgain`). Movement keys cancel the run. Without a
target it doesn't swing, and the hotbar shows Strike in red, as it does other skills at one foe.
The effect of Strike is `weapon: true`, which takes reach, damage and timing from the weapon in the
main hand, as the items file gives them.

| Sword | |
|---|---|
| Reach | 1.6 m |
| Full swing | 2 s, hitting at 0.9 s as the blade comes across the front |
| Damage | 15, plus 5 per level after the first, plus the damage of worn items |

A skill's `pace` scales the weapon swing. Strike has 0.55, which makes it 1.1 s long, lands it that
much sooner and deals that share of the damage, if the monster is still alive and in reach. The
player stands still until a swing ends.

| Chain of Strike | `pace` | Effect |
|---|---|---|
| Strike | 0.55 | A quick swing |
| Return Cut | 0.55 | The same cut back the other way |
| Overhead Cut | 0.9 | Pushes harder |

A press within 0.6 s of one ending (`next` and `window_ms`) uses the next in the chain, and later, or
after another skill, it uses Strike again. Holding the key cycles the three, which deal as much per
second as the full swing. Strike needs a weapon in the main hand, and putting the weapon away ends a
swing. The client sends that the key is down as `attack` in `Input`, and the server uses the skill the skills file
names as its `attack`, or the next in its chain, as if its key had gone down.

#### Monster attacks

A monster goes for the nearest living player within its `sight`, if that player is within its `leash`
of the monster's home. The content checks keep fixed homes further than the leash from the middle
of the island, which keeps monsters that nobody has hurt away from the place where players start and
respawn. A hurt monster goes for
whoever has taken the most of its health (`Monster.threat`), seen or not, while they're within its
chase (`ChaseOf`). That is the leash counted from the edge of its wandering and at least 14 m from its
home, or the leash alone for a boss. A kick that knocks it out of sight therefore doesn't make it
forget them, and a horse that has roamed 12 m from home still turns on whoever hits it there. Hurt from
further away, it stops walking and rests. On a tie it keeps its current target. It runs at its kind's `run_speed`, as fast as a player runs when unset, and the
Wildcat runs at 3.6 m/s, faster than a player. It swings once within its `reach`, for its
`damage` less the armour of the target, down to one. Monsters after players keep 0.7 of their mean
reach between them (`World::Spread`), moved aside by 0.25 m a tick at most, and one already swinging
slides round its target within reach, which rings a player with attackers as far as room allows.
A boss keeps its place. A monster whose target runs off or dies wanders
back. Ash and Crypt Skeletons have a skill apiece too (see [Monsters' skills](#monsters-skills)).

#### Death, levels and health

A monster at zero health dies, and its killer gets its experience and its drops into their bag (see
[Items](#items)). A boss shares its death (see [The world boss](#the-world-boss)). The dead play their
death animation and lie for 10 s (`World::kRespawnTime`), or a monster for the `respawn_ms` of its
kind, after which a monster returns to its spawn at full health. A player comes back when they ask,
once the wait is over, and the world refuses earlier requests. Respawn puts them in the middle of
their land at full health. Each world sent to a dead player carries the wait left (`respawn`, in ms),
which drives the countdown on the Respawn button of the client, and the bots respawn as soon as they
can.

Levels and health are public. Experience goes to its player alone, as the progress into the level
and the cost of the next, in the message with their id after the world, or with all parts over UDP.
Going up a level fills health to the new maximum.

| Per level (`server/world/levels.cc`) | Formula |
|---|---|
| Experience from level n to n + 1 | 100 n |
| Maximum health | 100 + 20 (level − 1), plus the health of worn items |
| Extra weapon and skill damage | 5 (level − 1) |

Experience and health are saved with the position (see [Saving players](saving.md)). A player who
left dead comes back as a respawn would bring them, in the middle at full health, and one saved
before health was kept joins at full health.

### Monsters' skills

The Ash Skeleton and the Crypt Skeleton have one telegraphed skill apiece. The monster stands still and
glows brighter and brighter in the skill's colour for long enough to step away, then the skill lands
on whoever is still within its shape, while a wave of its colour sweeps out over the shape and a
burst of flakes goes up. The Spiders and the other animals of the Meadows
just swing, which lets new players learn that first. The `skills` of a kind are in the monsters
file (see [Content](content.md)).

| Monster | Skill | Shape | Shows for | Damage | Cooldown | Starts within |
|---|---|---|---|---|---|---|
| Ash Skeleton | Ground Slam | Circle, 3 m radius | 2 s | 30 | 10 s | 1.5 m |
| Crypt Skeleton | Bone Sweep | Cone, 90°, 4 m | 1.5 s | 35 | 8 s | 2.5 m |

- A monster uses a skill in place of a swing once the skill is ready and its target is within the
  skill's range, taking the first ready and in range in file order, and for a boss the first that its
  phase uses. It stands facing the target while it winds up, then the skill lands on the living
  players inside, less their armour, down to one, and the monster fights on. The cooldown starts with
  the skill and runs down whatever the monster does.
- The shape stays where and how it was aimed at the start (`World::LandSkill`, and `InShape` in
  `common/content/monsters.h`). A push neither stops the skill nor moves its shape, while a throw
  cancels it, as it does a swing.
- A player's own swing or skill holds them in place until it ends (Strike for 1.1 s), which means
  letting go of Strike as a monster winds up to step out in time.
- The world tests the shape against server positions as it lands. Keys take half a round trip to
  arrive and the landing takes half a round trip to reach the client, which means a player has to be
  out a round trip before the cast bar fills on their screen
  ([decision 35](decisions/0035-a-monsters-skill-lands-where-it-was-aimed.md)).
- During a skill the world sends its index among the skills of the kind and the time to landing in
  ms (`Monster.skill`, `Monster.lands_in`), resent on all ticks as for a moving monster.
- The client counts the skill down between worlds (`client/figures/telegraphs.h`), in the glow of the
  monster and a cast bar under its health, and sweeps the wave over the shape from where the monster
  stood, the way it faced, as the skill lands. A monster that dies first ends both.
- The bots run out of a shape straight away from the monster to a metre past its edge, or sideways
  out of a cone where that is nearer, as it is in a narrow one (`StepOut` in `tools/bot/wander.h`),
  and then think again.

## The world boss

The Bone Colossus stands in the Ashlands at 17, 57, 59 m from the middle on open ground east of the
southern trail, with room round it for a crowd. It is the skeleton at 4.5 m tall, and its numbers are in the table under [Monsters, health and levels](#monsters-health-and-levels).
Its leash of 20 m, five times a skeleton's, gives a crowd room to fight and to step out of its skills.
A kind with `phases` in the monsters file is a boss (see [Content](content.md)).

![The Bone Colossus draws its sword back for a sweeping attack on a player](screens/world-boss.webp)

It fights in three phases by health, each with a list of skills, which it tries in file order,
Bone Storm first.

| Phase | Its health | Its skills | It calls up |
|---|---|---|---|
| 1 | 100% to 60% | Colossal Slam, Grave Sweep | |
| 2 | 60% to 30% | and Bone Lance | 3 Skeletons |
| 3 | 30% down | and Bone Storm | 3 Ash Skeletons |

| Skill | Shape | Shows for | Damage | Cooldown | Starts within |
|---|---|---|---|---|---|
| Bone Storm | Circle, 9 m radius | 3.5 s | 60 | 18 s | 9 m |
| Colossal Slam | Circle, 5 m radius | 2 s | 40 | 9 s | 3 m |
| Grave Sweep | Cone, 120°, 7 m | 1.8 s | 35 | 7 s | 4 m |
| Bone Lance | Cone, 30°, 14 m | 2.2 s | 50 | 12 s | 14 m |

- A blow that takes its health past a threshold moves it into that phase, and one that crosses two
  goes through both in turn, calling the adds of each (`World::Hurt`).
- It goes for whoever has taken the most of its health within its leash, as all monsters now do.
  A boss that turned to the newest blow in a crowd would face nobody for long
  ([decision 36](decisions/0036-a-boss-fights-who-hurt-it-most-and-shares-its-death.md)).
- Once nobody who hurt it is alive and within its leash, it runs home, invulnerable on the way, and
  resets to full health and its first phase, which keeps players from wearing it down from past its
  leash and leaves a lost fight's boss whole for the next.
- At the start of a phase its adds spawn 3 m round it (`World::kAddsAround`), after the blows of
  that tick have landed, which keeps the blow that called them from hitting them. An add fights
  where its boss does, for whoever it sees there, as far as the boss sees and goes. Adds don't
  respawn, die with the boss, and despawn once the boss is back in its first phase, at home or alive
  again.
- Its death goes to all who took at least 5% of its health (`World::kEnoughHelp`, 300 of 6000),
  whoever landed the last blow, those who died in the fight included. Each gets the 800 experience,
  a personal roll of its loot and a kill for their quests. Players under 5% get none of it. Each
  roll lies in a pile of its helper's, 2.5 m from the boss toward where they stood.
- Its fall is a `CHANNEL_LAND` line from nobody to its whole land, bold in a title's light gold,
  naming the top damage dealer, how many others shared it and when it rises. It lies dead for its
  `respawn_ms`, two minutes, with a line to the land 30 s before it rises (`World::kRisesSoon`) and
  another as it does.
- Its bar (`client/ui/boss_bar.h`) shows across the top while it is picked or within 30 m
  (`kBossBarReach`), with health, phase marks and the current phase, which worlds send as
  `Monster.phase`. Beside another target, its row stands under the target's in one panel, with bars of
  the same width. The mouse box of a monster scales with the height of its kind.
- The bots go for a boss within 60 m (`kJoinTheFight` in `tools/bot/quests.h`), as the Colossus is
  of the middle of the Ashlands, before other goals, and back to it after a skill they run out of
  and after dying, which brings the bots of a world to it together.

### The Brood Mother

The Meadows have a boss too, the Brood Mother, a spider 3.2 times the Spider's size, about 8 m
across and tinted dark red. It stands at -26, 86, 90 m from the middle on open, nearly level ground
(checked on world seed 1), well away from the town's wall and the lake. It fights by the
rules above, with a leash of 20 m and two minutes before it rises again, while its brood of Spiders
comes to its aid.

| Phase | Its health | Its skills | It calls up |
|---|---|---|---|
| 1 | 100% to 60% | Venom Spray | |
| 2 | 60% to 30% | and Web Slam | 3 Spiders |
| 3 | 30% down | Venom Spray, Web Slam | 4 Spiders |

| Skill | Shape | Shows for | Damage | Cooldown | Starts within |
|---|---|---|---|---|---|
| Venom Spray | Cone, 60°, 8 m | 1.8 s | 35 | 9 s | 8 m |
| Web Slam | Circle, 5 m radius | 2 s | 40 | 10 s | 3.5 m |

The client draws it on the Spider's legs at its height (`client/figures/spiders.cc`). Its strides and the
height of its steps grow 3.2 times, and its steps slow by the square root of that, which makes them
heavier, while its strike follows its kind's swing, the front legs stabbing down as the blow lands at
0.9 s.

## Skills

A skill is a move with a cooldown. All players know Strike, the swings it chains into, and
Thrust from the start, and learn the others from a trainer (see [Learning skills](#learning-skills)).
For now, while they're tried out, all twenty-one in `data/skills.txtpb` are from level one.

| Skill | From level | Cooldown | What it does |
|---|---|---|---|
| Strike | 1 | none | 0.55 of the weapon's damage to the target, within its reach |
| Return Cut | 1 | none | The same, back the other way, after Strike |
| Overhead Cut | 1 | none | 0.9 of the weapon's damage, and knocks it 0.8 m back, after Return Cut |
| Thrust | 1 | 8 s | 35 damage to the target, within 2.4 m |
| Kick | 1 | 6 s | 10 damage to the target, within 1.4 m, and knocks it 3 m back |
| Second Wind | 1 | 30 s | Heals 40, up to your most |
| Whirlwind | 1 | 12 s | 25 damage to each monster within 2.5 m |
| Earthsplitter | 1 | 15 s | 40 damage to each monster within 3.5 m, and knocks them 2 m back |
| Frost Nova | 1 | 18 s | 30 damage to each monster within 4 m |
| Searing Arc | 1 | 14 s | 35 damage to each monster within 7 m, in a 100° slice in front of you |
| Stormcaller | 1 | 20 s | 60 damage to the target, within 10 m |
| Phantom Rush | 1 | 14 s | Dashes 7.5 m through the target, and 55 damage a moment later |
| Skyrend | 1 | 18 s | 70 damage over three blows to each monster in a 140° slice, 3 m out. It throws them up, cuts across, and dashes them down |
| Tempest Flurry | 1 | 16 s | 72 damage over nine blows to the target, within 2.4 m, the last throwing it up |
| Cyclone | 1 | 15 s | 60 damage over four blows to each monster within 2.6 m, spinning 5 m forward |
| Severing Moon | 1 | 22 s | 95 damage to each monster in a 160° slice, 4.5 m out, knocking them 2.2 m back |
| Sigma Cut | 1 | 12 s | 40 damage over four blows to each monster in a 120° slice, 2.6 m out, the last knocking them 0.6 m back, while it cuts a gold Σ in the air |
| Omega Cut | 1 | 15 s | 56 damage over four blows to each monster in a 180° slice, 3 m out, the last knocking them 1.2 m back, while it cuts a violet Ω |
| Psi Cut | 1 | 16 s | 70 damage over three blows to the target, within 2.6 m, the last a cut straight down with a 0.6 m step in, while it cuts a cyan Ψ |
| Scorched Earth | 1 | 35 s | 90 damage to each monster within 4.2 m, which throws them 1.8 m up and 2.4 m back and leaves them burning for 5 a second over 4 s |
| Heart of Stone | 1 | 40 s | 100 damage over two blows to each monster within 4 m of the target, which can be 12 m away. The first shuts a shell of stone round the target and holds it in the air, and the second bursts the shell 0.38 s later, throwing them 2.6 m up and 2.6 m out |

Each level after the first adds five to the damage of a skill, as it does to a weapon. There is no
skill tree, and a trainer teaches its skills to players who have reached their level.

#### Hotbar

The hotbar has 20 slots on 1 to 9 and 0 and on the same keys with Shift, whose Shift row shows while it holds a skill or one is being dragged. Learnt skills go to
the Skills tab of the menu (P), which marks one as new, as an announcement says too, and shows the key
of the skill picked. A skill goes onto the bar by a drag from there, by a press of the number it
should have, or by a double click or a tap, which takes the first empty slot. Slots are clicked to use, dragged onto another to swap, and
dragged off the bar to empty them. The client keeps the slots in its settings, with the empty ones,
and a slot kept for a skill the character has not learnt shows empty. Strike starts in the first slot
(the chain swings share it) and moves like the others. A settings file from before that has its slots
in `hotbar`, for 1 to 9 beside a fixed Strike on Space, and the client puts Strike first and moves the
skills on 1 to 9 one key along (`Hotbar::FromNine`), while the Shift row keeps its keys. Without saved slots, or after
the Interface page puts the bar back in order, the bar fills with the learnt skills by level. A
cooldown is a clockwise shade with the seconds left, computed from the milliseconds the server sends
and the cooldown in the skills file.

#### On the server

- The client sends the id of a skill in `Input` once, as its key goes down. The world keeps it until
  the player is free, which starts a skill asked for during another as that one ends.
- A skill starts if the player knows it and its cooldown is over, and is dropped otherwise.
- A single-target skill, Strike and the swings after it too, needs a living foe picked and is
  dropped without one, keeping its cooldown and leaving a walk or a craft going, while the hotbar
  shows it red and the client doesn't send it.
- Out of reach, a skill runs the player up to the monster, round what's in the way, and starts once
  they're there.
- A skill holds the player for its cast time and lands partway through, or at each of its `blows`,
  which share its damage, as Whirlwind does whenever its blade comes round in front. It lands on the
  picked monster if that is still in reach, or for an area skill on all in reach. Its cooldown starts
  as it starts.
- Cooldowns run down whatever the player does, dead or alive, and aren't saved, which brings a
  returning player back with their skills ready.

#### Pushes and throws

A blow knocks its target away from the player by its push, from a quarter of a metre for a swing to
three for Kick, over 0.2 s (`kPushTime`), fast at first and slowing, as far as the sea or trees let
it. A pushed monster stops acting, though a swing it started goes on, and a push during another
starts again from where the monster is.

A blow with a `lift` throws a monster up to that height in metres, and the server flies it under a
gravity of 14 m/s² (`kGravity`), a bit above Earth's, which keeps it from floating. Thrown, a monster
drops its swing and stops acting until it lands. A blow without a lift sends a monster
already in the air up at 2.5 m/s (`kPop`), and a negative lift dashes it down. A monster stays in the
air for 2 s at most (`kMostInAir`), however many players take turns at it, and can't be thrown again
for 2 s after it lands (`kSteady`), which gives it the chance to fight back. Its height goes to the
clients in `Monster.height` while it is in the air.

#### Strides and arcs

The `strides` of a skill carry the player along the way they faced at its start, which aiming at the
monster set. Each stride is a distance reached by a time into the skill, eased from the stride
before as the movement keys are. The server walks the player there tick by tick, which shows the dash to
everyone, and like a walk it slides along the sea or a tree, or stops. An effect with an `arc`, in
degrees, hits the monsters within that slice in front of the player, half to either side, as Searing
Arc does.

#### What clients see

A player using a skill has the motion `MOTION_SKILL`, the skill id, the picked monster
(`Player.target`) and a count of skills started (`Player.casts`), which lets all clients show the
skill, land its fx on the same monster and restart the move for a swing straight after a swing. The
look of a skill in the skills file has its move and its fx, which the client draws (see
[Moves and fx](figures.md#moves-and-fx)). Cooldowns are private and go with the experience, after
the world, as the milliseconds left for each skill that isn't ready, by id.

### Learning skills

A trainer is an NPC whose kind has `teaches` in the content. `Townsfolk::Learn` teaches one of its skills
to a player who has reached the skill's level, stands within four metres (talking reach) and doesn't
know it yet, or returns the reason as a sentence the server can send the player. The world gives all
players the starting skills as they join, whatever was saved, which keeps that list out of the
database.

A click on a trainer opens its skills. The client sends `Input`'s `learn` with the trainer id and the skill id, and a
refusal comes back as a chat line from nobody. The skills a player knows go to them with their
cooldowns, after the world, by id.

## Items

| Inventory | |
|---|---|
| Bag | 36 slots |
| Worn | Main hand, off hand, head, back, body, legs, feet, pet, mount |
| Starting kit (`starting` in the items file) | Sword in hand, Linen Shirt, Cloth Trousers and Plain Shoes worn, 3 Health Potions in the bag |
| Gold | Up to a billion (`Inventory::kMostGold`) |
| Health Potion | Heals 40, one per 10 s |
| Minor Health Potion | Heals 20, one per 5 s, twenty to a slot |
| Greater Health Potion | Heals 100, one per 20 s |
| Strength Potion | Adds 10 damage for 60 s, one per 120 s |

The kit is given once, which means a gate or an emptied bag gives no second one, and players from
before the clothes have none. Items are defined in the items file (see [Content](content.md)).

Worn items add their damage to the blows the player lands, with a weapon or a skill, their health to
the maximum, and their armour off monster blows, down to one. The weapon in the main hand is the
one swung. A second weapon can be worn in the off hand, where it adds half its damage, rounded
down, to the blows as worn items add theirs, which takes a quick Strike with two Swords from 8 to
12 at the first level. A potion with `modifiers` adds them the same way for its `lasts_ms`. The
server sums it all when worn items change and when a potion starts or runs out. Some items roll
modifiers as they're made, such as the damage of an Ash Blade, which stay with that item.

#### Armor

Armor is worn on the head, the body, the legs and the feet. The pieces of a set can be mixed with
those of another.

| Piece | Slot | Armour | Health | Comes from |
|---|---|---|---|---|
| Leather Cap | Head | 1 | | Spiders, Skeletons and others |
| Leather Tunic | Body | 1 | 10 | Spiders, Skeletons and others |
| Leather Boots | Feet | 1 | | Spiders, Skeletons and others, or [crafting](#crafting) |
| Black Leather Coat | Body | 2 | 20 | The Merchant and the website shop, 350 gold |
| Black Leather Trousers | Legs | 1 | 5 | The Merchant and the website shop, 180 gold |
| Black Leather Boots | Feet | 1 | 5 | The Merchant and the website shop, 150 gold |
| Quilted Gambeson, in the color of its player | Body | 1 | 15 | [Crafting](#crafting) |
| Riveted Jerkin | Body | 2 | 10 | Crypt Skeletons, or [crafting](#crafting) |
| Mail Leggings | Legs | 1 | 5 | Crypt Skeletons, or [crafting](#crafting) |
| Steel Breastplate | Body | 3 | 10 | The Living Armor of Candlemere and the Bone Colossus |
| Steel Leg Plates | Legs | 1 | 5 | The Living Armor |
| Steel Boots | Feet | 1 | 5 | The Living Armor |
| Steel Helm | Head | 1 | 5 | The Living Armor and the Bone Colossus |
| Black Hooded Jacket | Body | 1 | 25 | The Merchant and the website shop, 350 gold |
| Black Hood | Head | 1 | 5 | The Merchant and the website shop, 120 gold |
| Black Trousers | Legs | 1 | 5 | The Merchant and the website shop, 180 gold |
| Black Boots | Feet | 1 | 5 | The Merchant and the website shop, 150 gold |

- The coat includes the bracers, the gloves, the belt and the pouch, and leaves the head free for a
  cap. The jerkin includes the mail of the sleeves and the skirt.
- A helm is worn in place of the hair (`covers_hair` in the items file), while a cap is worn over it.
- The hood of the jacket lies on the back, over a cloak, until a Black Hood is worn, which draws it
  up over the head with the hair pressed under it.
- The plates, sleeves and skirts are shells between rings on the joints of the wearer (see
  [Figures](figures.md#figures)), which widen with the build of the player.
- The client joins all pieces a player wears into one mesh, which is drawn at once.

#### Pets

A pet is an item worn in the pet slot, which follows its player and adds nothing to a fight. The
Merchant sells pets for gold, in the Meadows behind the market stall and in the Ashlands, and the
website shop sells them at the same prices.

![Three players cross the square with their pets, a Kitten, a Drakeling and a Bone Pup](screens/pets.webp)

| Pet | Body | Height | Price |
|---|---|---|---|
| Kitten | Wildcat | 0.55 m | 150 gold |
| Bone Pup | Bone Hound | 0.7 m | 250 gold |
| Drakeling | Ash Drake | 0.8 m | 500 gold |

- A click on the Merchant lists what it sells. The client sends `Input`'s `buy` with the NPC id and the
  item id, and `Townsfolk::Buy` checks that the player is in reach, takes the gold and puts one in the bag.
  Too little gold or a full bag greys the Buy button, whose tooltip gives the reason. `Townsfolk::Buy`
  refuses such a purchase with a chat line, and leaves the gold where it was.
- Pets move between players through trades, as other items do, once they're out of the slot.
- The server sends the pet among what its player is `wearing`, and each client moves the pet
  (`Heel`, `client/figures/animator.cc`), which costs a byte a player and puts it in slightly
  different places on two screens.
- A pet keeps 1.1 m behind its player and matches their speed, with 1.5 m/s more for each meter that it
  has fallen behind, up to 8 m/s. It sets off once a player who stands still is 2.1 m away, and is back
  behind them at once from more than 15 m, as after a teleport. Behind a rider it keeps 0.9 m more, clear
  of the mount's hind legs.
- `/pet` ([Emotes](#emotes)) calls the pet to 0.95 m from its player, who turns to it (`TurnToPet`),
  kneels and strokes its head. The pet plays the idle of its rig of the kind `PETTED`
  ([Idles](characters.md#idles)), and up to six small hearts rise over it. The server knows the emote
  alone. The way of the pet and the turn of the player are up to the clients, which show the player at
  the server's yaw again afterwards.
- It trots with diagonal pairs of legs, and gallops from 2.7 m/s. Its rig is made for the slow walk of a
  monster, which would have the legs of a kitten at six times their pace beside a walking player.
  `KeepingUp` (`client/figures/strides.cc`) gives it longer strides in place of faster ones, by the
  [Froude number](https://en.wikipedia.org/wiki/Froude_number#Walking_Froude_number) of its hip height and
  its speed, and its steps run on the clock of the distance that it covers, which keeps the feet planted.
- A pet can't fly or swim. When its player takes off, it crumbles into petals where it stands, and it forms
  again beside them after the landing. It leaves in the same way at the water's edge, once the water at its
  player or at the pet is 25 cm deep, and comes back where it is less than 10 cm (`PetWades`). Putting it on
  and taking it off looks the same, in the times of a mount (`MovePets`, `client/render/renderer.cc`).

![A Drakeling turns to petals on the grass as its owner takes off](screens/pet-petals.webp)

- It walks in a straight line, through trees and walls, and stands on the ground or on the floor its
  player stands on.

#### Cloaks

A cloak is an item worn on the back, which hangs from the shoulders as cloth and adds nothing to a
fight. The Merchant and the website shop sell four.

| Cloak | Length | Width | Stiffness | Lining | Trim | Price |
|---|---|---|---|---|---|---|
| Traveler's Cloak | 0.8 m | 0.55 m | 0.2 | brown | none | 80 gold |
| Banner Cloak, in the color of its player | 1.05 m | 0.7 m | 0.4 | cream | gold | 200 gold |
| Night Cloak | 1.2 m | 0.85 m | 0.8 | blue | silver | 400 gold |
| Black Cloak | 1.15 m | 0.8 m | 0.5 | dark wine | charcoal | 300 gold |

- The cloth is a grid of 9 by 11 points joined by links, moved by each client
  (`client/figures/cloaks.cc`). The top three rows are the mantle, which the body carries from the
  collar over the shoulders. The other points fall, blow with the wind of the weather and the speed of
  the player, and are pushed out of the body, out of the mount under it and off the ground.
- What is drawn is a finer grid of 37 by 23 points through those, 8 mm thick, with folds that deepen
  toward the hem. The inside has the color of the lining, and a band of 3.5 cm along the sides and the
  hem has the color of the trim.
- The cloth is fitted to the build of the player and to the shoulders of what is worn under it, and
  stays behind the back, the arms and the legs in each pose.
- The 14 cloaks nearest to the camera move in each frame, in three steps when they are within 18 m.
  The next 20 move in each second frame and the rest in each third, in one step, and go along with
  their players in between. Past 60 m, or behind the camera, a cloak keeps its shape until it's near
  or in view again.

#### Mounts

A mount is an item worn in the mount slot, and X gets on it and off it. The Chestnut Horse costs 600
gold at the Merchant and in the website shop. It walks at 1.8 m/s, as a player does on foot, and runs at
6.2 m/s, which is twice as fast as a player runs.

- The client sends `Input`'s `ride`, and `World::Ride` answers it. The speeds come from the item, and
  the client's prediction reads them from its own copy of the item, which keeps the two in step.
- Riding is refused in towns, in Campus Martius and while swimming, and entering one of them ends the
  ride. A blow, a swing or a skill ends it too.
- Getting on is refused in a duel, and for 10 seconds after a blow to or from another player
  (`World::kNoMount`), which keeps both sides of a guild war on foot while they fight. A duel that starts
  takes both players off their mounts.
- The mount is among what its player is `wearing` for as long as they ride, and the clients draw the
  body with the player on its back.
- The body leans with the slope under it while the rider stays upright.

![A character gets on a horse that is still forming from petals](screens/mounting.webp)

Getting on takes a little over a second on the clients, while the speed on the server changes at once.

| Step | Time | Constant in `client/render/renderer.cc` |
|---|---|---|
| Petals gather round the rider's feet | 0.35 s | `kGathering` |
| The mount forms from them under the rider | 0.9 s | `kMountForming` |
| The rider rises into the saddle | 0.3 s after the mount starts to form, for 0.4 s | `kGettingOnFrom`, `kGettingOn` |
| On the way off, the rider comes down as the mount crumbles into petals | 0.35 s | `kGettingOff` |

#### Flying

A mount whose item has `wings` flies in the lands with a `ceiling` ([World](world.md#flight)), which are the
Meadows and the Ashlands. The Griffin has them, for 2400 gold at the Merchant and in the website shop. It flies
at 9 m/s, climbs at 4 m/s and sinks at 6 m/s, and on the ground it runs at 5.4 m/s, slower than the horse. Space held through the top of a jump opens the wings, and from there Space climbs,
V sinks and the walking keys fly ahead. Without a key the mount glides to a stop and beats its wings slowly to keep its height.

![A player rides the Griffin over the meadows, below the floating islands](screens/griffin.webp)

```
  height   jump      wings
              . - ' ------ Space climbs ------ - - - .
           .                                          ' V sinks .
  0 ----+----------------------------------------------------------+----
      Space                                                     landing
```

- `Fly` and `Move` in `server/world/air.h` have the wings beside the jump and the fall (`Air::wings`), and the
  client predicts a flight with the same code. The input is the keys alone, and the speeds are the item's.
- A mount with wings doesn't leave the ground in water deeper than 0.5 m (`wades`), and its rider goes ashore
  first. The horse jumps there as before.
- A mount lands where V takes it down to a place to stand on. Without V it stays 1 m above the ground, and it
  keeps that distance to deep water, trees, walls and roofs with V as well (`Soar`).
- The town has a lowest height for flyers (`Terrain::LowestFlight`), 4 m above its highest roof. It rises to
  that from the ground over the 20 m outside the wall, and lifts a rider who comes in lower.
- The climb fades out over the last 14 m below the `ceiling`.
- A rider in the air can drink a potion, but can't attack, use a skill, craft, fish or get off.
- Melee and blows with a `low` don't reach a rider higher than 2 m. A skill of a monster without a `low` does,
  within its range in a straight line (`Shoots`). A monster whose attacker flies out of its reach heals and
  walks home, as it does from a swimmer.
- A blow ends the ride, and the fall that follows doesn't hurt. Getting on takes both feet on the ground, and
  waits for the end of a fight with another player, as with other [mounts](#mounts).
- Other solids that a rider passes over are described under [Jumping](#jumping).

#### The bag

I opens the bag, with what you wear at its left. The Character tab of the menu, on C, has both as
well, for as much of the bag as can be worn. Dragging moves, stacks, swaps, wears or removes an item (Shift
for half a stack), with target slots lit green or red by the server rules (`server/world/inventory.h`, a
library both sides link) run on a copy of the bag. Dropping outside a window destroys after a
question, double-click uses, wears or removes, and right-click opens a menu. A weapon worn by a
double-click or the menu goes in the off hand while the main hand holds one and the off hand is
free. The bag shows a move at once (`client/net/predicted_bag.h`) by applying it to a copy with
those rules, until the server bag comes back at a new revision, or for a second if it doesn't, as
after a refusal.

#### Loot and gold

A dead monster leaves its items and gold on the ground around it, by the `loot` (item, chance, count)
and `gold` of their kind in the monsters file, and the player who earned them picks them up. F takes
all of the player's drops within 2.5 m, and a click takes one, after a walk to it when it lies farther
off.

| Kind | Loot (chance, count) |
|---|---|
| Skeleton | Bone 0.6 (1–3), Health Potion 0.2, Minor Health Potion 0.2, Leather Cap 0.1, Leather Tunic 0.1, Leather Boots 0.1, Spear 0.05 |
| Ash Skeleton | Bone 0.6 (1–3), Health Potion 0.3, Strength Potion 0.1, Ash Blade 0.1, Ash Buckler 0.1, Battle Axe 0.05, Sabre 0.05 |
| Crypt Skeleton | Bone 0.8 (2–4), Health Potion 0.5 (1–2), Greater Health Potion 0.1, Ash Blade 0.25, Ash Buckler 0.25, War Hammer 0.05, Riveted Jerkin 0.05, Mail Leggings 0.05 |
| Bone Colossus | Bone 1 (3–6), Health Potion 0.8 (1–3), Greater Health Potion 0.5 (1–2), Strength Potion 0.3, Ash Blade 0.5, Ash Buckler 0.5, Leather Tunic 0.3, Leather Boots 0.3, Greatsword 0.05, Halberd 0.05, Steel Breastplate 0.05, Steel Helm 0.05 |
| Spider | Bone 0.6 (1–3), Minor Health Potion 0.3, Leather Cap 0.1, Leather Tunic 0.1, Leather Boots 0.1, Spear 0.05 |
| Living Armor | Bone 0.5 (1–3), Greater Health Potion 0.25, Ash Buckler 0.15, Steel Breastplate 0.04, Steel Leg Plates 0.06, Steel Boots 0.06, Steel Helm 0.06 |
| Brood Mother | Bone 1 (2–5), Health Potion 0.8 (1–3), Greater Health Potion 0.5 (1–2), Strength Potion 0.3, Ash Blade 0.4, Ash Buckler 0.4, Leather Cap 0.3, Crystal Staff 0.05, Crystal Sword 0.05, Morning Star 0.1 |

- Bones are what recipes are made from (see [Crafting](#crafting)).
- Items that stack drop as a stack, the others one at a time, each with its own rolls, which makes
  two Ash Blades seldom alike, and a serial unique to it.
- A chat line names the drops at the kill. The world collects those lines as it steps and the server
  sends them after the tick.
- Gold drops with all kills, takes no slot and can be picked up with a full bag. It is `Inventory.gold`
  in the bag message, which makes a change to it a change to the bag, sent to the client and saved with
  it (see [Saving players](saving.md)).

| Rule of a drop | Value | Where |
|---|---|---|
| Whose it is | The player the roll was for, by their id | `Dropped::owner`, `server/world/drops.h` |
| Others may take it | 60 s after the kill | `kOwnersTime`, `common/protocol/drops.h` |
| It is gone | 3 minutes after the kill, or 5 minutes after a player dropped it from their bag | `kLootTime`, `kGroundTime` |
| Drops in a land | 500, where one more removes the oldest | `Drops::kMost` |
| Reach of a click | 4 m, on the same floor | `kTalkReach` |
| In water | It floats at the surface, up from a diver who drops it | `Bags::Drop`, `client/figures/lying_drops.cc` |
| Reach of the key | 3 m on the server, and 2.5 m in the client, which leaves room for a player who still runs | `kGatherReach`, `kPromptReach` |

- The client names a drop (`ItemAction.pick_up`) or asks for all in reach (`pick_up_all`), and
  `Bags::PickUp` and `Bags::PickUpAll` check that the drop still lies there, that the player is
  alive, near and on its floor, that they earned it or its minute is over, and that the bag has room.
- An item without room stays where it lies, and the chat says that the bag is full and what was left
  behind. Of a stack, what fits is taken.
- The drops lie on a sunflower spiral around the monster, 0.55 m apart, at places that a player can
  walk to from it (`Bags::PlaceNear`), which keeps them out of walls and water and on the floor of a
  castle that the monster died on.
- What a player drops from their bag belongs to nobody, and others can take it once the bag without it
  is saved ([Saving players](saving.md#items-on-the-ground)).
- The rest of a kill, its experience, its count for quests and its line for a boss, comes at the kill.
- [Networking](networking.md#drops) describes what clients hear about drops, and
  [Graphics](figures.md#drops-on-the-ground) how they are drawn.

#### On the server

- The client sends an item action in `Input`'s `item` once, and the world applies it with
  `server/world/inventory.h`, or refuses in a chat line from nobody.
- A player has ten item actions at once, then ten a second.
- Each change moves the bag to its next revision, which turns a check for a change into a comparison
  of numbers.
- The bag goes to its owner alone, over TCP, as `World`'s `inventory`, on joining and when its
  revision moves. Others see the item in the main hand once a second, as the weapon.
- An item taken out of the items file stays in bags, movable but not wearable or usable, which keeps
  a mistaken removal from destroying it.

## Quests

Quest givers are NPCs who ask for kills of one monster kind, or for a visit to a few people. Quests
are entries in `data/quests.txtpb`, with a name, the NPC kind of the giver, what they say, the goal,
and the experience, gold and prizes (see [Quests and recipes](quests.md)). A new quest of either sort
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
  than the quest ([Starting quests](quests.md#starting-quests)).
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

## Chat

Enter opens the chat field and sends the line to the whole world, all its lands, under the player's
name. While the field is open the game keys are off.

- A line goes to the server with the input, as `say`. The server sends the lines of a tick to each
  player when the tick ends, in one message holding chat alone.
- Chat goes over TCP, even to a client that gets the world over UDP, as lines have to arrive, while
  a lost world is replaced by the next.
- The server cleans all lines (`common/protocol/chat.h`). Control characters, such as a new line,
  become spaces, which stops a line from faking another player's, and spaces at either end go. An
  empty line, or one over 200 bytes, is dropped. Protobuf refuses a line that isn't UTF-8.
- A player can say five lines at once, then one per two seconds, from a token bucket
  (`server/net/token_bucket.h`). A line over the limit is dropped, and the server sends a warning line
  without a name, shown in yellow.
- Server lines without a name, such as that warning, a refusal or guild news, are sentences the
  client translates into the player's language, with names as players gave them (see
  [Translations](translations.md#the-servers-sentences)). Player lines stay as typed.
- A refusal of what the player asked for, such as a purchase with a full bag, has `refused` (11) set
  on its `Chat`. The chat shows it in red in the All and Server tabs, as well as in the events
  window, where loot and what a full bag left behind stay while that window is open.
- The client keeps the last hundred lines. The server prints the lines and counts them, said,
  whispered, nearby, rolled and refused, in `nanommo_chat_lines_total`, which the dashboard shows per minute.

A line goes to all players in the world, which with a thousand players means a thousand sends per
line. Guild lines go to the guild alone (below), whispers to one player, and nearby lines to the
players around the speaker.

`/help` lists the slash commands, with the game master commands for a game master. The client
answers it and sends no line.

Tabs in the top row of the chat, beside its close button and in place of a title, show all the
lines, the guild's, whispers, or the server's own sentences with the game events (`InTab`). A tab
out of view has the count of lines that came into it since it was shown. A line from another player
with the player's name in it as a word, in any case, lights up in gold, chimes two soft bell notes a
fifth apart (`Mention` in `client/sound/foley.cc`), and marks the tabs it's in with a dot while
they're out of view (`Mentions`). The lines that are there as the chat first draws don't chime.

The chat can be dragged larger from its corner, up to two and a half times its place, and
`settings.txtpb` keeps its size in points (`chat_width` and `chat_height`), so that it starts at
that size on the next run. "Show when chat lines were said" in the menu puts the hour and minute
before each line (`chat_times`), from `at` (9) of `Chat`, which the client stamps on a line as it
arrives.

A click on a player's name in the chat, a right-click, or a long press on a touch screen, opens a
menu on it, which leaves out the player's own name and NPCs. Trade, Ask to duel and Invite to the party
send `/trade`, `/duel` or `/invite` with the name at once, while Whisper and Report fill the field
with `/w Name ` or `/report Name ` for the rest of the line (`ChatWindow::ChoiceFor`). On a whisper
the player sent, the menu is on who it went to.

Up and Down in the field bring back the last 20 lines sent, as a shell does, and Down past the
newest returns what was being typed (`FieldHistory`). Tab finishes the last word, a command or an
emote after a slash at the start, with the game master commands for a game master, and otherwise
the name of a player nearby or in the guild, in either case (`Completed`). A word that one of them
starts with gets a space after it, and with several Tab goes as far as they agree.

### Whispers

`/w Morgan meet at the gate` whispers the line to the player of that name, in whichever land of this
instance they play, whatever the case of the name. The sender reads it in pink as "To Morgan", and Morgan as
"From" and the name of the sender. `/r` and a line answer whoever whispered last, which the client
remembers after the line has gone off the top.

- A whisper goes to the server as `whisper` in the input, a name and a line (`protocol::Whisper`), and
  takes a token from the same bucket as other lines, goes through the mutes and is cleaned as they
  are (`ChatService::Whisper`).
- The server sends the line to that player alone on `CHANNEL_WHISPER` at once, and a copy back to the
  sender with `to` set to the name it went to, which is how the client tells "To" from "From".
- A character of the world who isn't playing on this instance gets the whisper when they next log
  in, within a day. `Players::NameOf` finds the character in MySQL, whatever the case, the line
  waits in a Redis list (`whispers:<world>:<name>`, in lower case, 50 at most) that expires a day
  after the last whisper into it, and the sender reads the line "To" the name and a notice that
  says so. `ChatLog::TakeWaiting` hands the whispers over as the character logs in, once, as pink
  "From" lines. A name nobody in the world has gets the sender a notice in pink, "Nobody of that
  name is playing in" the world "now", and counts as refused.
- The log has the two names of a whisper and leaves its text out, since a whisper is private.
- Offline there's nobody to whisper to, and `/w` gets a notice that says so.

### Earlier lines

The server keeps the last 50 lines said to the world, and to each guild, in Redis lists
(`chat:<world>` and `chat:<world>:guild:<id>`), `LPUSH` with `LTRIM` in one transaction
(`server/storage/chat_log.h`). As a player logs in, `ChatService::SendEarlier` sends them the world's and
their guild's, in the order they were said by `at` (9), with `earlier` (10) set, and the whispers
that waited for them after those. The chat draws the earlier lines faded, under a rule that says
"Earlier", with a plain rule after them, and their names don't chime. All of the world's instances
share the lists, which outlast a restart of the world server. Nearby lines and whispers that were
delivered stay out of them, since those were said to a few.

### Nearby chat

`/s hello` says the line to the players around the speaker, who read it in white under the name of
the speaker, the speaker among them. A plain Enter stays world chat.

- A nearby line goes to the server as `nearby` (46) in the input, takes a token from the same bucket
  as other lines, goes through the mutes and is cleaned as they are (`ChatService::SayNearby`).
- The server sends it at once, over TCP, on `CHANNEL_NEARBY` (4) to the players of the land, or of
  the copy of a land, whose 32 m cells lie within two cells of the cell of the speaker (`Near` in
  `server/net/interest.h`), the test that decides who sees a hit or a kill. It reaches all players
  within 64 m and some up to 96 m away along an axis, serialized once for all of them, as a guild
  line is.
- The log prints it as `(nearby) Adrian: hello`, and it counts as `nearby` in
  `nanommo_chat_lines_total`.
- Offline the player is the one player nearby, and their line comes back to them in white.

### Speech bubbles

A line said nearby also shows in a bubble over the head of the speaker, on a dark strip,
for 4 s and a quarter of a second more per word after the first, fading over its
last second. A player shows their two newest lines at most, the newest pointing down at the head with
the older one over it, and a third line pushes the oldest out. The speaker sees their own bubble too.

- `BubbleRows` (`client/figures/bubbles.h`) wraps a line at its spaces into rows of up to 30 bytes,
  cutting a longer word where a UTF-8 character starts, and ends the third row in "…" when more would
  follow. Rows count bytes, which makes a row of Romanian with diacritics a few letters shorter.
- Bubbles hide past 40 m from the camera and behind it. They keep their full size up to 12 m away and
  shrink past that, to 60% from 20 m.
- The tip sits 3.4 lines of text over the foot of the nameplate, clear of the name and the guild.
  Bubbles are drawn after the nameplates and before the combat text, which keeps the numbers of a fight
  on top. They keep off the frame of the target and off each other, for which older ones go without.
- `Bubbles::Hear` turns the nearby lines that arrived since the newest line it saw into bubbles, finds
  the speaker among the players by name, and skips lines from nobody, such as emote sentences.
- "Show speech bubbles over heads" on the Interface page hides them, saved as `bubbles` (8) under `ui`
  in `settings.txtpb`. The client keeps hearing lines while it's off, which brings back the bubbles
  still within their time once it's on again.

### Emotes

`/wave`, `/bow`, `/cheer`, `/dance`, `/sit` and `/pet` strike a pose, which the players nearby see, and they
read a sentence such as "Adrian waves." in gray in the chat. The Skills tab lists them under its
skills, each with its icon, and they go on the hotbar as skills do, by a drag, a double click or a
tap, to be struck with a number key, a click or a finger anywhere.

| Command | Sentence | Move | Ends |
|---|---|---|---|
| `/wave` | `$0 waves.` | 2 s | With its move |
| `/bow` | `$0 bows.` | 2.1 s | With its move |
| `/cheer` | `$0 cheers!` | 1.8 s, with a jump and both arms up | With its move |
| `/dance` | `$0 dances.` | 1.6 s, played round again (`LOOP`) | When the player moves |
| `/sit` | `$0 sits down.` | Down over a second, then held (`HOLD`) | When the player moves |
| `/pet` | `$0 pets their $1.` | 3.4 s on one knee, with a hand on the pet's head | With its move |

- The emotes are entries in `data/emotes.txtpb`, whose schema is `Emotes` in `skills.proto`. An
  entry has an id, the command without its slash as `name`, the English sentence as `says` with `$0`
  for the name, a `move` with keys over the stance of the human rig as a skill has, and an `ending` of
  `ONCE`, `HOLD` or `LOOP`. `ParseEmotes` refuses a missing or shared name, an empty `says`, and a move
  without keys or going back in time. A new emote needs no code.
- An emote with `needs_pet` takes a worn pet, whose name is `$1` in the sentence. `World::Emote` refuses
  it without one and on a mount.
- The client finds the command among the emotes and sends its id as `emote` (47) in the input, once.
  `World::Emote` refuses a dead player and a player using a skill, stops crafting or fishing, clears a
  walk, and raises `casts`, which starts the same emote again on the clients, as a skill does. Players
  carry it as `emote` (22) while they strike it.
- On the hotbar and on the Skills tab an emote is a skill the client makes from it
  (`Hotbar::emotes`), with the id `EmoteSkill(id)`, the emote's id with bit 30 set (`kEmoteSkill`),
  which keeps it clear of the skills in the file and the designed ones, `/` and its command as its
  name, and the Font Awesome code point of its `icon` (6). Each player knows them, they need no
  target and they have no cooldown. The bar's order in `settings.txtpb` keeps them by those ids,
  and a slot used with one sends `emote` in place of `skill` (`EmoteOf`).
- A walk, a skill or a blow ends an emote, and `ONCE` also ends with its move.
- An emote takes a token from the chat bucket. The server sends its sentence as a line from nobody on
  `CHANNEL_NEARBY`, to the players a nearby line reaches, and prints it as `(nearby) Adrian waves.` A
  muted player can still emote, since the sentences come from the data.
- `scripts/po.py extract` takes the sentences from `says` into the template, and the client
  translates them as it does other server sentences.
- The emotes are part of the content pack and of `ClientHash`. Offline, `World::Emote` runs in the
  client, which puts the sentence into its own chat.

### Item links

Shift and a click on an item in the bag puts its name in brackets at the end of the chat field,
opening the chat with the cursor after it. Readers see the name in their own language, in the colour
of its rarity, and hovering it shows the tooltip of the bag, with the turning item, its stats and
what it rolled. Links work in world, nearby and guild lines and in whispers.

- The line goes to the server with the stack as `link` (49) in the input, and `[]` where the name
  was, which readers fill with the name of the item from its id. A line whose bracketed name was
  taken out of the field before Enter goes out as plain text.
- `ChatService::Linked` looks through the bag and what's worn for a stack of the same item and serial, and
  puts that stack on the line as `item` (7) of `Chat`, with its count cleared, which keeps a client
  from linking rolls it made up. A player who holds none gets "You don't have that item, so nobody
  heard that." and the line counts as refused. The check comes after the bucket and the cleaning,
  which makes a refused line cost a token.
- `RarityOf` (`common/content/items.h`) finds the rarity from the rolls, since the items file has
  none. An item without rolls, or one that rolled the least, is common, in cream. Below half way up its
  range it's uncommon, in green, from half way rare, in blue, and at the top epic, in purple. An item
  the client doesn't know draws in gray.
- A line holds one link. A second click with Shift replaces it and leaves the first name in the
  field as plain text. A linked line is drawn a word at a time, wrapping before a word that would
  cross the edge.
- Offline, a world or nearby line with a link gets the stack unchecked, since the bag belongs to the
  client.
- A speech bubble names the item in brackets where the line has `[]`, as the chat does
  (`LinkedText`).

### Map marks

`/loc`, or a click on where you stand under the map, puts the land and place in brackets at the end
of the field, "[Meadows 12, -40]", as an item link does. Readers see it in sky blue, and a click on
it pins the place on the map and the minimap and opens the map, while the compass points at the pin,
held at its ends while the pin is behind you. The pin goes once the player comes within 4 m of it or
clicks the mark again, and it shows in its own land alone.

- The line goes with `[]` turned into `{}` where the bracketed place was, and `mark` (51) set in
  the input. The server fills `mark` (8) of `Chat`, a `Mark` with the land by its place in the
  world's list and `x` and `z` in metres, from where the player stands (`ChatService::Compose`), which keeps
  a client from marking a place it made up. A line whose bracketed place was taken out of the field
  goes out unmarked.
- World, nearby and guild lines and whispers take marks, and a line can hold an item link and a mark
  together. Offline, the client marks its own player's place.
- The client names the land in its player's language and rounds the place to whole metres
  (`MarkName`). A speech bubble shows the mark in brackets as well (`MarkedText`).

### Dice

`/roll` rolls from 1 to 100, and `/roll 20` from 1 to 20. The client sends the most as `roll` (50)
in the input, and `World::Roll` rolls it with the world's own generator and returns "Arthur rolls 42
(1 to 100).", which `ChatService::Roll` sends to the players nearby in grey, as an emote's line. A client
can't fake a roll, since the number comes from the server.

- The most goes from 2 to a million (`World::kMostRolled`), and another number gets a refusal that
  says so. `/roll 0` sends a one, which the server refuses.
- A roll comes out of the chat's bucket, a muted player can't roll, and the server counts it as
  `rolled` in `nanommo_chat_lines_total`.
- Offline the world rolls as well, and the player alone reads the line.

### Game masters

The game masters of a world are the characters named in `NANOMMO_GAME_MASTERS`, separated by commas
(`NANOMMO_GAME_MASTERS=Arthur,Morgan docker compose up -d server`). Their chat commands include
these.

| Command | Effect |
|---|---|
| `/tp x z` | Teleports them to x metres east and z south, as the map corner shows. `World::Teleport` refuses an unwalkable place, such as lava or a tree, and a dead player, and cancels a walk under way |
| `/summon bob`, `/summon bob to carol` | Brings the player of that name to 1.5 m east of the game master, or of the player named after `to`, both playing on this instance. A player in another land goes there as through a gate (`Copies::Summon`), and lands on the spot of the other player when the place beside them is unwalkable. The server refuses a dead player, and tells the game master alone that it worked |
| `/side bob with carol` | Swears the player of that name to the faction of the player named after `with`, both playing on this instance, whether the first was sworn to another or not (`Townsfolk::Swear`). The first player hears that they joined it, and the server turns the command down when the second is sworn to no faction |
| `/invisible` | Toggles hiding from monsters and players until they leave. A monster fighting them forgets them, as `Spot` skips hidden players, and the server leaves them out of what other players get, though other game masters still see them |
| `/invincible` | Toggles invincibility, which is on as they join. `World::Hit` and `World::Hurt` skip an invincible player, whether a monster or a player struck |
| `/battle`, `/battle 10`, `/battle 5 10` | Opens the Campus Martius of the world with the same Redis call as `scripts/campus.sh`. `/battle` gives its usual 30 minutes of lobbies and 30 of fighting, one number sets the minutes of fighting after the usual lobbies, and two set the minutes of lobbies and then of fighting, up to a day each, which makes `/battle 0 10` ten minutes of fighting without lobbies. Sworn players hear it open within a few seconds |
| `/time noon`, `midnight`, `sunrise`, `sunset`, 0 to 24, `auto` | Pins the time of day over their land, or hands it back to the clock |
| `/weather rain 0.8`, `storm`, `mist`, `ash`, `auto` | Pins a weather kind and strength from 0 to 1 over their land, or hands weather and wind back to the forecast |
| `/wind 12 north` | Sets the wind over their land, up to 30 m/s, towards `north`, `east`, `south`, `west` or degrees from north |
| `/kick bob` | Closes the session of the player of that name on this instance, which saves them as leaving does. Their client shows the lost connection, and they can log in again |
| `/mute bob 30` | Keeps the player of that name on this instance from saying lines to the world, their guild or the players nearby, or whispering, for 1 to 1440 minutes, and each line they try gets the minutes left. The server holds mutes in memory by character, which keeps them through a new login and loses them on a restart or a handover |
| `/ban bob` | Sets `banned` (V19) on the account of the character of that name in this world, whether it plays or not, and kicks the character when it plays on this instance. The login server then turns the account away, with its password or a session from before (see [Accounts](accounts.md)) |
| `/unban bob` | Clears `banned` on that account, which lets it log in again |

The server sends the client of a game master `World`'s `game_master` (34) in all datagrams, with
their invisible and invincible flags, and that client turns the commands into `Input`'s `teleport`,
`summon` (43), `side` (44), `vanish`, `invincible`, `battle` with `lobby` (42), `time`, `weather`,
`kick`, `mute`, `ban` and `unban`. For other players the same text goes out as a chat line, and a
modified client that sends the fields anyway has them dropped silently, as the server checks the
name of the character. What a game master pins over a land stays until a game master releases it or
the server restarts. Offline, the world belongs to the client, and its player is a game master who
starts able to be hurt.

### Reports

All players can report another with `/report`, the name of their character and what they did, such
as `/report bob took my loot`, which the client sends as `Input`'s `report`.

- The server cleans the words as it cleans a chat line and asks for them when they're missing. One
  statement inserts a row into `reports` (V19) with both characters' ids, the words and the time,
  finding the reported character by name in the world, and the reporter hears that it went in, or
  that nobody in the world has that name.
- A player can make three reports at once, then one a minute, from a token bucket like chat's, which
  keeps a player from filling the table.
- The website lists them, newest first, for someone to handle (see [The website](website.md)).

## Guilds

G opens the Party and guild tab of the menu. A guild belongs to one world, like its characters,
and a character is in one guild at most.

| Who | Can |
|---|---|
| Anyone in no guild | Found one, with a name of 3 to 24 letters, one space between words, which nobody else in the world has, whatever its case |
| The leader | Make a member an officer, or an officer a member, remove anyone, disband the guild, after a question, and take it to war with another, with `/war` (see [Guild wars](#guild-wars)) |
| Officers | Ask someone in, by the name of a character playing in the world, whatever its case, and remove members |
| Anyone in a guild | Talk to it, with `/g` and a space before the line, see its roster, and leave it |

- The roster is sent again as a member joins or leaves the guild or the world.
- An invitation waits a minute. A player holds one at a time, and a second guild asking meanwhile is
  told so. Declining frees the player for another.
- When the leader leaves, the highest rank left leads, the earliest to join among them. The last
  member out ends the guild and frees its name. Deleting a character leaves its guild in the same
  transaction.
- While the guild is at war, it keeps all members and can't be disbanded until the war ends (see
  [Guild wars](#guild-wars)).
- The guild name comes with the player name, once a second, and shows under it in angle brackets.
- Guild lines (`[Guild]`, green) go to its members in the world at once, over TCP, under the limit
  and cleaning of chat. Members hear who joined and left.
- A member who logs in reads which of the guild's members on the instance are online, "Arthur,
  Morgan of your guild are online.", or that nobody else is, and the others read "Morgan came
  online." The others read "Morgan went offline." when they leave, but for a handover to the next
  instance, where they go on playing (`GuildService::Announce`). These lines go to the guild's channel,
  green under `[Guild]`, in the Guild tab and the Server tab.
- Each guild action is a MySQL transaction on the storage thread, where logins wait behind it. This
  limits a player to three at once, then one a second.

## Parties

A party holds up to 40 players (`kMaxParty`), who see the name and health of the others in rows at the
left of the screen, and all of them with their levels on the Party and guild tab of the menu (Y).
`/invite` and a name, whatever its case, asks a player on this instance,
who answers from a question, "Join a party?", with Join or Not now. `/leave` takes a player out.

- The leader is the first player of the party, and invites alone. A player in no party can invite
  too, which starts a party led by them once the other joins. The server refuses inviting yourself, a
  player already in a party and a full party, with a line from nobody.
- An invitation lasts a minute (`kPartyInvitation`). A player holds one at a time, and a newer one
  replaces it. Not now, or closing the question, tells the asker that the player said no.
- Joining and leaving are told to the party in the chat. When the leader leaves, the player who
  joined next leads, and a party ends once one player is left.
- A party shares one copy of a dungeon, with the same monsters for all its players (see
  [Worlds and lands](worlds.md#lands)).
- Parties live in the memory of the world server (`server/world/parties.h`) while their players stay
  logged in, which means a handover to the next instance or a march to Campus Martius drops them.
- A row has the player's cloak in its color, the name, with a crown for the leader and faint while
  dead, and a red bar of health, with the level and health in a tooltip. Past five the rows get
  smaller, and the last line counts the ones without a row. A phone shows four cloaks with a bar each.

![A party fights a Plague Rat in the Crypt](screens/crypt.webp)

| Field | Message | What it holds |
|---|---|---|
| `party` (48) | `Input` | A `PartyAction`, either `invite` with a name, `accept`, `decline` or `leave`, sent once |
| `party` (37) | `World` | A `Party`, its members leader first, each a `PartyMember` with id, name, level, health and most health, and `invited_by` while the player is in none and someone asked |

Party actions take from the bucket of duels, three at once and then one a second, since an invitation
puts a question on the screen of another player, as a duel does. After the tick,
`PartyService::SendNews` serializes a party once and sends it over TCP to its players when it changed,
and to a player new to it, on ticks with news and on one tick in four otherwise (`kPartyEvery`), which
sends health five times a second at most. A player who left, was asked or whose invitation ran out
gets a separate `Party`, empty apart from `invited_by`. Offline, a party action gets a notice that
a party takes another player.

`NANOMMO_LIVE_PARTY` names a character whose party the world server keeps for a stream. Players join
it quietly as they log in, the named character at its head once they're in, and game masters stay out
unless they are that character. The kept party lasts while one player is left, and its joins and
leaves stay out of the chat, which keeps a town of viewers from filling it. A 41st player logs in
without a party.

## Trading

Two players in the same land trade items and gold. `/trade` and a name, whatever its case, asks that
player within talking reach, four metres (`Trading::kReach`), who gets a chat line with the
`/trade` that accepts. Once each has asked the other, the trade window and the bag open on both
screens.

- Offers hold whole stacks and gold. Ready accepts both offers, and a change to either clears both
  readies.
- With both ready, within four metres, the trade completes in full or not at all. If a bag lacks
  room, neither changes, both readies clear, and a chat line says why.
- Closing the window cancels, as does either player leaving the land or the game. A player trades
  with one other at a time.

Both players are in the same copy of a land, which lets each world keep its trades
(`server/world/trades.h`). The client sends each action in `Input`'s `trade` once, and the world applies it
on arrival or refuses with a chat line from nobody. An offer names bag slots, and the world copies
each stack as it is then, which the other side sees. After the tick, players whose trade opened,
changed or ended get it on its own, over TCP, as `World`'s `trade`, empty once it's over. A trade
moves things between bags, which puts it under the bag limit, and trades are refused while the world
hands its players to its next instance, where an open trade is lost.

The server checks all trade actions against the bags it holds.

- A slot offered from is locked until the trade ends, and the world refuses to move, use, wear or
  destroy what is there, or to put something there.
- Each change to either offer moves the trade to its next revision, which comes with the trade. A
  ready names its revision, and one for an earlier revision is ignored with a request to look again.
- Before giving, the trade checks each offered slot still holds the same item, with the same rolls
  and at least the offered count. A kill can add to an offered stack, and the extra stays with its
  owner. A failed check gives no items, clears both readies, and says so in the chat.
- After the trade, both players are saved together, with a record of the trade, in one Redis script
  before either is told, and a player who leaves is saved as they go (see [Saving](saving.md)).

## Crafting

K opens the Crafting tab of the menu anywhere. A recipe makes an item from what is in the bag, on the spot,
without a station or a crafter NPC. Recipes belong to four professions, Armorsmithing for
equipment, Weaponsmithing for weapons, Alchemy for potions and Fishing for the rod, in which a
player levels apart, and a player knows all recipes of a profession at or below their level in it.
Fishing also levels from the fish a player catches (see [Fishing](#fishing)).

| Recipe | Profession | Takes | Makes | From level | Experience | In |
|---|---|---|---|---|---|---|
| Carve a Bone Buckler | Armorsmithing | 12 bones | A Bone Buckler, for the off hand, with an armour of 1 | 1 | 50 | 5 s |
| Stud Leather Boots | Armorsmithing | The Plain Shoes and 8 bones | Leather Boots, with an armour of 1 | 2 | 100 | 6 s |
| Quilt a Gambeson | Armorsmithing | The Linen Shirt and 10 bones | A Quilted Gambeson, with an armour of 1 and 15 health | 1 | 50 | 6 s |
| Rivet a Jerkin | Armorsmithing | A Leather Tunic and 20 bones | A Riveted Jerkin, with an armour of 2 and 10 health | 2 | 100 | 10 s |
| Link Mail Leggings | Armorsmithing | The Cloth Trousers and 20 bones | Mail Leggings, with an armour of 1 and 5 health | 2 | 100 | 10 s |
| Temper an Ash Buckler | Armorsmithing | A Bone Buckler and 20 bones | An Ash Buckler, which rolls its armour as a dropped one does | 3 | 150 | 12 s |
| Bind a Bone Sword | Weaponsmithing | The sword and 10 bones | A Bone Sword, with 18 damage and 1.7 m of reach | 1 | 50 | 8 s |
| Temper an Ash Blade | Weaponsmithing | A Bone Sword and 20 bones | An Ash Blade, which rolls its damage as a dropped one does | 2 | 100 | 12 s |
| Forge an Ash Blade | Weaponsmithing | The sword and 40 bones | An Ash Blade, as from tempering | 3 | 150 | 16 s |
| Forge a Greatsword | Weaponsmithing | An Ash Blade and 40 bones | A Greatsword, with 30 damage, 2.6 m of reach and a slower swing, which rolls up to 8 more damage | 3 | 200 | 20 s |
| Carve a Spear | Weaponsmithing | 15 bones | A Spear, with 16 damage and 2.6 m of reach | 1 | 50 | 8 s |
| Forge a Sabre | Weaponsmithing | The sword and 25 bones | A Sabre, with 17 damage, 1.7 m of reach and a quicker 1.7 s swing, which rolls up to 3 more damage | 2 | 100 | 10 s |
| Forge a Battle Axe | Weaponsmithing | A Bone Sword and 20 bones | A Battle Axe, with 22 damage, 1.7 m of reach and a 2.2 s swing, which rolls up to 4 more damage | 2 | 100 | 12 s |
| Carve a Crystal Staff | Weaponsmithing | A Spear and a Pale Eel | A Crystal Staff, with 17 damage and 2 m of reach, which rolls up to 3 more damage | 2 | 100 | 10 s |
| Forge a War Hammer | Weaponsmithing | A Bone Sword and 30 bones | A War Hammer, with 25 damage, 1.6 m of reach and a 2.4 s swing, which rolls up to 5 more damage | 3 | 150 | 14 s |
| Forge a Morning Star | Weaponsmithing | A War Hammer and 20 bones | A Morning Star, with 26 damage, 1.6 m of reach and a 2.2 s swing, which rolls up to 5 more damage | 3 | 200 | 16 s |
| Forge a Crystal Sword | Weaponsmithing | A Sabre and 2 Pale Eels | A Crystal Sword, with 21 damage and 2.2 m of reach, which rolls up to 5 more damage | 3 | 200 | 16 s |
| Forge a Halberd | Weaponsmithing | A Spear, an Ash Blade and 20 bones | A Halberd, with 28 damage, 2.8 m of reach and a 2.6 s swing, which rolls up to 6 more damage | 3 | 200 | 20 s |
| Brew a Minor Health Potion | Alchemy | 3 bones | 2 Minor Health Potions, which heal 20 each | 1 | 50 | 4 s |
| Brew a Strength Potion | Alchemy | A Health Potion and 8 bones | A Strength Potion, which adds 10 damage for 60 s | 2 | 100 | 6 s |
| Brew a Greater Health Potion | Alchemy | 2 Health Potions and 5 bones | A Greater Health Potion, which heals 100 | 3 | 150 | 6 s |
| Brew a Health Potion | Alchemy | 4 Minnows | A Health Potion | 1 | 50 | 5 s |
| Distil an Ember Eel | Alchemy | An Ember Eel and a Health Potion | A Strength Potion | 2 | 100 | 6 s |
| Render a Golden Eel | Alchemy | A Golden Eel and a Health Potion | A Greater Health Potion | 3 | 150 | 8 s |
| Bind a Fishing Rod | Fishing | 8 bones | A Fishing Rod, for the main hand, which casts 12 m | 1 | 25 | 5 s |

The sword, the shirt, the trousers and the shoes are the starting ones, bones drop from Spiders, all
skeletons and others, fifty to a slot, and the Ash Blade and Ash Buckler also drop in the Ashlands and the
Crypt. The Spear, the Sabre, the Battle Axe, the War Hammer, the Halberd, the Crystal Staff, the
Crystal Sword, the Morning Star, the Riveted Jerkin and the Mail Leggings each drop now and then too,
from the monsters the loot table gives them.

- A recipe takes from the bag, a stack at a time from the first slot, and leaves worn items alone,
  which means the sword in hand has to go into the bag first. Items offered in a trade are held by
  the trade and can't be used.
- Stop cancels crafting, as do moving, a walk
  order, a swing or skill, a blow from a monster or player, dying, an opening trade, an accepted duel
  and leaving the land or the game. Inputs are taken at completion,
  which makes cancelling free. A player makes one thing at a time.
- At completion the world checks the bag again for the inputs and for room for the output once they
  are gone, then swaps them as one bag change, saved once, with a chat line. An item that doesn't
  stack gets a serial and rolls as loot does, and the taken items go with their serials. If the bag
  no longer has enough, it stays as it was and the chat says why.

A player starts at level 1 in all four professions. Making a recipe adds its experience to its
profession, 50 times the recipe's level apart from the rod's 25, and a profession levels as a
character does, with level n taking 100 n experience to the next, which two recipes of level n
give.

| Level in a profession | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Experience in it | 0 | 100 | 300 | 600 |

The Crafting tab lists the recipes under their professions, from the lowest level up, with the
player's level in each and a thin bar of their experience towards the next, which shows the numbers
under the mouse. A recipe above that level is greyed, with the level it needs under what it makes,
and the world refuses it with a line naming both, such as "You can make a Strength Potion from level
2 in Alchemy." A new level comes with a line too, such as "You're level 2 in Alchemy now."

The client sends `Input`'s `craft` once, to start a recipe or stop, and the world starts it or
refuses with a chat line from nobody, such as for level, missing inputs or a full bag. A player can
start or stop three times at once, then once a second, and crafting can't start while the world hands
its players to its next instance. The current recipe and its progress come in the player's own part
of each world, as the respawn wait does (see [Networking](networking.md#what-crafting-sends)), and
the experience in the professions comes and is saved with the player's quests (see
[Saving](saving.md)). Each item made is a `craft` analytics event, with the item and count. Recipes
are entries in `data/recipes.txtpb` (see [Content](content.md)), and a new one needs no code.

## Fishing

A player with a Fishing Rod in the bag or in hand fishes by clicking or tapping the water, which
casts a line there, and a click on the water while the line is out reels it in. The rod comes from
the Fishing recipe above, its `rod` part sets how far it casts, and `RodReach` takes the longest
rod a player carries. The line lands with a small splash, a float bobs where it went in while the
player waits in the `wait` pose, and the world says when a fish bites, which dips the float with a
bigger splash.

| | |
|---|---|
| Reach | The rod's `reach`, 12 m for the Fishing Rod |
| Bite | At random from 3 s (`kSoonestBite`) to 15 s (`kLatestBite`) × 10 / (9 + the level in Fishing) after the cast, which is 15 s at level 1 and 7.5 s at level 11, with 3 s as the floor |
| Reeling | Within 3 s (`kReelTime`) of the bite, after which the fish gets away |
| Catch | One item, drawn by weight from the catches of the land's biome at or below the player's level in Fishing |
| Experience | The catch's own, in Fishing |
| Stops it | What stops crafting, from a walk or a swing to a blow, a trade or leaving the land |

The catches are entries of a biome in `data/world.txtpb` (see [World](world.md#biomes)).

| Biome | Catch | Weight | From level | Experience |
|---|---|---|---|---|
| Meadows | Minnow | 60 | 1 | 20 |
| Meadows | Herring | 30 | 2 | 35 |
| Meadows | Golden Eel | 8 | 3 | 100 |
| Ashlands | Ember Eel | 1 | 1 | 40 |
| Crypt | Pale Eel | 1 | 1 | 35 |

Campus Martius has fish to see and none to catch. The Minnows go into Health Potions, the Ember Eel
into a Strength Potion and the Golden Eel into a Greater Health Potion, as the recipes above say.

`Professions::Cast` refuses a cast from a dead player, a swimmer or one using a skill, a second line, a player
without a rod, a place beyond the rod's reach, dry land and a biome without catches, and the chat
line from nobody says which. `Professions::Reel` refuses before the bite, which also ends the try, and
a catch with the bag full, which lets the fish go. A caught item is a `catch` analytics event, with
the item and count.

| Field | Message | What it holds |
|---|---|---|
| `fish` (41) | `Input` | A `FishAction`, either `cast` with the place in the water or `reel` |
| `fishing` (19) | `Player` | Where the line went in, while it is out, which the clients draw the line and float from |

The server takes casts and reels at the rate of crafting, three at once and then one a second. The
poses come from `fishing` in `data/skills.txtpb`, whose `cast`, `wait`, `bite` and `reel` name four
skills of the file that the hotbar leaves out (see [Skills](skills.md)). The rod's look is a `pole`,
of wood with a cork grip (see [Items](items.md)), and the splash is the fx kind `SPLASH` (see
[Graphics](graphics.md)).

## Duels

Two players in the same land duel once both accept, and outside a [guild war](#guild-wars) or
[Campus Martius](#campus-martius) players can't hurt each other otherwise. `/duel` and a name,
whatever its case, asks that player within ten metres (`Duels::kReach`), who answers from a
question, `/duel yes` or `/duel no`, or by asking back. An ask expires after thirty seconds.

- Acceptance plants a flag where the asker stands, with a ring at 25 m (`Duels::kFlagReach`), and
  starts a three-second countdown.
- Each can then pick the other as they would a monster and hit them with a swing or skill, which runs
  them in range first. An area skill hits the opponent too. Nobody else can be picked, which keeps
  third parties out, except an enemy at war. Monsters fight on as before.
- The client draws the opponent slightly in the past, as all other players, and blows are checked
  against where the attacker's screen had them, up to a fifth of a second back
  ([Networking](networking.md#blows-where-the-attacker-saw-them)).
- The blow that would take a duellist to zero leaves them at one and loses them the duel, which means
  nobody dies in a duel. Going more than 25 m from the flag, dying to a monster or typing
  `/duel yield` also loses. Both players get a chat line naming the winner.
- Health comes back after a duel as after other fights, from a potion, a skill or a new level, which
  means the next duel starts from what the last left.
- A player is in one duel at a time, from ask to end. `/duel yield` before the fight cancels it, as
  does either player leaving the land or the game, or the world handing its players to its next
  instance.
- A blow on a player neither pushes nor throws, as their own keys move them, and a duel gives no
  experience or drops.

Both players are in the same copy of a land, which lets each world keep its duels (`server/world/duels.h`).
The client sends each action in `Input`'s `duel` once, and the world applies it on arrival or refuses
with a chat line from nobody. A player has three actions at once, then one a second. After the tick,
players whose duel was asked for, counted down a second, started or ended get it on its own, over
TCP, as `World`'s `duel`, empty once it's over. The picked player comes with each input as `Input`'s
`target_player`, beside the monster `target`, and the world keeps it for an opponent in a started duel
or an enemy at war, in place of a monster, and clears it for others. Why a duel ends at one health,
and the opponent is picked beside the monster, is
[decision 33](decisions/0033-players-fight-each-other-in-duels-that-end-at-one-health.md).

## Guild wars

Two guilds in the same world go to war once both leaders agree, and for 30 minutes
(`Guilds::kWarLength`) their players can hurt each other in all lands without asking. A leader types
`/war` and a guild name, whatever its case, and the members in the world of the other guild get a
guild chat line telling their leader how to accept, and the leader a window with the question
(`GuildWindow::BuildWarQuestion`). An ask lasts a minute, and a guild can ask
another once in that time. The other leader asking back accepts, as in a duel, and both guilds are
told.

![Two guilds at war in the Meadows, with their kills on the board at the top](screens/guild-war.webp)

- A guild is in one war at a time. A war ends when its time is up, with a line to both guilds, and
  neither side can give up.
- Enemy names are red, and a click picks an enemy as it picks a monster or a duel opponent. An area
  skill hits all enemies it reaches, as well as monsters,
  and spares guildmates and other players. Other players can't be hurt, apart from a duel opponent or
  a rival in Campus Martius.
- Blows on an enemy are checked where the attacker's screen drew them, up to a fifth of a second back,
  as in a duel ([Networking](networking.md#blows-where-the-attacker-saw-them)), and neither push nor
  throw.
- War blows kill. A dead enemy respawns in the middle of their land at full health after ten
  seconds. A kill gives no experience or drops and belongs to the player with the killing blow. A
  duellist killed by an enemy loses the duel.
- Each kill is a green `[Guild]` line in both guilds.
- A victim scores for the war once per five minutes at most (`Scoring::kOnceEvery`), whoever kills
  them. Killed again sooner, they die and both guilds hear it, but the score stays, which stops two
  friends on either side from farming kills.
- While the war lasts, members can't leave, nobody can be removed, the leader can't disband the
  guild, and its characters can't be deleted, which keeps a losing side from dodging the war or
  erasing its kills.
- The guild's page shows the enemy, kills both ways and the time left. The score comes from MySQL
  and lags the game by a few seconds, like the roster levels.

The world rules are independent of MySQL. The server tells the worlds the guild of a player as it
changes, and the wars of the world as they change, and `World::Hostile` decides who may hurt whom, a
duel opponent or a player of the guild at war with theirs. A war is a row in `guild_wars`, from V14,
and an ask is a Redis key, `war_ask:<world>:<guild>:<enemy>`, for a minute, as an invitation is. The
acceptance is a transaction that locks both guild rows, the lower id first, before the leader's own.
The server reads the wars of the world again in the tick at five-second intervals, which picks up a war
accepted on the other instance during a handover, or one whose time is up, and lets a war run up to
five seconds past its half hour. Each scoring kill goes to the saver with the tick save, as a
row for the war score ([Saving players](saving.md#guild-wars)). Why wars take two guilds,
last half an hour and kill is
[decision 41](decisions/0041-guilds-at-war-hurt-each-other-anywhere.md), and why a kill counts once,
a victim scores once per five minutes, and nobody leaves a war is
[decision 42](decisions/0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md).

## Factions

Three factions are defined in `data/factions.txtpb`, each with an id, a colour and a herald,
which is an NPC kind (see [Content](content.md)).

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

### Campus Martius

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

#### Score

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

#### Standards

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

#### Towers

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

#### Code and decisions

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
