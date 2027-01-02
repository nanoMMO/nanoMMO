# Movement

Players walk and run over a land, and they swim, jump and dash as well. The numbers of the last three come from
the land's entry in `data/world.txtpb`, and flying is described with the [mounts](pets-and-mounts.md#flying).

## Walking and running

The movement keys lead relative to the camera, and the server applies them at one of three speeds
(`server/world/walking.h`).

| Movement | Keys | Speed | Facing |
|---|---|---|---|
| Walk | The movement keys | 2.2 m/s (`kWalkSpeed`) | The way walked |
| Run | The same with Shift, or the stick pulled far | 5.2 m/s (`kRunSpeed`) | The way walked |
| Walk backwards | S, also with A or D, or the stick pulled a little toward the camera | 1.32 m/s (`kBackSpeed`) | Against the way walked |

- S with Shift turns the character round and runs toward the camera, which keeps running away as fast as running
  ahead.
- `WalksBack` in `client/platform/input.h` decides whether the keys or the stick lead backwards. The stick does
  up to 45 degrees off the straight line to the camera, and once it does up to 55, which keeps a thumb near the
  limit from turning the player round and back.
- The client sends the choice as `Input.back`. The server derives the speed and the facing from it (`Backs` in
  `server/world/air.h` and `World::Go`), and the client's prediction runs the same functions.
- A walk backwards ignores Shift, wades as much slower as a walk does, and keeps the same speed in a jump.
- Swimmers and players on a mount turn round, and a dash faces the way it goes.

## Soft collision

Players on foot keep apart without holding each other up (`Bodies` in `server/world/bodies.h`). The room between the
middles of two players is 0.9 m, of two riders 1.6 m, and of a rider and a player on foot 1.25 m.

| Who | What happens | Function |
|---|---|---|
| Walks or runs | Turns up to 50 degrees to pass those ahead, at the same speed, from twice the room away | `Bodies::Past` |
| Stands | Moves aside at up to 0.8 m/s for those who have stood there for longer | `Bodies::Aside` |
| Fights | Moves aside at up to 2.5 m/s, and gives way to newcomers as well | `Bodies::Aside` |
| Is in the air, swims or dashes | Goes on as usual | |
| Sits, dances, crafts, fishes or harvests | Stays, while the others make room | |

![Six runners who set off from one spot cross the square of Kindlewick side by side](screens/soft-collision.webp)

- Two who meet head-on both keep to the right. Of two in a line, the one behind goes round.
- `Player::stood` is the time since a player last walked. Whoever has stood for longer stays, which keeps a player
  who is away from the keyboard in place when others walk into them. Two who have stood as long share the way.
- A player fights while they use a skill, hold the attack key or are within `World::kNoMount` of a blow between
  players. A fighter who has stood for longer takes 35% of the way (`kFighterGives`) and the newcomer 65%, since a
  circle round one target would otherwise press the first ones there together.
- The room shrinks with the overlap that a player has with others, down to 85%. A crowd stands about 0.75 m
  apart.
- A move aside stops at walls, slopes and the edge of a floating island, as a walk does. People in a full room
  overlap.
- The dead and game masters who are unseen take no room, and neither do players on another floor or more than 1 m
  higher or lower.
- The client's prediction calls the same `PassOthers` with the places of the others in the last snapshot. It leaves the
  move aside to the server, whose correction closes over two ticks.
