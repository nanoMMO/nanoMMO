# Monsters

Monsters wander round their homes and fight the players who come near. The first half of this page has
how they live and fight, and the second how they are made, from
[the monsters file](#the-monsters-file) to the bodies and moves of the client.

## Kinds

The skeletons of the Ashlands, the Crypt and Candlemere are on the player rig, and walk, run, stand and
fall as the players do. Their body in `data/monsters.txtpb` has a bone for each human one plus ribs, hips
and a head-sized skull, in an off white that the kind tints. A kind's look names the body, the height, the
item held in the right hand (drawn as a player's sword is) and the skill whose move it swings with.
Skeletons with a weapon swing with [Bone Cleave](#the-blade-of-a-skeleton), timed for the hit of their kind.
The Meadows belong to animals, which have rigs with four legs or more
([Creatures on other rigs](#creatures-on-their-own-rigs)), and to spiders, whose eight legs the client walks
with a custom gait and inverse kinematics ([Spiders](ai/spiders.md)).

![A Skeleton with a sword in the Ashlands](screens/skeleton.webp)

| Kind | Level | Health | Experience | Damage | Swing, hit at | Reach | Sight | Leash | Wander | Aurei |
|---|---|---|---|---|---|---|---|---|---|---|
| Skeleton | 1 | 50 | 50 | 5 | 0.9 s, 0.65 s | 1.2 m | 3 m | 4 m | 3 m | 1–5 |
| Ash Skeleton | 2 | 80 | 90 | 8 | 0.9 s, 0.65 s | 1.2 m | 4 m | 4 m | 3 m | 3–9 |
| Crypt Skeleton | 3 | 120 | 150 | 11 | 0.9 s, 0.65 s | 1.2 m | 5 m | 6 m | 2 m | 6–14 |
| Bone Colossus | 10 | 6000 | 800 | 18 | 1.6 s, 1.0 s | 3 m | 8 m | 20 m | 2 m | 40–90 |
| Spider | 1 | 40 | 40 | 4 | 0.9 s, 0.6 s | 1.6 m | 3 m | 4 m | 4 m | 1–4 |
| Bell Ringer | 7 | 1500 | 900 | 22 | 2.2 s, 1.375 s | 3.2 m | 11 m | 15 m | 2 m | 40–80 |
| Buried King | 9 | 3000 | 2400 | 28 | 2.0 s, 1.25 s | 3.8 m | 13 m | 30 m | 1 m | 120–220 |
| Brood Mother | 10 | 4000 | 600 | 16 | 1.4 s, 0.9 s | 3.5 m | 8 m | 20 m | 2 m | 30–70 |
| Wild Griffin | 5 | 340 | 260 | 19 | 1.4 s, 0.76 s | 2.4 m | 6 m | 12 m | 9 m | 20–45 |

The values come from the `fight` and `gold` of the kinds in `data/monsters.txtpb`. The Brontosaurus doesn't
fight ([Peaceful kinds](#peaceful-kinds)).

## Where they live

The server spawns the fixed `spawns` of the monsters file and the `camps`, which place up to three
monsters apiece (`kCampLayout` in `server/world/monsters.cc`, skipping places that aren't walkable or that are
guarded, such as a crossing).

| Land | Fixed spawns | Camps |
|---|---|---|
| Meadows | the Brood Mother, a Brontosaurus outside the north gate, and 9 Wild Griffins and 6 Grove Stags on the [floating islands](island.md#floating-islands) | 58 of Spiders, 23 of Wildcats, 19 of Grove Stags, 19 of Tusked Boars, 16 of Wild Horses, 14 of Blade Mantises, 12 of Mossback Tortoises, 6 of Woolly Mammoths |
| Ashlands | 3 Ash Skeletons round the middle, the Bone Colossus | 56 of Ash Skeletons, 28 of Skeletons, 16 of Cinder Scorpions, 16 of Ember Salamanders, 14 of Magma Beetles, 14 of Ash Raptors, 12 of Ash Drakes |
| Crypt | 32 Crypt Skeletons, 15 Plague Rats, 9 Grave Spiders, 8 Tomb Centipedes and 7 Bone Hounds in the [rooms](dungeons.md#the-crypt), the Bell Ringer and the Buried King | |
| Candlemere | 8 Living Armors and 6 Sleepless Scholars in the castle | |

Skeletons live in the Ashlands, the Crypt and Candlemere, while the Meadows are left to animals and spiders,
which `KeepsSkeletonsOutOfTheMeadows` in `common/content/content_test.cc` checks. Campus Martius has the
wardens, guardians and towers from the [campus file](factions.md#the-campus-file).

`Camps` places the camps from the land seed between the beach and the rock, at least 30 m from the middle
(`kCampsFromTheMiddle`), by throwing darts. A place in the sea is thrown again, as is one within 19 m
(`kCampSpacing`) of a fixed spawn or a camp already placed, which spreads the camps evenly where uniform
random places bunch up and leave gaps. The same distance from the [places that quests name](quests.md#places-to-visit)
lets a player look around there without a fight. The kinds of a land share these places, dealt out in turn by how
many camps each asks for, which keeps one kind to a camp.

In a land with a town, a place is also thrown again when one of the homes there would be within 30 m of a gate
(`kHomeFromAGate`) or 15 m of the wall (`kHomeFromTheWall`). A hurt Wild Horse has the longest chase of
the creatures in camps, 26 m from home and a reach of 1.8 m, which leaves a player who stands in a
gate out of reach of them all, while their wandering ends 12 m from home or sooner.

The counts in the table are what a kind asks for, and a land holds as many camps as it has room for. The
Meadows place 115 of their 167 on world seed 1 and 117 on seed 2, while the Ashlands place all 156 on both.

### How many come at once

A monster goes for a player in sight who is no further from the monster's home than the leash. The three homes of a camp lie 5 m
around the middle and 8.7 m apart, past the leash of all kinds in camps except the Wild Horse, which doesn't attack
first. A player who walks into a camp gets one or two monsters, and the third when they wander to the home of that one.

That matters for the quests, since their [marks on the map](quests.md#monsters-to-kill) lead into the middle of a camp.
The table has simulated players who walk there in the starting gear, look around for 1.5 s, hold Strike until three of
the kind are dead and drink a Health Potion below 45 health. Each row is one try per camp on world seed 1, and two for
the Spiders. The levels are about those of players who get the quests.

| Kind | Level of the player | Dies with the homes 1.5 m around the middle | Dies at 5 m |
|---|---|---|---|
| Spider | 1 | 29% | 0% |
| Wildcat | 2 | 100% | 12% |
| Grove Stag | 3 | 31% | 5% |
| Tusked Boar | 3 | 92% | 25% |
| Ash Skeleton | 3 | 100% | 26% |
| Magma Beetle | 5 | 100% | 14% |

In [Candlemere](castles.md), Living Armor stands in the armory and the corridors of the east range, and
Sleepless Scholars in the cellar, a study and the top of the great tower. Both have the skeleton's body in
other colors and sizes, and a fixed home with a `storey`.

The homes on the floating islands have `storey: 2`, which is the top of an island. Seven of the nine Wild
Griffins nest on the largest, and the Grove Stags there are the prey they have carried up. A player gets to
them on a [mount that flies](pets-and-mounts.md#flying).

| On an island | |
|---|---|
| A monster at the edge | Stops there, since `Terrain::Step` finds no floor within a step of it |
| A player who jumps off in a fight | Is out of reach (`OutOfReach` in `server/world/monsters.cc`), and the monster goes home and heals |
| A player on the land below | Isn't seen by the monsters above, however near they are on the map |

![Wild Griffins and Grove Stags on the meadow of the largest floating island](screens/wild-griffins.webp)

```protobuf
--8<-- "data/monsters.txtpb:homes"
```

## Wandering

A monster at rest waits 2 to 6 s, walks at the `walk_speed` of the kind, 2.2 m/s as a player when unset,
to a random place within the `wander` of the kind from the spawn, and rests again. Stopped by the sea or a tree, it rests and picks another place. The
random generator of the world takes a seed, which lets the tests pick theirs.

Two fields of `fight` slow this down for a large animal, which would otherwise spin round on the spot.

| Field | Unit | Unset |
|---|---|---|
| `turn` | degrees a second | The monster faces the way it goes at once |
| `rest_ms` | the longest rest, with a third of it as the shortest | 6000 |

With a `turn`, the monster walks an arc with a radius of `walk_speed / turn`, which is 2.9 m for a Brontosaurus at
0.9 m/s and 18° a second. A place inside that circle can't be reached by walking ahead, and therefore the monster is
there once it comes within the radius. Where a tree, the sea or a player holds it up, it turns on the spot before it
walks on (`Wander` in `server/world/monsters.cc`).

## Near and far

A monster thinks on all ticks while it is in the cells some player is sent, theirs and two each way,
which covers 64 m round them and some further (see
[What each player gets](networking.md#what-each-player-gets)). Further out no player is within
sight or leash and no client receives it, which leaves it resting, wandering, cooling down and
waiting to respawn. It then thinks once a second (`World::kFarTicks`, 20 ticks), on a tick the id
picks, which spreads the far monsters over the twenty ticks
([decision 51](decisions/0051-monsters-think-once-a-second-far-from-every-player-and-look-for-players-in-the-cells-round-them.md)).

- `Monster.missed` holds the time since the monster last thought, which it gets in full at the next
  think, keeping the rest, cooldowns and respawn wait on world time.
- Players move before monsters in a tick, which wakes a monster in the tick a player comes near and
  sends it caught up.
- A boss thinks each tick wherever the players are, as the whole land hears it rise.
- A far monster takes a second in one step, in which it can walk up to 2.2 m at once, past a tree
  trunk, and it respawns up to a second after the wait ends. No player is near enough to see it.
- A thinking monster looks for a target among the players in the same cell and the eight round it
  (`Around` in `server/world/cells.h`), since sight is a few metres and a cell 32 m. A player who has
  hurt it is chased from the threat table wherever they are within the chase.
- `World::Step` goes through the players and then the monsters and has them act for the time that has
  passed, which is the [Update Method](https://gameprogrammingpatterns.com/update-method.html) pattern
  of Game Programming Patterns. The method is one of the world (`World::Act`), where the chapter gives
  one to the objects, and a far monster gets a second at once.

## Monsters and water

Monsters walk as deep as a player can stand, and those with `swims` in their `fight` go deeper. A
monster whose attackers all swim out of reach evades. It walks home, heals to full and can't be
hit on the way, as past the leash. On a land of lava, monsters keep to `wading`.

## Attacks

A monster goes for the nearest living player within `sight`, if that player is within the `leash`
of the monster's home. The content checks keep fixed homes further than the leash from the middle
of the island, which keeps monsters that nobody has hurt away from the place where players start and
respawn. A hurt monster goes for
whoever has taken the most health from it (`Monster.threat`), seen or not, while they're within the
chase (`ChaseOf`). That is the leash counted from the edge of the wandering and at least 14 m from
home, or the leash alone for a boss. A kick that knocks it out of sight therefore doesn't make it
forget them, and a horse that has roamed 12 m from home still turns on whoever hits it there. Hurt from
further away, it stops walking and rests. On a tie it keeps the current target. It runs at the `run_speed` of the kind, as fast as a player runs when unset, and the
Wildcat runs at 5.8 m/s, faster than a player. It swings once within `reach`, for the
`damage` less the armour of the target, down to one, and [misses](combat.md) now and then. Monsters after players keep 0.7 of their mean
reach between them, or less in a large pack (`World::Spread`), moved aside by 0.25 m a tick at most,
and one already swinging slides round the target within reach, which rings a player with attackers as far as room allows.
A boss stays in place. A monster whose target runs off or dies wanders
back. Ash and Crypt Skeletons have a skill apiece too (see [Skills](#skills)).

## Peaceful kinds

A kind with `peaceful: true` lives in a land without a part in the fights there. The Brontosaurus is peaceful.

![A Brontosaurus on the meadow outside the north gate, beside a player](screens/brontosaurus.webp)

| Part | What it does with a peaceful monster |
|---|---|
| The server | `World::Pick` refuses it as a target, `World::Land` leaves it out of the areas of skills, and `Spot` gives it a sight of 0 m |
| [Corruption](#corrupted-monsters) | Passes it by |
| The client | Clicks, the next-target key and predicted hits pass it by (`Attackable`, `Strikable`), and the nameplate has the name alone, as the one of an NPC does |
| The [bots](monitoring.md) | Hunt other prey (`Prey` in `tools/bot/outing.cc`) |
| The content checks | Refuse skills, phases, experience and loot on it, and a quest that asks to kill it |

It still has a `girth`, which moves players out of the legs, and a `max_health`, which the protocol sends for each
monster.

```protobuf
--8<-- "data/monsters.txtpb:brontosaurus"
```

## Room round a monster

The room of a monster is 70% of the `reach` of the `fight` (`RoomOf` in `server/world/monsters.cc`), which comes to
2.24 m from the middle of a Woolly Mammoth and covers the trunk.

| Who | Keeps to it |
|---|---|
| Monsters that chase a player | Move apart by up to 0.25 m a tick (`World::Spread`), with the [soft collision](movement.md#soft-collision) of players |
| A monster that strolls | Stops short of a player, rests and picks another way |
| A player who logs in, takes a gate or is teleported | Stands at the nearest free place, on rings 0.5 m apart up to 6 m (`World::Beside`) |

Players on foot aren't held up by monsters, so they can walk through that room to get away. Those who stop inside
the girth of one are [moved out of it](movement.md#soft-collision).

### Girth

The reach of a player ends at the edge of a monster's body, which is `girth` meters from the middle in the
kind's `fight`. A kind as slim as a person leaves it out, and the edge is then the middle. The content check
refuses a girth past the reach of the monster, which couldn't hit back from there. A monster that runs up to a
player stops at 80% of the reach, or at the girth where that is more (`StopsAt`).

| Kind | Girth | Reach |
|---|---|---|
| Warden of Mars, Guardian | 2.6 m | 4.4 m |
| Brood Mother | 2.4 m | 4.4 m |
| Woolly Mammoth | 1.8 m | 3.2 m |
| Brontosaurus | 1.7 m | 3.6 m |
| Tower | 1.5 m | 18 m |
| Cinder Scorpion | 1.1 m | 2.6 m |
| Bone Colossus, Wild Griffin | 1 m | 3 m, 2.4 m |
| Wild Horse, Mossback Tortoise | 0.8 m | 1.8 m |
| Ash Drake | 0.7 m | 1.9 m |
| Grove Stag | 0.6 m | 1.6 m |

`World::TargetGirth` gives it to the run up to a target, the start of a skill and the strides that close in,
`World::Land` to each monster under a blow, and `StruckBy` in `client/figures/blows.cc` to the hits that the
client predicts.

![Three Woolly Mammoths stroll round a player who has logged in where one of them stood](screens/beside-mammoths.webp)

## Skills

The Ash Skeleton and the Crypt Skeleton have one telegraphed skill apiece. The monster stands still and
glows brighter and brighter in the skill's colour for long enough to step away, then the skill lands
on whoever is still within the shape, while a wave of that colour sweeps out over the shape and a
burst of flakes goes up. The Spiders and the other animals of the Meadows
just swing, which lets new players learn that first.

| Monster | Skill | Shape | Shows for | Damage | Cooldown | Starts within |
|---|---|---|---|---|---|---|
| Ash Skeleton | Ground Slam | Circle, 3 m radius | 2 s | 30 | 10 s | 1.5 m |
| Crypt Skeleton | Bone Sweep | Cone, 90°, 4 m | 1.5 s | 35 | 8 s | 2.5 m |

- A monster uses a skill in place of a swing once the skill is ready and the target is within the
  skill's range, taking the first ready and in range in file order, and for a boss the first that the
  phase uses. It stands facing the target while it winds up, then the skill lands on the living
  players inside, less their armour, down to one, and the monster fights on. The cooldown starts with
  the skill and runs down whatever the monster does.
- The shape stays where and how it was aimed at the start (`World::LandSkill`, and `InShape` in
  `common/content/monsters.h`). A push neither stops the skill nor moves the shape, while a throw
  cancels it, as it does a swing.
- A player's swing or skill holds them in place until it ends (Strike for 1.1 s), which means
  letting go of Strike as a monster winds up to step out in time.
- The world tests the shape against server positions as it lands. Keys take half a round trip to
  arrive and the landing takes half a round trip to reach the client, which means a player has to be
  out a round trip before the cast bar fills on their screen
  ([decision 35](decisions/0035-a-monsters-skill-lands-where-it-was-aimed.md)).
- During a skill the world sends the index of the skill among those of the kind and the time to landing in
  ms (`Monster.skill`, `Monster.lands_in`), resent on all ticks as for a moving monster.
- The client counts the skill down between worlds (`client/figures/telegraphs.h`), in the glow of the
  monster and a cast bar under the health, and sweeps the wave over the shape from where the monster
  stood, the way it faced, as the skill lands. A monster that dies first ends both.
- The bots run out of a shape straight away from the monster to a metre past the edge, or sideways
  out of a cone where that is nearer, as it is in a narrow one (`StepOut` in `tools/bot/wander.h`),
  and then think again.

The `skills` of a kind in the monsters file have these fields.

| Field | Read by | Meaning |
|---|---|---|
| `id` | both | Unique among the skills of the kind |
| `name` | client | |
| `shape` | client | `CIRCLE` round the monster, or `CONE` in front of it, `arc` degrees wide |
| `size` | client | How far out the shape goes, in metres |
| `telegraph_ms` | client | How long the monster winds up, glowing, before the skill lands |
| `color` | client | |
| `damage` | server | |
| `cooldown_ms` | server | Counted from the start of the skill |
| `range` | server | How near the target has to be for the skill to start |
| `low` | server | In metres. The skill runs along the ground and misses a player in the air above that ([Jumping over a blow](movement.md#jumping-over-a-blow)). 0 for one that hits in the air too |

## Bosses

A kind with `phases` is a boss. A phase has the `health` it starts at, in percent of the most health
of the boss (the first at 100), the `skills`, as ids among the kind's, which the boss uses in that
phase and in the kind's order, and the `adds`, a count of a `kind` that appears round the boss as the
phase starts. The client marks phase starts on the boss bar, while skills, adds and `respawn_ms` are
the server's.

### The Bone Colossus

The Bone Colossus is the boss of the Ashlands, where it stands at 17, 57, 59 m from the middle on open
ground east of the southern trail, with room round it for a crowd. It is the skeleton at 4.5 m tall, and
the numbers are in the table of the [kinds](#kinds). The leash of 20 m, five times a skeleton's, gives a crowd room to fight and to step out of the skills.

![The Bone Colossus charges at a player in the desert of the Ashlands](screens/world-boss.webp)

It fights in three phases by health, each with a list of skills, which it tries in file order,
Bone Storm first.

| Phase | Health | Skills | It calls up |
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

- A blow that takes the health past a threshold moves it into that phase, and one that crosses two
  goes through both in turn, calling the adds of each (`World::Hurt`).
- It goes for whoever has taken the most health from it within the leash, as all monsters now do.
  A boss that turned to the newest blow in a crowd would face nobody for long
  ([decision 36](decisions/0036-a-boss-fights-who-hurt-it-most-and-shares-its-death.md)).
- Once nobody who hurt it is alive and within the leash, it runs home, invulnerable on the way, and
  resets to full health and the first phase, which keeps players from wearing it down from past the
  leash and leaves a lost fight's boss whole for the next.
- At the start of a phase the adds spawn 3 m round it (`World::kAddsAround`), after the blows of
  that tick have landed, which keeps the blow that called them from hitting them. An add fights
  where the boss does, for whoever it sees there, as far as the boss sees and goes. Adds don't
  respawn, die with the boss, and despawn once the boss is back in the first phase, at home or alive
  again.
- The death of a boss goes to all who took at least 5% of the health (`World::kEnoughHelp`, 300 of 6000),
  whoever landed the last blow, those who died in the fight included. Each gets the 800 experience,
  a personal roll of the loot and a kill for their quests. Players under 5% get none of it. Each
  roll lies in a separate pile for the helper, 2.5 m from the boss toward where they stood.
- The fall is a `CHANNEL_LAND` line from nobody to the whole land, bold in a title's light gold,
  naming the top damage dealer, how many others shared it and when it rises. It lies dead for the
  `respawn_ms`, two minutes, with a line to the land 30 s before it rises (`World::kRisesSoon`) and
  another as it does.
- The bar (`client/ui/boss_bar.h`) shows across the top while it is picked or within 30 m
  (`kBossBarReach`), with health, phase marks and the current phase, which worlds send as
  `Monster.phase`. Beside another target, the row of the boss stands under the target's in one panel, with bars of
  the same width. The mouse box of a monster scales with the height of the kind.
- The bots go for a boss within 60 m (`kJoinTheFight` in `tools/bot/quests.h`, 12 m in a dungeon), as the Colossus is
  of the middle of the Ashlands, before other goals, and back to it after a skill they run out of
  and after dying, which brings the bots of a world to it together.

```protobuf
--8<-- "data/monsters.txtpb:phases"
```

### The Brood Mother

The Meadows have a boss too, the Brood Mother, a spider 3.2 times the Spider's size, about 8 m
across and tinted dark red. It stands at -1, 112, between the south road and the river on open, nearly level ground
(checked on world seeds 1 and 2), 16 m from the edge of the road, which is more than it sees. It fights by the
rules above, with a leash of 20 m and two minutes before it rises again, while a brood of Spiders
comes to help.

| Phase | Health | Skills | It calls up |
|---|---|---|---|
| 1 | 100% to 60% | Venom Spray | |
| 2 | 60% to 30% | and Web Slam | 3 Spiders |
| 3 | 30% down | Venom Spray, Web Slam | 4 Spiders |

| Skill | Shape | Shows for | Damage | Cooldown | Starts within |
|---|---|---|---|---|---|
| Venom Spray | Cone, 60°, 8 m | 1.8 s | 35 | 9 s | 8 m |
| Web Slam | Circle, 5 m radius | 2 s | 40 | 10 s | 3.5 m |

The client draws it on the Spider's legs at the height of the kind (`client/figures/spiders.cc`). The strides and the
height of the steps grow 3.2 times, and the steps slow by the square root of that, which makes them
heavier, while the [bite](ai/spiders.md#the-body) follows the swing of the kind and lands at 0.9 s.

## Corrupted monsters

A monster has a small chance to be corrupted each time it comes up, which `creatures` in
`data/corruption.txtpb` sets. It stays that way until it dies, and the next life is rolled again.

| Field | Value | Meaning |
|---|---|---|
| `chance` | 0.05 | the share of monsters that come up corrupted, from 0 to 1 |
| `health` | 2.5 | times the maximum health of the kind |
| `damage` | 1.6 | times the damage of the blows and the skills |
| `reward` | 2.5 | times the experience and the aurei |

- `World::Corrupt` (`server/world/world_monsters.cc`) rolls it with the random generator of the world. Bosses,
  the monsters that a boss calls up, and the wardens, guardians and towers of Campus Martius are left
  out.
- `Monster.corrupted` goes to a client with the name part of the monster
  ([What each player gets](networking.md#what-each-player-gets)), as one byte of tag and one of
  value. An older client ignores the field and shows the greater health alone.
- The nameplate, the target frame and the tooltip say "Corrupted" before the name
  (`CorruptedNameOf`, `client/i18n/names.h`).
- The client covers part of the body with cells ([Corruption](scenery.md#corruption)).

## The monsters file

The kinds, the places where they live, the bodies they are drawn with and the rigs of the bodies that
aren't shaped as a person are in `data/monsters.txtpb`, whose schema is `common/content/monsters.proto`.

??? note "common/content/monsters.proto"

    ```protobuf
    --8<-- "common/content/monsters.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, translated as `monster <id>` ([Translations](translations.md)) |
| `level`, `max_health`, `experience` | server | The level sent with the name, the health, and the experience the killer gets |
| `fight` | server | Reach, swing and hit times, damage, in metres how far it sees, chases from home (`leash`, and further after whoever hurt it) and wanders, and in m/s how fast it wanders (`walk_speed`) and chases (`run_speed`), as a player walks and runs when unset, whether it `swims` after players in deep water ([Monsters and water](#monsters-and-water)), and in metres how `low` along the ground the blows run, which a jump clears ([Jumping over a blow](movement.md#jumping-over-a-blow)). The `turn` and `rest_ms` of the strolls are under [Wandering](#wandering). `accuracy` and `dodge` are percentage points on the chance of a [miss](combat.md#stats) |
| `loot`, `gold` | server | Items it drops, each with a `chance` and a count from `min` to `max`, and aurei from `min` to `max` |
| `look` | client | The `body` by name, `height`, `tint`, the item it `holds`, the skill it swings with (`swing`), `tower` (drawn in stones, without a body), `barrier` (a [force field](factions.md#barriers) as wide as the `girth` of the fight) or `spider` (walked on eight legs by the client's controller, see [Spiders](ai/spiders.md), or with `bones` as a skeleton on ten), the degrees that the back is bent by (`hunch`, `Hunched` in `client/figures/rig.cc`), and a `material` in place of the one of the body ([What a monster is made of](#what-a-monster-is-made-of)) |
| `skills` | both | Telegraphed blows ([Skills](#skills)) |
| `phases` | both | The stages of a boss ([Bosses](#bosses)) |
| `peaceful` | both | Keeps the kind out of fights ([Peaceful kinds](#peaceful-kinds)) |
| `respawn_ms` | server | How long it lies dead, 10 s when unset |

The file also holds `spawns`, monsters with a fixed home `x` metres east and `z` metres south of the
middle of a land, `camps`, a `count` of a kind in places the land's seed picks, `bodies`, the parts
of a body that a look names, on the players' rig or on the `rig` it names, with the `pieces` that
come off it ([Pieces that come off](#pieces-that-come-off)), and `rigs`, skeletons of other shapes
with their legs, gaits, idle and death, of the message in [the rig file](characters.md).

### An example

The Skeleton is the weakest monster of the Ashlands, at level 1 with 50 health. It holds the Sword
(item 1) and swings with Bone Cleave (skill 42), sees players 3 m away and gives up 4 m from home. It
drops one to three Bones (item 3) six times in ten, and from 1 to 5 aurei.

```protobuf
--8<-- "data/monsters.txtpb:skeleton"
```

## Creatures on other rigs { #creatures-on-their-own-rigs }

The Wildcat is a monster on four legs, made in the content alone. The kind runs faster than a player
and pounces with a skill made for it, and the Meadows ask for 23 camps of it.

```protobuf
--8<-- "data/monsters.txtpb:wildcat"
```

The rig, named `cat`, stands 0.55 m tall, with a spine, a neck, a head, a tail of five
bones and four legs. The legs are a hind pair and a front pair, mirrored left to right, whose front
elbows bend `backward`. The walk lands the left hind, then the left front, the right hind and the
right front a quarter of a cycle apart, as a cat walks, with the tail swaying in the `move`, while
the run lands the hind feet together and then the front feet, which rocks the hips in a gallop. The
idle sways the tail, the cat sits down, washes a paw and stretches among the [idles](characters.md#idles),
and in death it sits down, sinks onto the belly and lays the chin on the ground.

```protobuf
--8<-- "data/monsters.txtpb:cat-rig"
```

The body names the rig, and the parts sit on the rig's joints, a tabby with tawny fur, dark
stripes, a cream chest and paws, green eyes and a pink nose.

```protobuf
--8<-- "data/monsters.txtpb:cat-body"
```

Pounce, the skill that the look names for the swing, gathers the cat down, then springs it forward onto the front
paws, turning the cat's bones by name and taking the feet along `tracks`. In the other move, one of
the `variants`, the cat sits back and swipes with a paw. A player has no Pounce to learn, since no
trainer teaches it.

```protobuf
--8<-- "data/skills.txtpb:pounce"
```

Each land with monsters has different creatures, on rigs made for them. Cinder Scorpions scuttle
over the Ashlands on eight legs, their knees up and out, and strike with the sting over their backs.
Ember Salamanders trot through the Ashlands too, low on legs out to the sides, swinging their bodies
and tails in a wave as they go, with lava glowing through the cracks of their backs. In the Crypt,
Bone Hounds prowl as old bones with a cold light in their skulls, and gallop after a player faster
than the player runs.

![A Cinder Scorpion beside a player, with the sting higher than the head of the player](screens/cinder-scorpion.webp)

The Meadows have Grove Stags whose antlers glow at their tips, Tusked Boars that charge with their
tails up, Mossback Tortoises with a little tree in blossom growing out of their shells, Blade
Mantises that rock from side to side until their scythes come down, and a few Woolly Mammoths as tall
as a house, which leave players be until they strike one. In the Ashlands, Magma Beetles walk on six
legs, three down at a time, Ash Drakes spread their wings and roar, and Ash Raptors run on two legs.
In the Crypt, Grave Spiders walk on eight long legs with a skull on their backs, Tomb Centipedes
ripple along on eighteen legs in waves from their tails to their heads, and Plague Rats scurry with
their sores glowing. A Plague Rat sits down on the haunches as it dies, sinks onto the belly and lays
the chin on the floor, with the feet on `tracks`.

| Kind | Land | Rig | Legs | Swing |
|---|---|---|---|---|
| Wildcat | Meadows | `cat` | 4, a cat's walk and gallop | Pounce |
| Cinder Scorpion | Ashlands | `scorpion` | 8, in a wave from the back legs to the front | Sting |
| Ember Salamander | Ashlands | `salamander` | 4, out to the sides, in a trot | Ember Bite |
| Bone Hound | Crypt | `hound` | 4, a prowl and a gallop with the jaws open | Grave Bite |
| Grove Stag | Meadows | `stag` | 4, on hooves, a walk and a bounding gallop | Antler Charge |
| Tusked Boar | Meadows | `boar` | 4, a trot and a charge | Gore |
| Mossback Tortoise | Meadows | `tortoise` | 4, out to the sides, a plod | Snapping Bite |
| Blade Mantis | Meadows | `mantis` | 4, with their knees up, and two pale scythes | Scythe Strike |
| Wild Horse | Meadows | `horse` | 4, on hooves, a walk and a gallop | Hoof Strike |
| Woolly Mammoth | Meadows | `mammoth` | 4, like pillars, with a trunk of five joints | Tusk Sweep |
| Magma Beetle | Ashlands | `beetle` | 6, three down at a time | Horn Toss |
| Ash Drake | Ashlands | `drake` | 4, under a pair of wings | Flame Snap |
| Ash Raptor | Ashlands | `raptor` | 2, with their heels high | Rending Claw |
| Grave Spider | Crypt | `grave-spider` | 8, four down at a time | Venom Fang |
| Tomb Centipede | Crypt | `centipede` | 18, in waves from the tail to the head | Pincer Bite |
| Plague Rat | Crypt | `rat` | 4, a scurry and a bounding run | Gnaw |
| Wild Griffin | Meadows | `griffin` | 4, the front ones with talons, under folded wings | Talon Strike |
| Brontosaurus | Meadows | `brontosaurus` | 4, like pillars, one at a time, with a neck of five joints and a tail of five | |

![A Blade Mantis with a pale scythe drawn back beside the head](screens/mantis.webp)

```protobuf
--8<-- "data/monsters.txtpb:scorpion-rig"
```

The `griffin` is the body of the Wild Griffin and of a mount, the Griffin. It has an eagle's head, talons and
wings on the hindquarters and tail of a lion. The body, neck and legs share one skin, and rows of feathers
make up the wings and the ruff round the neck ([The figures](characters.md)). The rig has `wings` and a
`flight` ([Flight](characters.md#flight)), which fold the wings along the body on the ground and beat them in the air.

A body with a `blend`, in meters, gets one skin over the parts (`client/figures/skin.cc`), where the
others show each limb and ball. The stag, the boar, the mammoth, the horse, the griffin and the brontosaurus have one,
which `Flesh` makes in four steps.

1. The density at a point is the sum of `exp(-distance / blend)` over the parts. It is 1 on the skin and
   more below it, which joins the parts smoothly. `SolidField` gives the distance to a part along with the slope,
   and one sample therefore has the density and the way out.
2. `ContourOf` (`client/figures/contour.cc`) finds the cells that the surface runs through on a grid of 0.75 of the
   blend. The distance to the skin, `-blend * log(density)`, changes by a meter or less over a meter, and a block of
   4 × 4 × 4 points gets one sample in the middle when that's too far from the surface for the block to touch it.
3. Three Newton steps move the points onto the skin, and meshoptimizer thins the mesh to about 6,000 triangles.
4. A corner follows up to four bones by how near they are, which bends a knee without a crease. The color fades over a
   shorter distance, which keeps the edges of the patches.

A skin is made behind the loading screen of the creature's land (`Renderer::BuildLooks`), or when one is first seen,
on up to eight threads, or on one in the browser. On one core of an M-series Mac, a horse is ready to draw after
22 ms, a griffin after 39 ms and a Brontosaurus of 10 m from head to tail after 118 ms. The first two took 215 and 425 ms while the
grid was sampled in full and the slopes came from six more samples a point.

A new creature needs a rig, a body on it, a kind whose look names the body, and a camp or a spawn
to put it in a land, while a new skill gives it a swing that suits the shape. The client
loads them again as the files are saved with `--watch` ([Content](content.md#changing-the-content)), and
`--view data "Grove Stag"` shows one creature with the motions, swings and skills
([Content](content.md#the-content-viewer)).

## Swings

A kind swings with the skill that the look names in `swing`. The skill's `move` is played at the pace of
the `fight` of the kind, with the key at the `hit_ms` of the skill as the blow lands. `variants` are
other moves with the same length and hit, and the client picks one per swing from the id of the
monster and the number of the swing, half of them mirrored left to right on a rig without a hand for
a weapon.

The feet stay on the ground while the body moves over them (`Rigging::Stepping` in
`client/figures/rigged.cc`), by the inverse kinematics of the [idles](characters.md#idles).

| A leg | Does |
|---|---|
| with a track in the move | Follows the track, such as the front paws of the cat's spring |
| turned by the keys of the move | Follows the turns, off the ground |
| of a body that goes further ahead than a quarter of the length of the legs | Steps after the body as it arrives and back as it leaves, in turn with the leg beside it |
| of a body that stays closer | Stands where it is, with the body rocking over it |

The moves hold their wind-up and their blow, which shows both at 12 poses a second.

### The blade of a skeleton

The skeletons that hold a weapon, from the Skeleton to the Bone Colossus, swing with Bone Cleave, which
has a chop into the ground and a low cut from side to side. The `casts` are moves for their
[skills](#skills), by name, with a key at the `telegraph_ms` of the skill, where it
lands. A track of the joint `Blade` takes the tip of the weapon to a place, and a place with `target`
is at the feet of the player that the monster strikes, plus `at` in meters.

<!-- diagram: blade -->

- The world sends the yaw of a monster and not the target. `Animator` takes the player closest to the
  line ahead of the monster as a swing starts, follows them until the hit, then keeps the place.
- The body and the foot that steps make up 85% of the way between the target and where the move
  strikes without one, up to 0.5 m further and 0.35 m less at the size of the rig. The arm and the
  wrist make up the rest, as a triangle of the shoulder, the wrist and the tip
  (`Rigging::Strike`).
- `aim.y` is the height of the ground under the target above that under the monster.
- The move of a skill goes on after it lands, while the monster blends into the next motion over 0.6 s.

| Move | Reaches, at the hit |
|---|---|
| Bone Cleave | The ground 0.6 m past the target, with the edge through the target, or 0.7 m over it in the cut |
| Colossal Slam, Ground Slam | The ground 0.6 m past the target, with both hands on the hilt |
| Grave Sweep, Bone Sweep, Halberd Sweep | 0.7 m over the ground, 0.6 m past the target, from right to left |
| Bone Storm | The same, at the end of a full turn on the feet |
| Bone Lance | 0.9 m over the ground, in a thrust |

## Pieces that come off

A body names `pieces`, joints of the rig whose parts come off as the monster is hurt and fall to
the ground as rigid bodies, while the monster fights on without them. A piece takes along the parts
on that joint and on the joints that hang from it, as far as the next piece, which lets a forearm come
off before the upper arm it hangs from. The client drops them from the share of health that a
monster has left (`client/figures/limbs.h`), while the servers send and decide what they did before,
with the same damage, reach and blows.

| Field | Holds |
|---|---|
| `pieces.bone` | The joint of the body's rig that the piece comes off at |
| `pieces.health` | A share of the monster's health in percent, from 1 to 99. The piece comes off once the monster is at that share or under |
| `falls_apart` | Whether the pieces a monster still has come off with the blow that kills it |

The skeleton's body starts with the pieces.

```protobuf
--8<-- "data/monsters.txtpb:pieces"
```

| Body | Piece | Comes off at | Falls apart |
|---|---|---|---|
| `skeleton` | `LeftForeArm`, with the hand | 70% | yes |
| | `LeftArm` | 40% | |
| | `Head` | 15% | |
| `hound` | `Tail2`, the outer half of the tail | 65% | yes |
| | `Tail1` | 30% | |
| `scorpion` | `LeftClaw` | 65% | no |
| | `RightClaw` | 30% | |

The kinds drawn with a body share the pieces of that body, which gives the skeleton's to the Ash Skeleton, the
Crypt Skeleton and the Bone Colossus at their heights. A piece
stays clear of what the kind fights with, which is why the skeleton keeps the sword arm, the hound
the jaw and the scorpion the tail.

| When | What the client does |
|---|---|
| A monster's health falls to a piece's share or under | The piece leaves the body where the bone is drawn, with the monster's motion, 1.6 m/s up, a spin of up to 5 rad/s about each axis and 1.8 m/s away from the blow. A piece out to a side of the monster goes outward as well, and one in front of it goes to the side, where a claw falls beside the scorpion |
| The piece has been off for 8 s (`Limbs::kLies`) | It crumbles over a second into a quarter of a burst of flakes in the color of the piece, as a dead body does ([Crumbling away](figures.md#crumbling-away)) |
| The monster dies | A body that `falls_apart` drops the pieces it still has. What is left of the monster crumbles as before, and the pieces crumble with it, in the air or on the ground |
| The monster is back at full health, at home or after a respawn | It has all the pieces again, and those on the ground crumble |
| A monster heals part of the way | It stays without the pieces until it is back at full health |
| A monster comes into sight already hurt | It is drawn without the pieces it has lost, which fell where nobody saw them |
| 96 pieces lie on the ground (`Limbs::kMany`), with the stones of [towers](buildings.md#towers-of-campus-martius) | A new one has the oldest crumble early, which keeps them under the 128 bodies of `Physics::kMost` |

How the pieces are drawn and how they fall is in [Graphics](figures.md#pieces-that-fall-off-monsters).

## What a monster is made of

The `material` of a body is what a hit on it sounds of ([How a fight sounds](sound.md#how-a-fight-sounds)).
A look can have one too, which takes the place of the one of the body, as the Living Armor does on the
skeleton's body.

| Material | Of |
|---|---|
| `FLESH`, when unset | animals, and the spiders that the client simulates |
| `SHELL` | the scorpion, the tortoise, the mantis, the beetle and the centipede |
| `BONE` | the skeletons and the Bone Hound |
| `PLATE` | the Living Armor |
| `STONE` | towers |

## Checks

The servers and the client refuse a file whose monsters break these rules
(`common/content/monsters.cc`), with the kind or skill named in the error.

| Rule | Error |
|---|---|
| A skill has a size, a range above 0 and at most the size, and an arc when it is a cone | `<skill> has no size`, `is a cone without an arc`, `starts from <range> metres, outside the size of <size>` |
| A telegraph shows for at least 500 ms (`kShortestTelegraph`), and the cooldown lasts at least as long | `shows for <ms> ms, too short to step out of`, `cools down in <ms> ms, before it lands` |
| The first phase starts at 100%, and later ones below the one before and above 0 | `starts at <health>% health, not at 100%`, `starts at 0%, when it's dead`, `isn't below phase <i>'s` |
| A phase uses skills of the kind and calls up a positive count of a kind in the file | `uses a skill <id> it doesn't have`, `calls up a kind <id> that isn't in the file`, `calls up no <name>s` |
| Drop chances are above 0 and at most 1, and drop counts and aurei go from less to more | `drops item <id> with a chance of <chance>`, `drops from <min> to <max>` |
| A fixed home leashes the monster short of the middle of the land, where players respawn | `could chase players in the middle of the <land>` |
| A body has a unique name, and a look names a body in the file | `a body has the name "<name>", which is empty or another's`, `has a body "<name>" that isn't in the file` |
| A rig has a unique name and adds up as the players' rig does ([Checks](characters.md#checks)), and a body names a rig in the file | `a rig has the name "<name>", which is empty or another's`, `in the rig "<name>", <what is wrong>`, `the body "<name>" is on a rig "<rig>" that isn't in the file` |
| A back is bent by 0 to 60 degrees | `the <kind> has a back bent by <degrees> degrees, not from 0 to 60` |
| A kind walks and runs at speeds of 0 or more | `the <kind> walks at <speed> m/s and runs at <speed> m/s` |

Across files, a body's parts sit on joints of the rig, and the skill a kind swings with turns bones
that the body's rig has (`the <kind> swings with the <skill>, which turns a bone <bone> the rig doesn't
have`), in the `move`, the `variants` and the `casts`, whose tracks are of the feet, the hands and the
blade of the rig (`the <kind> swings with the <skill>, where <what is wrong>`). A cast is for a skill
of a kind that swings with it (`the <skill> has a move for a <cast>, which no monster that uses it has`)
with a key where the skill lands (`the <kind>'s <cast> lands at <ms> ms, where the move has no key`). A
body's pieces are checked against the rig as well (`CheckPieces`).

| Rule | Error |
|---|---|
| A piece is on a joint of the body's rig, other than the one that carries the rest | `the body "<name>"'s piece "<bone>" is on a joint the rig doesn't have`, `is the joint that carries the rest` |
| A part of the body comes off with the piece, on the same joint or on one that hangs from it short of the next piece | `takes no part of the body with it` |
| A piece comes off before the piece it hangs from, which would take it along | `comes off at <health>%, after "<bone>" has taken it along at <health>%` |
| A piece comes off at 1% to 99% of the health, and a joint has one piece | `comes off at <health>% health, which has to be from 1 to 99`, `the body "<name>" has two pieces on "<bone>"` |
| The parts of a body with pieces are apart, where a `blend` would put one skin over them | `the body "<name>" has one skin over the parts, which no piece comes off` |
| A body that falls apart has pieces | `the body "<name>" falls apart without pieces` |

A kind keeps the same id for good, as monsters go to clients by kind. The ids, names and looks of kinds,
their skills without `damage`, `cooldown_ms` and `range`, the health their phases start at, and the
bodies and rigs go into the content hash, which makes a new look or name a client rebuild while damage, sight and leash
change with a restart of the world servers ([Content](content.md#client-hash)). A body's `pieces` and
`falls_apart` stay out of the hash, since the client drops the pieces by a client-side count and the
servers read them for their checks alone, and so does the `material` of a body or a look. The `idle`
of a rig and the `idles` of rigs and bodies stay out as well, since they change the picture alone
([Idles](characters.md#idles)).
