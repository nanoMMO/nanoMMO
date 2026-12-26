# Monsters

Kinds of monster, where monsters live, the bodies they are drawn with and the rigs of the bodies
that aren't shaped as a person are in `data/monsters.txtpb`, whose schema is
`common/content/monsters.proto`. How monsters wander, chase,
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
| `fight` | server | Reach, swing and hit times, damage, in metres how far it sees, chases from its home (`leash`, and further after whoever hurt it) and wanders, and in m/s how fast it wanders (`walk_speed`) and chases (`run_speed`), as a player walks and runs when unset, whether it `swims` after players in deep water ([Monsters and water](gameplay.md#monsters-and-water)), and in metres how `low` along the ground its blows run, which a jump clears ([Jumping over a blow](gameplay.md#jumping-over-a-blow)) |
| `loot`, `gold` | server | Items it drops, each with a `chance` and a count from `min` to `max`, and gold from `min` to `max` |
| `look` | client | Its `body` by name, `height`, `tint`, the item it `holds`, the skill it swings with (`swing`), `tower` (drawn in stones, without a body) or `spider` (walked on eight legs by the client's controller, see [Spiders](ai/spiders.md), or with `bones` as a skeleton on ten), the degrees that its back is bent by (`hunch`, `Hunched` in `client/figures/rig.cc`), and a `material` in place of the one of its body ([What a monster is made of](#what-a-monster-is-made-of)) |
| `skills` | both | Telegraphed blows, below |
| `phases` | both | The stages of a boss, below |
| `respawn_ms` | server | How long it lies dead, 10 s when unset |

The file also holds `spawns`, monsters with a fixed home `x` metres east and `z` metres south of the
middle of a land, `camps`, a `count` of a kind in places the land's seed picks, `bodies`, the parts
of a body that a look names, on the players' rig or on the `rig` it names, with the `pieces` that
come off it ([Pieces that come off](#pieces-that-come-off)), and `rigs`, skeletons of other shapes
with their own legs, gaits, idle and death, of the message in [the rig file](characters.md).

## An example

The Skeleton is the weakest monster of the Ashlands, at level 1 with 50 health. It holds the Sword
(item 1) and swings with Strike (skill 5), sees players 3 m away and gives up 4 m from its home. It
drops one to three Bones (item 3) six times in ten, and gold from 1 to 5.

```protobuf
--8<-- "data/monsters.txtpb:skeleton"
```

## Creatures on their own rigs

The Wildcat is a monster on four legs, made in the content alone. Its kind runs faster than a player
and pounces with a skill made for it, and the Meadows ask for 23 camps of it.

```protobuf
--8<-- "data/monsters.txtpb:wildcat"
```

Its rig, named `cat`, stands 0.55 m tall, with a spine, a neck, a head, a tail of five
bones and four legs. The legs are a hind pair and a front pair, mirrored left to right, whose front
elbows bend `backward`. The walk lands the left hind, then the left front, the right hind and the
right front a quarter of a cycle apart, as a cat walks, with the tail swaying in its `move`, while
the run lands the hind feet together and then the front feet, which rocks the hips in a gallop. The
idle sways the tail, the cat sits down, washes a paw and stretches among its [idles](characters.md#idles),
and the death rolls it onto its side.

```protobuf
--8<-- "data/monsters.txtpb:cat-rig"
```

The body names the rig, and its parts sit on the rig's joints, a tabby with tawny fur, dark
stripes, a cream chest and paws, green eyes and a pink nose.

```protobuf
--8<-- "data/monsters.txtpb:cat-body"
```

Pounce, the skill its look swings with, gathers the cat down, then springs it forward onto its front
paws, turning the cat's bones by name and taking its feet along `tracks`. In its other move, one of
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

The Meadows have Grove Stags whose antlers glow at their tips, Tusked Boars that charge with their
tails up, Mossback Tortoises with a little tree in blossom growing out of their shells, Blade
Mantises that rock from side to side until their scythes come down, and a few Woolly Mammoths as tall
as a house, which leave players be until they strike one. In the Ashlands, Magma Beetles walk on six
legs, three down at a time, Ash Drakes spread their wings and roar, and Ash Raptors run on two legs.
In the Crypt, Grave Spiders walk on eight long legs with a skull on their backs, Tomb Centipedes
ripple along on eighteen legs in waves from their tails to their heads, and Plague Rats scurry with
their sores glowing.

| Kind | Land | Rig | Legs | Swing |
|---|---|---|---|---|
| Wildcat | Meadows | `cat` | 4, a cat's walk and gallop | Pounce |
| Cinder Scorpion | Ashlands | `scorpion` | 8, in a wave from the back legs to the front | Sting |
| Ember Salamander | Ashlands | `salamander` | 4, out to the sides, in a trot | Ember Bite |
| Bone Hound | Crypt | `hound` | 4, a prowl and a gallop with its jaws open | Grave Bite |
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

![A Blade Mantis with one of its pale scythes drawn back beside its head](screens/mantis.webp)

```protobuf
--8<-- "data/monsters.txtpb:scorpion-rig"
```

The `griffin` is the body of a mount, the Griffin, which has an eagle's head, talons and wings on the hindquarters and
tail of a lion. Its body, neck and legs share one skin, and rows of feathers make up its wings and the ruff round its
neck ([The figures](characters.md)). Its rig has `wings` and a
`flight` ([Flight](characters.md#flight)), which fold the wings along the body on the ground and beat them in the air.

A body with a `blend`, in meters, gets one skin over its parts (`client/figures/skin.cc`), where the
others show each limb and ball. The stag, the boar, the mammoth and the horse have one. The client
adds up how close a point is to all the parts, finds where the sum crosses the surface on a grid,
moves the points onto it and thins the mesh to about 6,000 triangles. A corner follows up to four
bones by how near they are, which bends a knee without a crease. Its color fades over a shorter
distance, which keeps the edges of the patches.

A new creature needs a rig, a body on it, a kind whose look names the body, and a camp or a spawn
to put it in a land, while a new skill gives it a swing that suits its shape. The client
loads them again as the files are saved with `--watch` ([Content](content.md#changing-the-content)), and
`--view data "Grove Stag"` shows one creature with its motions, swings and skills
([Content](content.md#the-content-viewer)).

## Room round a monster

The room of a monster is 70% of the `reach` of its `fight` (`RoomOf` in `server/world/monsters.cc`), which comes to
2.24 m from the middle of a Woolly Mammoth and covers its trunk.

| Who | Keeps to it |
|---|---|
| Monsters that chase the same player | Move apart by up to 0.25 m a tick (`World::Spread`) |
| A monster that strolls | Stops short of a player, rests and picks another way |
| A player who logs in, takes a gate or is teleported | Stands at the nearest free place, on rings 0.5 m apart up to 6 m (`World::Beside`) |

Players on foot aren't held up by monsters, so they can walk through that room to get away.

![Three Woolly Mammoths stroll round a player who has logged in where one of them stood](screens/beside-mammoths.webp)

## Swings

A kind swings with the skill its look names in `swing`. The skill's `move` is played at the pace of
the `fight` of the kind, with the key at the `hit_ms` of the skill as the blow lands. `variants` are
other moves with the same length and hit, and the client picks one per swing from the id of the
monster and the number of the swing, half of them mirrored left to right on a rig without a hand for
a weapon.

The feet stay on the ground while the body moves over them (`Rigging::Stepping` in
`client/figures/rigged.cc`), by the inverse kinematics of the [idles](characters.md#idles).

| A leg | Does |
|---|---|
| with a track in the move | Follows the track, such as the front paws of the cat's spring |
| turned by the keys of the move | Follows its turns, off the ground |
| of a body that goes further ahead than a quarter of the length of its legs | Steps after the body as it arrives and back as it leaves, in turn with the leg beside it |
| of a body that stays closer | Stands where it is, with the body rocking over it |

The moves hold their wind-up and their blow, which shows both at 12 poses a second.

### The blade of a skeleton

The skeletons that hold a weapon, from the Skeleton to the Bone Colossus, swing with Bone Cleave, which
has a chop into the ground and a low cut from side to side. Its `casts` are moves for their
[skills](gameplay.md#monsters-skills), by name, with a key at the `telegraph_ms` of the skill, where it
lands. A track of the joint `Blade` takes the tip of the weapon to a place, and a place with `target`
is at the feet of the player that the monster strikes, plus `at` in meters.

```
  world --> Animator --> Figure.aim --> Characters --> Rigging
            the player    a point on     the frame      body, feet, then the
            ahead of it   the ground     of the rig     arm and the wrist
```

- The world sends the yaw of a monster and not its target. `Animator` takes the player closest to the
  line ahead of the monster as a swing starts, follows them until the hit, then keeps the place.
- The body and the foot that steps make up 85% of the way between the target and where the move
  strikes without one, up to 0.5 m further and 0.35 m less at the size of the rig. The arm and the
  wrist make up the rest, as a triangle of the shoulder, the wrist and the tip
  (`Rigging::Strike`).
- `aim.y` is the height of the ground under the target above that under the monster.
- The move of a skill goes on after it lands, while the monster blends into its next motion over 0.6 s.

| Move | Reaches, at the hit |
|---|---|
| Bone Cleave | The ground 0.6 m past the target, with the edge through the target, or 0.7 m over it in the cut |
| Colossal Slam, Ground Slam | The ground 0.6 m past the target, with both hands on the hilt |
| Grave Sweep, Bone Sweep, Halberd Sweep | 0.7 m over the ground, 0.6 m past the target, from right to left |
| Bone Storm | The same, at the end of a full turn on its feet |
| Bone Lance | 0.9 m over the ground, in a thrust |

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
| `low` | server | In metres. The skill runs along the ground and misses a player in the air above that ([Jumping over a blow](gameplay.md#jumping-over-a-blow)). 0 for one that hits in the air too |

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

## Pieces that come off

A body names its `pieces`, joints of its rig whose parts come off as the monster is hurt and fall to
the ground as rigid bodies, while the monster fights on without them. A piece takes along the parts
on its joint and on the joints that hang from it, as far as the next piece, which lets a forearm come
off before the upper arm it hangs from. The client drops them from the share of its health that a
monster has left (`client/figures/limbs.h`), while the servers send and decide what they did before,
with the same damage, reach and blows.

| Field | Holds |
|---|---|
| `pieces.bone` | The joint of the body's rig that the piece comes off at |
| `pieces.health` | A share of the monster's health in percent, from 1 to 99. The piece comes off once the monster is at that share or under |
| `falls_apart` | Whether the pieces a monster still has come off with the blow that kills it |

The skeleton's body starts with its pieces.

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

The kinds drawn with a body share its pieces, which gives the skeleton's to the Ash Skeleton, the
Crypt Skeleton and the Bone Colossus at their own heights. A piece
stays clear of what the kind fights with, which is why the skeleton keeps its sword arm, the hound
its jaw and the scorpion its tail.

| When | What the client does |
|---|---|
| A monster's health falls to a piece's share or under | The piece leaves the body where its bone is drawn, with the monster's own motion, 1.6 m/s up, a spin of up to 5 rad/s about each axis and 1.8 m/s away from the blow. A piece out to a side of its monster goes outward as well, and one in front of it goes to its own side, where a claw falls beside its scorpion |
| The piece has been off for 8 s (`Limbs::kLies`) | It crumbles over a second into a quarter of a burst of flakes in its own color, as a dead body does ([Crumbling away](figures.md#crumbling-away)) |
| The monster dies | A body that `falls_apart` drops the pieces it still has. What is left of the monster crumbles as before, and its pieces crumble with it, in the air or on the ground |
| The monster is back at full health, at its home or after its respawn | It has all its pieces again, and those on the ground crumble |
| A monster heals part of the way | It stays without its pieces until it is back at full health |
| A monster comes into sight already hurt | It is drawn without the pieces it has lost, which fell where nobody saw them |
| 48 pieces lie on the ground (`Limbs::kMany`) | A new one has the oldest crumble early, which keeps them under the 64 bodies of `Physics::kMost` |

How the pieces are drawn and how they fall is in [Graphics](figures.md#pieces-that-fall-off-monsters).

## What a monster is made of

The `material` of a body is what a hit on it sounds of ([How a fight sounds](sound.md#how-a-fight-sounds)).
A look can have one too, which takes the place of the one of its body, as the Living Armor does on the
skeleton's body.

| Material | Of |
|---|---|
| `FLESH`, when unset | animals, and the spiders that the client simulates |
| `SHELL` | the scorpion, the tortoise, the mantis, the beetle and the centipede |
| `BONE` | the skeletons and the Bone Hound |
| `PLATE` | the Living Armor |
| `STONE` | towers |

## Where they live

Three Ash Skeletons keep fixed homes round the middle of the Ashlands, where the Bone Colossus has its
home too. The Brood Mother has hers in the Meadows, and camps spread the rest over their land. Skeletons
live in the Ashlands, the Crypt and Candlemere, while the Meadows are left to animals and spiders, which
`KeepsSkeletonsOutOfTheMeadows` in `common/content/content_test.cc` checks. The camps of all kinds in a land share one
spread of places from its seed (`Camps` in `server/world/monsters.cc`), dealt out to the kinds in
turn by how many camps each asks for, which keeps one kind to a camp. Camps are 19 m apart or more (`kCampSpacing`), their homes keep 30 m
from the gates of a town and 15 m from its wall (`kHomeFromAGate`, `kHomeFromTheWall`), and a land
with a larger `count` than fits holds as many as it has room for. Campus Martius has its wardens, guardians and
towers from the [campus file](factions.md#campus-martius).

In [Candlemere](castles.md), Living Armor stands in the armory and the corridors of the east range, and
Sleepless Scholars in the cellar, a study and the top of the great tower. Both have the skeleton's body in
other colors and sizes, and a fixed home with a `storey`.

```protobuf
--8<-- "data/monsters.txtpb:homes"
```

## Corrupted monsters

A monster has a small chance to be corrupted each time it comes up, which `creatures` in
`data/corruption.txtpb` sets. It stays that way until it dies, and its next life is rolled again.

| Field | Value | Meaning |
|---|---|---|
| `chance` | 0.05 | the share of monsters that come up corrupted, from 0 to 1 |
| `health` | 2.5 | times the maximum health of its kind |
| `damage` | 1.6 | times the damage of its blows and of its skills |
| `reward` | 2.5 | times its experience and its gold |

- `World::Corrupt` (`server/world/world_monsters.cc`) rolls it with the random generator of the world. Bosses,
  the monsters that a boss calls up, and the wardens, guardians and towers of Campus Martius are left
  out.
- `Monster.corrupted` goes to a client with the name part of the monster
  ([What each player gets](networking.md#what-each-player-gets)), as one byte of tag and one of
  value. An older client ignores the field and shows the greater health alone.
- The nameplate, the target frame and the tooltip say "Corrupted" before the name
  (`CorruptedNameOf`, `client/i18n/names.h`).
- The client covers part of the body with cells ([Corruption](scenery.md#corruption)).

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
| A body has a unique name, and a look names a body in the file | `a body has the name "<name>", which is empty or another's`, `has a body "<name>" that isn't in the file` |
| A rig has a unique name and adds up as the players' rig does ([Checks](characters.md#checks)), and a body names a rig in the file | `a rig has the name "<name>", which is empty or another's`, `in the rig "<name>", <what is wrong>`, `the body "<name>" is on a rig "<rig>" that isn't in the file` |
| A back is bent by 0 to 60 degrees | `the <kind> has its back bent by <degrees> degrees, not from 0 to 60` |
| A kind walks and runs at speeds of 0 or more | `the <kind> walks at <speed> m/s and runs at <speed> m/s` |

Across files, a body's parts sit on joints of its rig, and the skill a kind swings with turns bones
its body's rig has (`the <kind> swings with the <skill>, which turns a bone <bone> its rig doesn't
have`), in its `move`, its `variants` and its `casts`, whose tracks are of the feet, the hands and the
blade of the rig (`the <kind> swings with the <skill>, where <what is wrong>`). A cast is for a skill
of a kind that swings with it (`the <skill> has a move for a <cast>, which its monsters don't have`)
with a key where the skill lands (`the <kind>'s <cast> lands at <ms> ms, where its move has no key`). A
body's pieces are checked against its rig as well (`CheckPieces`).

| Rule | Error |
|---|---|
| A piece is on a joint of the body's rig, other than the one that carries the rest | `the body "<name>"'s piece "<bone>" is on a joint its rig doesn't have`, `is the joint that carries the rest` |
| A part of the body comes off with the piece, on its joint or on one that hangs from it short of the next piece | `takes no part of the body with it` |
| A piece comes off before the piece it hangs from, which would take it along | `comes off at <health>%, after "<bone>" has taken it along at <health>%` |
| A piece comes off at 1% to 99% of the health, and a joint has one piece | `comes off at <health>% of its health, which has to be from 1 to 99`, `the body "<name>" has two pieces on "<bone>"` |
| The parts of a body with pieces are apart, where a `blend` would put one skin over them | `the body "<name>" has one skin over its parts, which no piece comes off` |
| A body that falls apart has pieces | `the body "<name>" falls apart without pieces` |

A kind keeps its id for good, as monsters go to clients by kind. The ids, names and looks of kinds,
their skills without `damage`, `cooldown_ms` and `range`, the health their phases start at, and the
bodies and rigs go into the content hash, which makes a new look or name a client rebuild while damage, sight and leash
change with a restart of the world servers ([Content](content.md#client-hash)). A body's `pieces` and
`falls_apart` stay out of the hash, since the client drops the pieces by its own count and the
servers read them for their checks alone, and so does the `material` of a body or a look. The `idle`
of a rig and the `idles` of rigs and bodies stay out as well, since they change the picture alone
([Idles](characters.md#idles)).