- `World::Spread` moves monsters that chase a player apart with `Bodies::Aside` as well
  ([Room round a monster](monsters.md#room-round-a-monster)).
- Players walk through monsters. Whoever stops or fights inside the [girth](monsters.md#girth) of a large one is moved
  out to the side at the speeds of the table (`OutOf` in `server/world/bodies.h`), since the body would hide them.

In a simulated battle of a minute with 12 players a side, 1.7% of the fighters are within half a meter of another one,
and 5.7% with 30 a side. Skills that rush or jump to a target still end next to others, who come apart within a few
ticks.

On an Apple M4 Pro, it takes 0.50 ms of a tick of 50 ms for 500 players half a meter apart, and 0.15 ms for 500 who
are two meters apart.

## Sitting down

F beside a bench, a chair or a throne sits a player down on it (`Seating` in `server/world/seating.h`).
Walking, a jump, a dash, an attack or a hit gets them up again.

| Seat | From | Faces | Pose |
|---|---|---|---|
| Bench of a town, two to a bench | A `prop` of the kind `BENCH` | Away from the bench, toward the side that the player came from | `bench` |
| Chair at a clockwork figure's table | The `chair` of an [automaton](world.md#automatons) | The figure | `table` |
| Bench of a castle, one per 0.72 m of length | A `fitting` of the kind `BENCH` | The table or the desk beside it, and else the side that the player came from | `table` or `bench` |
| Throne | A `fitting` of the kind `THRONE` | As the throne does | `throne` |

- `SeatsOf` (`common/content/seats.h`) derives the seats of a land from the content on the server, the
  clients and the bots alike. The place of a seat in that list is the id.
- A client offers seats within 1.5 m (`kSeatReach`) that are free, and the server takes a request from
  up to 2 m, since a client is ahead of it. A seat holds one player.
- Most seats are inside of a solid or closer to a table than a body can stand. `Seating::Hold` moves the
  player there at 3.6 m/s past the checks of a walk, keeps where they stood as `Sitting::from`, and
  takes them back to it when they get up. Paths to a player and the save of a place go by `FeetOf`,
  which is that same spot.
- The three poses are entries of `data/emotes.txtpb` with a `seated` of `BENCH`, `TABLE` or `ARMS`. The hotbar, the
  Skills tab and the chat commands leave them out.
- A player who rides, flies, swims or uses a skill can't sit down, and one who sits has to get up before crafting,
  fishing or harvesting.
- The client leaves the prediction out from the request until the player stands again, and draws the
  place that the server sends.

## Swimming

Players walk into rivers, moats, lakes and the sea, and swim where the bed is deeper than the `floats`
of the land's `liquid` in `data/world.txtpb` ([World](world.md#water-and-lava)). The surface of the water
or lava is at a height of 0 (`Terrain::kSeaLevel`) in all lands.

| Where | Depth in the Meadows | Movement | Fighting |
|---|---|---|---|
| Wading | up to 1.3 m | From the full speed at the shore down to 0.7 of it (`pace`), in proportion to the depth | As on land |
| Swimming | over 1.3 m | 0.7 of the full speed, 1.54 m/s and 3.26 m/s with Shift | Refused |
| Diving | down to the bed | The same, with 1.2 m/s down (`dive`) and 1.4 m/s up (`rise`) | Refused |

V, which dashes on land, dives while it is held, and Space, which jumps on land, rises. Without either, a
diver floats up at 0.4 m/s (`buoyancy`). A touch screen shows two discs for them in place of the skills while
the player swims.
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

A land ends 255.5 m from the middle along each axis. In the last 40 m (`current.from`) a current carries
swimmers back, at a speed that grows with the distance to 1.25 times the fastest swim
(`current.strongest`) at the edge. A player swimming out with Shift comes to a stop about 8 m before the
edge, and a player without input drifts back to where the current starts. The speed of the current is a
multiple of that of the swimmer, which keeps a faster player inside too.

### Lava

The liquid of the Ashlands has a `burn`, which makes it lava. A player burns while their soles are under
the surface, from the first tick, and for 3 s (`lasts`) after they leave it. The rates are shares of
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

With $h$ for `height`, $g_\uparrow$ for `rising` and $g_\downarrow$ for `falling`, a full jump starts at the speed
$v_0$ that reaches $h$, and is at the top after $t_\uparrow$ seconds.

$$
v_0 = \sqrt{2 g_\uparrow h} = 6.07 \text{ m/s} \qquad t_\uparrow = \frac{v_0}{g_\uparrow} = 0.38 \text{ s}
$$

The height $y$ of the soles over level ground at $t$ seconds after the press is two parabolas that meet at the top.

$$
y(t) = \begin{cases} v_0 t - \frac{1}{2} g_\uparrow t^2 & t \le t_\uparrow \\ h - \frac{1}{2} g_\downarrow (t - t_\uparrow)^2 & t > t_\uparrow \end{cases}
$$

The fall takes $\sqrt{2h / g_\downarrow} = 0.33$ s. Once the key is up on the way to the top, `let_go` multiplies
$g_\uparrow$ by 3, after which a body that rises at $v$ gets $v^2 / (6 g_\uparrow)$ higher. `Climb` in
`server/world/air.cc` computes a stretch of time from these formulas, whatever the length, which lets the client
draw a part of a tick on the curve of the whole one.

- A press up to 0.12 s before a landing counts as the player lands (`early`), and so does one up to 0.1 s
  after a walk off an edge (`late`).
- A jump uses `Position::height`, the number a diver has below 0. `Fly` in `server/world/air.h` is the
  vertical step, and the server and the client's prediction both run it.
- Each solid has a height (`Footprint::top`, `RockTop` for boulders, `Terrain::TreeHeight` for trees). A
  body whose soles are over it passes over the solid, and a lower one is stopped at the side.
- Benches, crates, barrels, sacks, planters, carts, woodpiles, the rims of fountains, wells without a
  roof and boulders carry a player, who walks on the top as on a floor. Who stands with their middle past
  the edge slides off.
- Walls, houses, gates, market stalls, trees and terminals don't carry (`carries`), and are too high for a
  jump. Who falls on one from above slides off the nearest side to the ground at 5 m/s. The height of a
  building (`TallOf`) is the upper bound of the drawn one.
- The roofs of a [castle](castles.md) and the face of the [crag](island.md#crags) don't carry either, and a body
  slides down their slope (`Cover::Down`, `Terrain::OffTheCrag`). One that is held up on the way, such as between two
  walls, is put on the closest open ground within 8 m that has a meter of room around it, and on higher ground
  where there is none at that level or below (`OpenBy` in `server/world/air.cc`).
- The sill of a doorway carries a body that comes from above, as at the head of a stair inside a wall. A place where
  the top under a body is less than 1.8 m from the ceiling over it (`Room::under`, `Room::over`) is closed.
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
arrives from a moment at which the player had that moment on the screen (`Input.seen`), then looks at
whether they were in the air (`World::Judge`).

<!-- diagram: blow -->

Without such an input within 200 ms (`kMostRewind`) the blow lands, and a later one doesn't take it back.

## Dashing

V dashes 5.1 m further than a walk of the same 0.22 s would go, which is 6.2 m on the run and 5.1 m from a
stand. A double tap of a movement key within 0.22 s does the same. The way is that of the movement keys, or
straight ahead without them. The numbers come from the land's `dash` in `data/world.txtpb`
([World](world.md#dashes)).

```
  m/s
   46 |.
      |   ' .            2 * distance / lasts at the start
      |        ' .
    0 |-----------------'.------------ the walk or run alone
      +-------------------+----------> s
      press              0.22
```

With $D$ for `distance` and $T$ for `lasts`, the speed of the dash falls linearly to 0 while the keys walk the player as
usual, which leaves the speed of the run, or none, at the end. The dash adds $D$ meters in total, and a tick between the
moments $t_1$ and $t_2$ moves the player by the difference of two squares.

$$
v(t) = \frac{2D}{T} \left( 1 - \frac{t}{T} \right)
$$

$$
\int_{t_1}^{t_2} v(t)\, dt = D \left[ \left( 1 - \frac{t_1}{T} \right)^2 - \left( 1 - \frac{t_2}{T} \right)^2 \right]
$$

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
- A walk to a clicked place goes on through a dash without movement keys, as does a run up to a target
  (`World::RunOn`). The server turns the dash along the path, runs on under it and finds the path again from the
  end (`World::DashOnTheWay`), since the dash goes straight on at a corner. A place within the 6.2 m that the dash
  and the run cover would lie behind the player, and the press ends that walk.
- A dash asked for in a normal swing starts after the last blow and cuts the rest of the swing. One asked for
  in a cast is dropped, and a skill asked for in a dash starts when the dash ends.
- A blow that lands during a dash hits as it does at other times. A dash helps against a wind-up by leaving
  the area before the blow.
- The thin line under the health bar shows the share of the cooldown that has passed, and fades once it is
  full. On a touch screen the disc of the dash fills up in the same way.
