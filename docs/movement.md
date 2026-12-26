# Movement

Players walk and run over a land, and they swim, jump and dash as well. The numbers of each come from the
land's entry in `data/world.txtpb`, and flying is described with the [mounts](pets-and-mounts.md#flying).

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

### The current at sea

A land ends 255.5 m from its middle along each axis. In the last 40 m (`current.from`) a current carries
swimmers back, at a speed that grows with the distance to 1.25 times the fastest swim
(`current.strongest`) at the edge. A player swimming out with Shift comes to a stop about 8 m before the
edge, and a player without input drifts back to where the current starts. The speed of the current is a
multiple of the swimmer's own, which keeps a faster player inside too.

### Lava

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

### Jumping over a blow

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
