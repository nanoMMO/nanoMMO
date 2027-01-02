# The island

A land's island comes from a seed, the game server's `NANOMMO_WORLD_SEED` (1 by default) plus
that of the land (see [Lands](worlds.md#lands)). The server sends the seed to each client with the id of the player, and
both build the same island from it in `common/terrain/`, which keeps the island off the network.

| | |
|---|---|
| Ground | 256 × 256 cells of 2 m, 512 m a side, two triangles per cell |
| Heights | Value noise at the corners, a hashed random number at each integer point of the seed, smoothed between them. Five octaves, each twice as fine and half as strong as the last, make the hills, and four larger ones the mountains, at the heights and sizes of the land's `relief`. The edge sinks into the sea, and the middle, where players start, is gentle and above it. Past the middle, each land's shape in the [world file](world.md) sets it apart (below). |
| Tree grid | 4 m squares, one tree at most, between beach and rock, outside the clearing (16 m from the middle, 42 m in the Meadows, which keeps them out of the town, and 140 m in Campus Martius), and 5.5 m beside the line out of a town gate for the first 12 m (`BeforeAGate` in `common/terrain/terrain.cc`) |
| Tree sizes | Mostly 4 to 7 m, about one in twelve 8 to 12 m, one in a hundred a giant of 17.5 to 30 m, which clears trees in the trunk or within 1.5 m of it |
| Wading | Up to the knees, 40 cm |

The noise $N_s(x, z)$ of a seed $s$ is a number from −1 to 1. It equals the hashed one at the integer points and goes
between the four around a place by $3t^2 - 2t^3$ along each axis (`common/terrain/noise.cc`). `Fractal` adds up $n$ octaves
of it, again from −1 to 1.

$$
F_n(x, z) = \frac{\sum_{k=0}^{n-1} 2^{-k} N_{s+k}(2^k x, 2^k z)}{\sum_{k=0}^{n-1} 2^{-k}}
$$

The land's [`relief`](world.md#fields-of-an-island) turns two of them, with seeds that differ, into a height $y$, where
$a_h$ is `height`, $a_1$ `hills`, $a_2$ `peaks`, $\ell_1$ `hill_scale` and $\ell_2$ `peak_scale`.

$$
y = a_h + a_1 F_5\!\left( \frac{x}{\ell_1}, \frac{z}{\ell_1} \right) + a_2 \max\left( F_4\!\left( \frac{x}{\ell_2}, \frac{z}{\ell_2} \right), 0 \right)^2
$$

The coast mixes it with the sea floor $y_s$. With $\rho$ for the distance from the middle as a share of half the side of
the land and $\rho_0$ for `coast_falls`, the share $c$ of the sea floor goes from 0 to 1 while $\rho$ goes from $\rho_0$
to $\rho_0 + 0.4$.

$$
c = 3q^2 - 2q^3 \quad \text{with } q = \text{clamp}\left( \frac{\rho - \rho_0}{0.4}, 0, 1 \right)
$$

$$
y' = (1 - c)\, y + c\, y_s
$$

The shape of a land (below) adds ridges, dunes and a ring to $y$, shifts the place that $\rho$ is measured at for a warped
or stretched coast, and changes $y'$ for the rest.

- A player stands on the triangles as the client draws them, not on the noise between corners.
- Trees grow in woods where the noise is high, in up to 43 squares in a hundred, and alone in about 2
  in a hundred elsewhere. A square's hash sets the tree's place in it, facing and size.
- The server lets players and monsters walk the whole island and wade into the sea, while trunks hold
  them about a metre from a tree's middle, more for a tall tree's thicker trunk, up to about two
  metres for a giant (`Terrain::TrunkReach`), and a town's buildings hold them 0.3 m from their
  walls, while passages through houses and the clock tower stay open ([Town buildings](world.md#town-buildings)), as the four pillars of a gate outside a crossing
  do, 3 m from the middle along x and along z (`kGatePillars`), round each of which players are kept 0.78 m away. A town's
  wall stands in their way from 0.45 m inside the wall line to 0.7 m outside it for a palisade, whose logs
  lean out, and half the thickness either side for a stone wall, leaving the four ways in open
  (`Terrain::InTheWall`). The wall stands where the ground is free of the rest
  (`Terrain::GroundFree`). A step into the sea, a tree, a building or the wall goes
  right up to it, eight halvings of the step finding the last open place within 1.4 mm, and what is
  left of it slides along (`Slide` in `server/world/slide.h`). That part goes along x or z alone, or
  turned to a side by the smallest angle up to 75 degrees that is open, within a degree, and shorter by
  the cosine of the turn. The longest of these is taken. The turns are for walls that run at an angle
  to both axes. A step that stopped short
  of it left the server, at a tick a step, and the client, which leads you on between ticks, up to a
  step apart, which drew the player shaking against it. A player saved somewhere that is now sea
  starts in the middle.

Each land's entry in `data/world.txtpb` ([The world file](world.md)) has a shape, which `ShapeOf` turns into the `IslandShape` that `Terrain` takes, and which changes the island past 50 m from
the middle and leaves the middle as the round island had it, to the bit, for the people, monsters and
gates that stand there. The dunes begin at the edge of the clearing. A crossing outside the middle brings level ground with it ([Crossings](world.md#crossings)). The shapes are made from these.

| Field | What it does | Lands |
|---|---|---|
| `coast.warp` | Noise pushes the coast up to this many metres in and out, into bays and headlands | Meadows 70, Ashlands 90, Campus Martius 25 |
| `coast.stretch` | Longer from north-west to south-east than across | |
| `channels` | Channels of sea, fjords that the seed winds in from the coast or rivers along a route, with fords where the town's ways cross them ([below](#channels-and-fords)) | Meadows, a river from coast to coast |
| `coast.skerries` | Rocks and islets off the coast | Meadows |
| `ridges` | Sharp ridges over the hills, from ridged noise | Ashlands 3 m |
| `dunes` (`height`, `apart`, `facing`) | Sand dunes in rows across the wind ([below](#dunes)) | Ashlands, up to 10.5 m high and 46 m apart |
| `volcano` (`height`, `crater`) | A volcano, with a crater whose floor is under the sea, which in the Ashlands is lava | Ashlands, 42 m high at (70, −120) |
| `terraces` | Level shelves this many metres apart, from above the beach, with steep steps between | |
| `ring` | A ridge round the middle at this distance, like an amphitheatre's, with gaps to walk through | Campus Martius 120 m |

The server and the clients have to produce the same heights and trees to the last bit, since the server
decides where trees block and the client draws them. Compilers for Arm, and for x86 with `-march`
options that have FMA, fuse a multiply and an add into one instruction that rounds once, which would
make a slightly different island on a Mac than on an x86 server. `common/terrain/CMakeLists.txt` turns
that off with `-ffp-contract=off`, and the noise and the shapes avoid `std::sin`, `std::pow` and the like, whose results
differ between standard libraries. A fjord's direction takes the sine from a Taylor series
(`SineOfTurn`), a volcano's slope a square root, which IEEE rounds the same everywhere. The terrain test pins a fingerprint of the heights and trees, which fails
on a machine that builds another island.

The client colours faces by height and slope, sand on beaches, grass, [rock](scenery.md#rock-on-the-hills)
on steep slopes and high ground, snow over 40 m, each face slightly lighter or darker than the faces next to it.
Triangles don't share corners, which gives each the face normal and flat shading. Blades of grass stand on the ground
that has the color of grass ([Grass](scenery.md#grass)). The biome's `floor` and
the land's roads tint the ground, and plants, logs and crystals stand on it
([Undergrowth](scenery.md#undergrowth)).

The sea has a separate shader, in `client/scenery/sea.h`, on a square of ground cells around the camera, 320
metres across and split as the ground's are, which follows the camera a whole cell at a time.

- Three waves, each with a separate direction and length and the speed of a sea wave of that length, move
  the corners in the vertex shader.
- The fragment shader lights each triangle flat with the face normal, from screen-space derivatives of
  the world position, which makes the sea faceted like the ground.
- The vertex shader reads the ground height under each corner from a float texture, one texel per
  corner, which lets the waves lap at the shore, lightens the shallows with the ground showing through,
  and colours the shoreline.
- Past 40 metres the waves calm, as cells a few pixels big would flicker, and the sea fades into the sky
  towards the square's edge.

| Land | Sea liquid |
|---|---|
| Meadows | Water, with foam at the shore and the sun's glint |
| Ashlands | Lava, thick and slow, cooling to a crust at the shore, with dark slabs of rock drifting on a melt that opens into rivers and pools, bubbles that burst in sparks, and heat that shimmers over it |
| Campus Martius | Water, under bronze light |

![The lava sea of the Ashlands with slabs of dark crust, rivers of melt and the ribs of a giant](screens/lava-crust.webp)

The colours are the land's look, from the biome in the [world file](world.md#biomes) (`LookOf`,
`client/scenery/atmosphere.h`). A look has the ground, sea and tree colours,
which go into the meshes, and an atmosphere that the shaders read each frame. The atmosphere sets the
sky, which the fog fades into, the fog's start and full distance, the sun direction, the light the sun
adds to a face turned to it, and the ambient light on a face turned away. The Meadows have a warm, low
side sun that sets hill and tree faces apart, and fog from 45 to 150 metres. Fog is per pixel, by
distance, which fades the far sea too. That is the land's day, which the server's time of day and
weather change during play ([Graphics](sky.md#day-and-night)).

The client grows trees in code (`GrowTree` in `client/scenery/trees.cc`) from seeds derived from their place,
which gives the same trees on all machines. Their look follows a low-poly autumn tree by Quaternius
(public domain). A tree has a seven-sided trunk that leans and bends slightly, while the bark is a
plain brown, flat shaded. At the foot the trunk flares over four to six roots (`client/scenery/roots.h`),
which run out along the ground half buried, curl, thin out and end under it. Six in ten part in two,
and three in ten go under for a stretch and come up again. The foot takes the shape of the ground,
because `LayDown` moves the bark near the ground up or down by the slope, less and less up the trunk.
Past the circle that holds players off a trunk, the back of a root lies 15 cm over the ground at most.
[Graphics](scenery.md#where-wood-and-stone-meet-the-ground) has how bark and ground blend. A tree
grows in one of three habits. A forked tree's trunk splits at the top into two or
three leaders, with a bough or two lower down, a spreading tree is short, with three or four boughs
that reach out wide, and a tall tree splits near the top into leaders that keep close together.
Boughs bend upward as they grow and often fork into a twig. Clouds of leaves sit on the ends of the
leaders, boughs and twigs, each a lump of twenty faces with one or two smaller ones heaped beside it,
flat underneath and wider than tall. A tree's clouds take turns among the three colours of the
leaves, mostly greens, with a share of yellow greens and a few trees in the straw, orange or russet
of autumn. Taller trees grow thicker trunks for their height, with more boughs, and the land's look
tints them all. A tree whose lowest leaves would hang under 10 m, between the camera and the player,
grows up to twice the size and stands on a bare trunk for the rest of the way, which lifts them to
10 m, while the trunk grows as much thicker as the tree grew.

A land's `wild` species say which kind of tree a square grows, a broad-leaved tree or a fir
([Trees and decorations](world.md#trees-and-decorations)). Trees grow in stands of one species, as they do in
a wild wood. `StandRoll` (`common/terrain/groves.h`) splits the land into patches about 26 m
across, and four trees in five take the roll of their patch while the fifth has a separate one, which mixes a birch
or two into the oaks. The rolls of the patches follow a sequence that keeps neighbors apart and meets the
weights of a land with few patches. The species has a separate die roll, which leaves each tree's place, facing
and size as they were. An old wood can grow different species. A wild fir
(`GrowWildTree`) takes the numbers of the species times the size and stands on a bare trunk lifted until
the lowest boughs are 10 m up, out of the camera's view of a player, with a thicker trunk for the
height. The five to seven roots are thinner than those of a broad-leaved tree, reach farther out and
part less often. The server goes by the tree's place and size alone, which keep players a trunk's width
from a fir as from a broad-leaved tree.

## A land's middle

`Terrain` takes a `middle`, which is the place in the world where the (0, 0) of the land lies. The lands
are all at (0, 0) today. Two types in `common/terrain/terrain.h` keep the two kinds of place apart.

| Type | Meters from | What has it |
|---|---|---|
| `Place` | The (0, 0) of the world | All that `Terrain` stores and answers, players and monsters, the scenes and the shaders |
| `LocalPlace` | The middle of a land | Noise, the shape that `ShapeOf` gives, the world file |

- `Terrain::InWorld` and `Terrain::Local` turn one into the other, and `LandAt` in
  `common/content/world.h` moves all the places of a land's content at once.
- A terrain is made around (0, 0) and then moved, which gives the same island at each middle. The
  positions differ by the rounding of a float, up to 0.06 mm at 512 m. The model of a castle is made
  the same way, since a wall that is cut into stretches could otherwise get one more or one less.
- A middle is a whole number of cells from the world's (0, 0), since the sea is drawn on whole cells.
- What grows or is built differently from one place to the next takes the dice from the place in the
  land, as `Tree::seed`, `Rock::seed` and `QuirksOf` do. The bits of a float change with a move, which
  is why a tree keeps the seed that it was planted with.
- The tests in `middle_test.cc`, of the terrain, the server and the client, compare a land with the
  same land a tile away.

## Necks and seams

The `continent` in the [world file](world.md#the-continent) puts Candlemere, the Meadows and the Ashlands
in a row from north to south, as tiles of 512 m that touch. A land is still loaded as an island, unless the
server [joins the lands](worlds.md#joined-lands).

```cpp
const std::optional<Tile> tile = TileOf(world, land);
const Terrain terrain(world_seed + Lands()[land].seed, JoinedShapeOf(world, land), tile->middle);
const world::Land content = LandAt(JoinedLandOf(world, land), tile->middle);
```

```
          z = -768  +-----------------+
                    |   Candlemere    |
                    |            ___  |
          z = -256  +-------|neck|----+  seam, water on both sides
                    |            ---  |
                    |     Meadows     |
                    |       ____      |
          z =  256  +#######|neck|####+  seam, with a dyke between water and lava
                    |       ----      |
                    |    Ashlands     |
          z =  768  +-----------------+
```

![Candlemere, the Meadows and the Ashlands joined by two necks of land, on world seed 1 on the left and seed 2 on the right](screens/continent.webp)

- `SeamHeight` in `common/terrain/tiles.cc` gives the height of the neck, the dyke and the sea floor from the
  world's seed and the place in the world. Both tiles use it for their corners at the seam, which gives them
  the same bits, and it gives way to the ground of the land over 32 m on each side (`JoinedHeight`).
- A neck is a strip of land along the road. Noise moves each shore by up to about 14 m and the top by up to
  about 2 m. It also has half of the height of the hills on both sides and the dunes of the Ashlands, each
  by the share of the land it comes from, and they come up over 18 m beside the road. Where a neck meets the ground of a land,
  the higher one wins, with the crease between them rounded over 3 m.
- The dyke is rock across the southern sea, which keeps water and lava apart. It stands in groups with low
  rock between them, bends up to 20 m to the north and 30 m to the south, and gets wider and higher over
  120 m from the road on. Noise cuts spurs into the sides and puts single rocks beside it. A core of 8 m along the
  seam stays closed. Players, monsters and paths can't cross it on foot or swimming (`Terrain::OnTheCliff`), and
  the way through is a gap of 52 to 56 m where the road goes. A player on the Meadows' shore sees the dunes and
  the volcano over about half of the length.
- The necks are part of the heights before trees, rocks and bridges are placed. Trees and rocks keep 3 m off
  their roads and stay off the dyke. `Terrain::FromNeckRoads` gives the distance to these roads.
- `JoinedLandOf` adds the roads over the necks to those of the land, up to 6 m past the seam, and takes away
  the landmarks where a neck comes up, which is one group of basalt columns in the Ashlands.
- A bridge levels the ground around the ends and rounds all the other heights on the way. `Terrain::Sew`
  writes the corners at the seams again after the bridges.
- The ground is the same as that of the separate land from about 120 m beside the middle of a neck and
  80 m from a seam.
- `BlendAt` gives the shares of the two closest lands at a place, which go from 1 to 0 over a band of 192 m
  around a seam and add up to 1. The client draws [the way from one land to the next](#from-one-land-to-the-next)
  by them.

`tiles_test.cc` compares the seams bit by bit and walks from the gates of the Meadows to those of both other
lands with the path search of the monsters, on the world seeds 1 and 2.

### From one land to the next

The [world file](world.md#the-continent) lists three `stretches` between the meadows and the desert, with their
ground, grass and trees. The meadow dries out, dry grass follows, and then tufts on sandy earth. The way north
goes from the one land to the other directly.

![The neck between the Meadows and the Ashlands, with green grass at the front, dry grass behind it and the dunes at the back](screens/border.webp)

```
   Meadows       0.26        0.5        0.74       Ashlands     share of the southern land
  |-----------|-----------|----------|----------|------------|
   green grass  dry meadow  dry grass  sand with   dunes
                                       tufts
  |<------------------------ kBlendBand ------------------->|
```

| What | How it goes over |
|---|---|
| Ground, sand, rock and leaves | `Borderland` (`client/scenery/borderland.h`) mixes the colors of the two grounds around a place. `Borderland::South` gives the share with a ragged edge from the seed of the world, which is the same in both tiles |
| Grass | `grass.vert` with `JOINED` defined mixes the sizes, the colors and the number of blades of the two grounds, and a flower takes the color from one of the two by a die roll. A land without a neighbor uses the shader without it |
| Wild plants | The kinds of a land grow in full where it has 88 % of a place and end at 42 %, which leaves a few of both lands in the middle, in the pattern of the land that they are from. Those that players [harvest](crafting.md#harvesting) stay on their side of the seam |
| Trees | `Terrain` plants them on the server as well. `MixAt` (`common/terrain/groves.h`) picks from the species of the two stretches around a place, or of the land at the end |
| Sea | The waves, the glint and the color of up to three waters are mixed in the shader (`waves.glsl`). Lava and water stay apart behind the dyke, and out at sea [the lava cools down](#lava-beside-water) toward the seam |
| Sky, light and fog | `AirShares` (`client/scenery/air_shares.h`) has the shares at the camera's target. `Skies` (`client/scenery/skies.h`) works out the air of each land for the hour and mixes them by the shares, and the shares follow the camera with a lag of 0.8 s, which a fast flyer would otherwise change within a moment |
| Weather | Two lands have separate weather, which clears toward the border on both sides (`WeatherShare`) |
| Loose pieces, rain and sparks | `Physics::set_lands` has the ground of all drawn lands, and the rain, the sparks and the legs of spiders ask `Grounds` (`client/scenery/territory.h`) for the land that a place is in |

#### Lava beside water

The dyke ends with the land, and the two seas meet along the seam from there to the horizon. `SeaMix::Cooling` gives
the shader of the lava the place of the seam and the color of the deep water on the other side. The melt
between the slabs goes dark over 24 m, and over another 35 cm per meter out from the land, along a ragged line. The
crust that is left has the color and the reflection of the water where it reaches the seam.

![The lava sea of the Ashlands from the air, turning into dark crust on the right where it meets the sea of the Meadows](screens/lava-border.webp)

Lava keeps the inks of the Ashlands in the [print style](art-styles.md), since those of the Meadows have no orange
in them.

### One world for joined lands

A `World` takes a single `Terrain` or the three joined ones, and the rules of the game ask a `WorldGround`
(`common/terrain/ground.h`) in both cases. A server whose [lands are joined](worlds.md#joined-lands) makes one of
the three. A `Terrain` answers for one tile alone, and the ground picks the one of a place.

```cpp
const auto tiles = std::make_shared<const std::vector<Terrain>>(JoinedTerrainsOf(world, seed));
World joined(seed, tiles, content);
joined.ground().At(position).Swims(position);
```

| On the ground of a land and of a row of tiles | |
|---|---|
| `At` | The tile of a place, with the heights, water or lava, solids, storeys and rules. A seam belongs to the tile south of it |
| `Of` | The tile of a land, for what stands at a place in it |
| `Inside` | The closest place within the outer edges, where players, monsters and flyers stop |
| `CeilingAt` | The highest level of a flyer, which goes from one land's to the next with `BlendAt` |
| `Meets`, `Sees` | Whether a blow or a shot gets from one place to another, over a seam too |

- `Player::land` follows the tile that the player is on. It decides on the land that a boss is announced in,
  and where a player comes back to life is the middle of the tile they died on.
- The current at sea and the edge of the world are left out at the seams. The northern sea is swum over from
  shore to shore, and the dyke closes the southern one.
- Flyers go over both seams. On the way from the Meadows to the Ashlands the `ceiling` sinks from 140 m to 90 m
  over the band of `BlendAt`, and it carries a flyer above it down at up to 8 m/s ([`settle`](world.md#flight)).
  Next to a land without a `ceiling` it would sink to the level of the sea by the seam, which sets a flyer down
  there or a few meters past it.
- `Paths` has the squares of all tiles in one grid. A way to another tile is searched in legs, up to where the
  road goes over a seam and on from there, since a single search would go out along the shores and end at
  the limit of 40,000 squares. Places up to 128 m from each other are tried with a single search before that, which
  finds the way across the water in the north.
- `SpawnMonsters`, `SpawnNpcs`, `LightFires` and `SetBlights` put what a land has on the tile of that land. Camps keep 30 m
  off the roads over the necks (`kHomeFromARoad`), which leaves about as many in a land as before. Corrupted
  ground keeps off these roads as off the others.
- No tree and no boulder stands across a seam, where a single tile would know of it.

`ground_test.cc` has the ground and the paths, `seams_test.cc` the players and monsters of a joined world on both
seams, and `prediction_test.cc` compares the client's prediction with the server's steps there.

## Dunes

`DuneHeight` in `common/terrain/terrain.cc` adds rows of sand dunes to the hills of a land with a `dunes`
block, which the Ashlands have.

```
                  .-'|  crest, rounded over the last quarter of the height
     wind ->  .-'    |
          .-'         \
      _.-'             \_ the next row
      |<---- 66% ---->|<->| lee
```

- The rows lie across the wind, `apart` from crest to crest on average, and noise winds them by up to about
  half of that.
- A dune rises along a curve that steepens toward the crest and falls off in a straight slope, which is 34
  degrees at 10.5 m of height and 46 m of distance. Ground turns to the color of rock from about 32 degrees on,
  which marks the steepest slopes.
- Noise along a row sets the size of the dune there from a tenth to all of `height`. The low stretches are the ways
  through, and since the dune is 0 at the foot of a row, neighboring rows have sizes that don't depend on each other.
- The dunes sink into the sea with the rest of the land and level out toward the clearing.

![The Ashlands from the south, with charred trees on rows of dunes and lava along the shore](screens/dunes.webp)

## Channels and fords

A land's `channels` ([The world file](world.md#fields-of-an-island)) cut the sea through the island
after the lake, taking the lower of the land and the channel at each corner. A channel follows the
`route`, the line through the listed places from the first, measured along the line from there (`FromRoute`).
A channel without a route is a fjord, which the seed winds in from the coast to a head 70 m from the
middle (`FromFjord`).

| Part of a channel | Height |
|---|---|
| The head | Closed, opening over the first 25 m along it |
| The bed | `bed`, out to `narrowest` either side of the middle line, widening to `widest` 160 m along |
| The banks | Rising from the bed to the land over the next `banks` metres |
| A ford | Where the town's four ways in, continued in straight lines across the island, cross it, the bed rises to `ford` under the sea, within half a way's width (`town.way_in`) of the line and sloping back over 3 m |

The Meadows' river runs along 17 places from the north coast at (−24, −235) to the south coast at
(44, 235), bent round the west of the town, with the bed 2.5 m down from 3 m either side of the
middle line at the head to 4 m, banks of 8 m, and fords 0.3 m deep. Monsters' camps and paths go to
0.4 m (`wading`), which takes paths over at the fords, where the river crosses the west way at about
(−50, 0) and the south way at about (0, 66). Players swim over the 2.5 m bed elsewhere
([Swimming](movement.md#swimming)). The river
passes within 50 m of the middle, so the terrain test that compares each land's middle with the
round island's gives the round island the land's channels as well.

## Bridges

A road with a `bridge` ([The world file](world.md#fields-of-an-island)) crosses the river on an arched
footbridge (`Bridge`, `common/terrain/bridges.h`). The deck is a floor of storey 1
([Storeys](castles.md#storeys)), and the ground under it stays the ground, which lets one player walk
over while another wades through the ford below or swims where the river is deep. A diver who comes up
under a deck stays in the water.

| Part | What the terrain does |
|---|---|
| The ends | The corners of the cells that the end of the deck and the 1.6 m in front of it touch are leveled to the height of the deck, which has a walker step from the ground to the deck without an edge. From there the ground returns to the natural height over 6 m where it rises, and over 4 m where it falls toward the river, longer with a larger difference |
| The deck | Follows evenly spaced heights, half a meter apart or less, along a parabola or between two ramps with rounded corners |
| The rails | Turned boxes along both sides, 1 m over the deck. They stop a walker and let sight and blows pass |
| The piles | Pairs about 3.5 m apart where the deck is 0.9 m over the ground or more. Walkers in the water go round them |
| Under a low deck | The ground is closed where a walker has less than 1.9 m of headroom. A swimmer passes (`Floor::spans`) |
| Around it | Trees and rocks keep 2 m from the deck and from the 4 m of ground in front of the ends |

The Meadows have three. The western and the southern road cross the river at the fords, and a footpath from
the northern road crosses it upstream, where it is deep, and joins the western road behind the hills.

## Crags

A land with a [castle](castles.md) has a crag under it (`CragOf` in `common/content/castle.h`), which
`Terrain::Height` shapes after the rest of the island. The top is level at the height of the courts, the
sides fall by `cliff` meters outward with an edge that wanders by `ragged`, and a ring of water `lake`
wide lies round the foot. A pad at the far end of the bridge levels the land there, and a strip of
`open` meters beyond it stays free of trees. `Scatter` stands outcrops of 1.8 to 6 m on the cliff in
place of the land's loose rocks, and the client leans them with the face and sets their feet into it
(`RockTransform` in `client/scenery/rocks.cc`), which it does for rocks on slopes steeper than 45 degrees
in the other lands too.

The edge stops players, monsters and paths on foot (`Terrain::OnTheCliff`). A jump goes over it and slides down the
face at 5 m/s into the lake, whose swimmers can't get back up that way. A [mount with wings](pets-and-mounts.md#flying)
passes over the face as over other ground.

## The camera on hills

A player who walks down a dune or a bank soon has the crest between them and the camera. `FollowCamera::OverHills`
(`client/render/camera.cc`) goes back from the chest of the player in strides of 0.6 m and keeps the steepest line that
clears the ground by 1 m, and by less in the first 3 m.

```
                    * raised
                /  ___________
            /    /     * set pitch, over the ground but out of sight
        /      /
    o  _______/
```

- The camera rises to that line in about 0.3 s and sinks back more slowly once the ground is lower, with the tilt the
  player has set as the lowest.
- It rises up to 68° (`kClimbs`). Behind a steeper bank it also comes in, up to 4 m from the player.
- It is off in lands with canyons, where the camera passes through the rock (`kThroughRock`), and in the cellars of a
  castle, which have all of the crag over them. Floating islands are left out, since it reads the ground of the land.
- `FollowCamera.SeesThePlayerOverTheCrestsOfHills` looks at the player from four sides in places 24 m apart all over
  the Ashlands.

![A player behind a bank in Candlemere, seen over the crest](screens/over-hills.webp)

## Canyons

A land with `canyons` ([The world file](world.md#fields-of-an-island)) is a plateau of rock with ways
and courts cut into it, as Campus Martius is. `CanyonHeight` in `common/terrain/terrain.cc` shapes it
from the distance to the closest way or court, `out`.

```
  height
  top    |          ___....----....____
         |         /                    \.
         |        /                       ".
  floor  |_______/                          "-.__ the land's height
         +-------+--+-------------------+--------+----> out
                 0  cliff               32 m     58 m
```

- Ways are routes with a width, and courts are circles, or rectangles for a [fort](#forts). A court that is `even`
  is level and round, while noise moves the foot of the other walls by up to `ragged` meters, which has to stay
  under half the width of a way.
- `Canyons::Near` picks the legs of the ways and the courts that can be the closest to a place in a square, and
  `Terrain` keeps them for squares of 8 m. That's 5 on average and 14 at most in Campus Martius, out of 48 legs
  and 16 courts.
- `Terrain::OnTheCliff` counts all ground with `out` above 0, which keeps players, monsters and paths
  on the floor. Trees and rocks stay off the canyons and their plateau.
- The client covers the walls and the first 7.5 m of the plateau with six-sided columns 2.2 m thick
  (`CanyonColumns` in `client/scenery/canyons.cc`), in the colors `sides` and `tops`, with some short
  ones at the foot of the walls. The alpha 247 marks their faces as volcanic glass for `world.frag`.
  `Obsidian` there breaks each face into large planes, about 1.2 m by 2.7 m on the sides of the columns and
  1.3 m on their tops. The planes lean by different angles and have thin bevels that catch the light. They
  mirror a little of the sky. The stone is nearly black and takes little light, which is why it also mirrors the
  closest fires, as a faint sheen around them and brightly in the planes whose reflection points within about 40° of
  one (`TowardLamps` reads the way there from the [light map](shaders.md#post-processing)). Plates and columns
  flare up one by one as the camera moves past.
- The columns go on in the floor as six-sided plates of the same glass (`CanyonPlates`), 2 m across and
  tilted with the ground. They close up within 1.5 m of the walls and thin out to 30% of the cells by 8 m,
  which blends the walls into the open ground.
- The ways and the courts are [bare rock](scenery.md#rock-on-the-hills), since the biome's `rock_from` is under their
  floor. `crag.glsl` cuts it into blocks, with the colors of the biome's `floor` in the cracks. `BesideColumns`
  paints the ground on top of the plateau in the middle between `sides` and `tops`.
- `fires` hangs iron bowls of fire on the walls (`FiresOf` in `client/scenery/canyon_fires.cc`), `height`
  meters over the floor and about `apart` meters from each other, on alternating sides of the ways and
  round the courts without a fort. The flames burn all day, and light the walls and the ground while
  the lamps of the land are lit.
- A court with a `fort` is a [walled base](#forts).
- A court with a `dais` has a [platform](#platforms-in-the-courts) in the middle.
- Columns and plates keep 1.2 m from platforms and forts (`BuiltOver`).
- The follow camera goes back through the rock, up to 8 m from the player (`kThroughRock` in
  `client/render/camera.h`). The columns and the side walls of the forts are drawn from the front alone, which
  leaves the player in sight from there. Farther out than that the camera comes in front of the wall.

![A court of Campus Martius at night, with columns of black glass lit by three bowls of fire and plates of the same glass in a floor of cracked rock](screens/canyon-floor.webp)

### Platforms in the courts

The `dais` of a court is a square platform of the glass of the walls, with a flight of stairs in the middle of
each side and a pillar on each corner. The four standards of Campus Martius have one.

```
  from above                         from the side

       *|=====|*                     []            []
    [] ------- []                    []            []   pillar_height
    *|         |*                    []            []
  == |         | ==                 _[]____________[]_
  == |    .    | ==  stairs      _/                   \_   rise
  == |         | ==             <-->                 <-->
    *|         |*                run  <---- half ---->
    [] ------- []
       *|=====|*   * post with a fire
```

| Field | Eagle | Wolf, Horse and Boar |
|---|---|---|
| `half`, from the middle to a side | 15 m | 13 m |
| `rise` | 2 m | 2 m |
| `stairs`, the width of a flight, and `run`, the length | 8 m and 4 m | 8 m and 4 m |
| `pillar` and `pillar_height` | 3.2 m and 12 m | 3.2 m and 12 m |
| `post` and `post_height`, over the platform | 1.1 m and 0.9 m | 1.1 m and 0.9 m |
| `radius` of the court | 27 m | 23 m |

- `PlanOf` in `common/terrain/dais.cc` lays it out as a [storey](castles.md#storeys) over the ground, which
  the servers and the clients walk on alike. The square and the flights are floors of storey 1 over holes in the
  ground, and the pillars, the posts and the sides are solids. A flight is a slope for players, and the client
  draws steps of 0.2 m across it (`client/scenery/daises.cc`).
- Two posts stand beside each flight, on the ground against the side of the platform (`Dais::Posts`), and carry bowls
  with the fires of the canyon (`PostFiresOf`). The land lies in the night, where they show the ways up from afar.
- Fights cross the edge where the line between two chests is clear, because the rise of 2 m is less than the
  [2.5 m that hits cross between storeys](castles.md#storeys). Someone right below the edge has the platform between
  them and a boss in the middle, and a few steps back they reach each other.
- The ground under a platform is level up to 0.5 m past the stairs, and rises to the usual height over the next 2 m.
  The rubble of the floor would come through the steps otherwise.
- `CheckCanyons` refuses a platform whose stairs are steeper than 0.6 m a meter or narrower than 2 m, or run into the
  pillars, one that leaves less than 3 m to walk round it, and posts that stand out past the corners.

### Forts

The `fort` of a court is a yard cut into the rock as a rectangle, with a wall across the open side and a platform
over the back. The three bases of Campus Martius are forts of one size.

```
  seen from above, `ahead` is up         seen from the side

          [T]  [T]        gate towers
   =======[T]  [T]=======  front wall           _
   |                    |                      | |  tall
   |        yard        |                      | |
   |       ______       |                      | |
   |______|stairs|______|  run          ______ | |
   |                    |             _/  rise | |
   |      platform      |  deep      |_|_______|_|
   |____________________|             run  yard
```

| Field | Value |
|---|---|
| `wide` and `length` of the yard, between the walls | 44 m and 40 m |
| `thick` and `tall` of the front wall | 2.4 m and 8 m |
| `gate`, the width of the way in, and `lintel`, the height | 8 m and 6.2 m |
| `tower`, a side of a gate tower, and `tower_tall` | 4.6 m and 12 m |
| `rise` and `deep` of the platform | 2 m and 16 m |
| `stairs`, their width, and `run`, their length | 10 m and 5 m |

- `PlanOf` in `common/terrain/fort.cc` lays it out as a [storey](castles.md#storeys) for the servers and the clients.
  The front wall, the gate towers, the platform and the two posts at the stairs are solids, and the rock stops
  players at the sides and the back. The platform and the stairs are floors of storey 1.
- The front wall hides the yard from players outside, and the platform is low enough for a fight across the edge.
- `FortsOf` in `client/scenery/castle/forts.cc` builds it with the stones of the [castles](castles.md) and the `cloth`
  of the court. `LookOf` mixes the `stone` of the court half and half with `sides`, the color of the canyons, which
  darkens the walls and lets the torches and the flags stand out. It adds battlements, piers, round towers in the far
  corners, a raised portcullis, torches, braziers and the emblem of the faction over the gate and in the yard.
  `FortFlags` hangs the flags.
- The steps cross the slope that players walk on halfway, 0.2 m high each. The cobbles are as high as the floor, and
  `UnderColumns` draws the ground 0.12 m lower under them.
- `AddCoping` lays the tops of the walls and the edge of the platform in flat stones about 1.2 m long, on a darker bed
  that shows between them. `AddCheek` builds the sides of the stairs from courses two steps high.
- `CheckCanyons` refuses a fort whose gate or stairs are narrower than 3 m, whose lintel is lower than 3 m, whose
  stairs are steeper than 0.6 m a meter, or whose yard is shorter than 8 m from the wall to the stairs.

## Falls

A land's `falls` ([The world file](world.md#fields-of-an-island)) shape the ground after the
channels (`FallHeight`, `common/terrain/terrain.cc`). Each lifts a hill, cuts the bed of a stream across
the top, cuts a notch back into the cliff for the stream to fall down and digs a pool at the foot of the
cliff, which the sea fills.
The water of a fall is the land's sea, which makes the Meadows' fall water and the Ashlands' lava.

| Part of a fall | Height |
|---|---|
| The hill | Lifted to `height` where the ground is lower, flat for `back` behind the lip (1.5 times the height, 14 m at least) and `side` to each side of the stream's middle (half the width and half the height, 5 m at least), sloping down over 1.5 times the height behind and to the sides and over 2.5 m in front, which is the cliff |
| The notch | Cut 2.5 m back into the cliff (`Fall::kNotch`), 2 m wider than the stream on each side, with walls that rise to the top over 1 m, which hide the edges of the falling stream from the sides. The floor is that of the pool |
| The bed of the stream | 0.4 m under the top, as wide as the stream, with banks 1.5 m wide, from the back of the notch back across the top, sinking over the last 5 m into a gorge 0.9 m deep at the lip |
| The pool | A bowl 1.8 m under the sea, deepest from 0.35 of `pool` out from the lip back into the notch, with a beach 0.4 m over the sea at half of `pool` and 2 m past that, and banks that rise half a metre each metre beyond and fade back into the land 22 to 32 m past the beach |
| Around it | Trees and rocks keep off the stream, the cliff and the pool |

Players walk across the top and down the slopes behind, and the pool, 1.8 m deep, stops them at
the edge, as the sea does. The client lays the stream a little over the middle of the bed, with the
edges under the banks, which the 2 m cells of the ground smooth up over them. From the back of the
notch it falls in one arc that clears the cliff, which takes 3.2 m a second at the lip or more
(`Falls::kLeaving`, `client/scenery/falls.cc`). The terrain test checks the three falls' tops, beds, gorges, notches and pools, and that
the ground more than 60 m from a lip is the same as without the fall.

The Meadows' fall drops 10 m east, from a hill on the river's west bank at (−33, −117), into a pool
that runs into the river. The Ashlands' fall drops 12 m from the flank of the volcano, 40 m out from the
middle of the cone, towards the middle of the land.

## Floating islands

A land's `sky_islands` ([The world file](world.md#fields-of-an-island)) are built by `SkyIslands`
(`common/terrain/sky_islands.h`), which `Terrain::sky()` returns for a land that has them. The
Meadows have six between 58 and 118 m over the sea, three of them in a group north-west of the town. The
largest is 132 m long and hangs at 100 m north-east of the town, where the shade stays off the squares. Wild
Griffins and Grove Stags live on it and on two of the group ([Where they live](monsters.md#where-they-live)).

    Top ______/\__,---.___      ground()
        \   |        |   /      Depth()
         \_/ \   /\_/ \_/
     Underside \/

| Part | Shape |
|---|---|
| Outline | An ellipse whose radius swings in and out by `ragged` with noise around the middle, which leaves one crossing with the edge in each direction |
| Top | `height` plus hills of noise, level inside `open`, and falling by 0.9 m over the last 3 m to the edge |
| Streams | From a spring with a pool to the edge, in a bed dug under the still water at `SkyStream::level`, with banks that keep it in |
| Rock below | A body that thins towards the edge, and three to nine spurs of different lengths, of which the longest hangs near the middle and ends at `deep` |

The tops are one height field on the land's grid of 2 m, since the islands stay apart in plan, and
`ground()` returns it as a `Terrain` with the trees and rocks of the islands. Grass, plants, trees and
rocks are placed on it by the code that places them on a land. `HasGround` says whether a point is
inside an edge, and `Walkable` is false past it and in trunks and boulders. The server and the client
work the same heights out from the numbers in the file, with noise and a sine made of additions and
multiplications (`SineOfTurn`, `common/terrain/noise.h`), as `std::sin` can differ in the last bit
from one platform to the next. A test pins the fingerprint of the heights, the trees and the rocks.

The tops are walked on as floors of storey 2 (`SkyIslands::kStorey`). `PlansOf` turns each island into a
`StoreyPlan` ([decision 70](decisions/0070-a-structure-brings-its-own-floors-and-a-land-holds-several.md)),
which the terrain adds to those of the land, with these parts.

| Part of the plan | From |
|---|---|
| Floor | A `HeightField` with the corners of `ground()` around the island, their heights and their distances to the edge. It splits the cells along the same diagonal as the ground, which gives the same height at a place, and ends where the mesh is cut |
| Trunks and boulders | Round obstacles that block a walker and leave the view open, as on the land. A boulder carries whoever jumps onto it, and a body slides off the top of a tree |
| Rock | A box per cell of 2 m from `Underside` to the bottom of the floor, which stops the camera, a shot and somebody who flies in from below |

A plan has no way in, since the ground doesn't lead there. A player who walks past the edge falls to the land
below, which `StepsOff` in `server/world/air.cc` decides from the room at the end of the step.
`Terrain::Step`, which monsters walk by, stops at the edge, because no floor lies within a step of it.
`Terrain::OnSkyIsland` says whether a position is on a top, which footsteps, loot and the snow line ask, since
the height above the sea would make an island a bare summit. As in a castle, the storey isn't saved, and a
player who logs out on an island comes back on the land below.

`SkyIslands::Top`, `Underside` and `At` give the top, the rock below and the index of the island at a
place, without a value where the sky is open. An island drifts up and down by `bob`, up to 3 m in the
game's lands, over 26 to 38 seconds. The server and the client's movement keep the islands at rest, and
the renderer moves what it draws. The renderer's copy of the terrain follows the drift (`Terrain::set_drift`), and
`SkyLand::Carry` gives a player on an island the whole offset, which fades out over 20 m for a flyer.

An island hangs too high to shelter what's under it. `Storeys::Top` and `Terrain::Top` take the height that
is asked from and leave out roofs and floors more than 30 m above it (`Storeys::kShelter`), which keeps the
rain falling and the grass soft below an island.

### Basins

Where a stream falls on dry ground, `Terrain::DigBasins` levels a place for the pool (`Basin`, `common/terrain/terrain.h`).
It runs right after the heights and before the bridges, the trees and the rocks, which all stand on the new ground.

```
  ___ land
     \.
      \  cut, 0.8 m up a meter
       \_~~~~~~~~~~~~~_______     level, 3 m around the water
          \__bed___/         `.
                               `--.___ land
                       fill, 0.55 m down a meter
```

| Part | Size |
|---|---|
| Place | 5 m out from the lip (`SkyStream::foot`), where a fall of 50 m comes down |
| Water | A radius of three quarters of the width of the stream and 0.9 m more (`PoolUnder`), which leaves room around the foot of the fall |
| Level | Halfway between the lowest bank and the middle, and at least 0.4 m over the sea |
| Bed | 0.3 m under the banks, at the corners of the grid that lie 2 m or more inside them, which a pool of 3 m may be without |

A fall over water, on the clearing, in the town or within 16 m of a road over a neck, a bridge, a landmark or a
building gets none. Trees and rocks keep 1.5 m off the water, and the middle of a camp of monsters 8.5 m (`kHomeFromAPool`). The
server and the clients dig the same basins, since the terrain is a part of both, and a test checks that the land
further away stays as it was.

## Fish

The client draws shoals of fish in the shallows (`Fish`, `client/scenery/fish.h`) from the land's
biome, the `shoals` in the [world file](world.md#biomes), which keeps them off the server and the
network. A biome without colours, as the Ashlands', has none.

| | |
|---|---|
| Homes | Spots on a 5 m grid, moved within their squares by the seed, where the water is 0.3 to 0.8 m deep, taken in an order the seed shuffles with a lean towards the middle, 12 m apart at least, up to the biome's `count` |
| A shoal | 5 to 8 fish, 0.3 to 0.42 m long, in one of the biome's colours, in a spiral round the shoal's middle |
| Swimming | About 0.5 m/s, rising and falling, towards a place within 5 m of home that is still in the shallows, each fish following a place in the shoal, 0.14 to 0.4 m under the surface |
| A player within 4.5 m | The shoal turns 6 m away at up to four times the usual pace, with the fish darting out at about 3 m/s, and closes up again over 5 s |
| Drawn | Within 45 m of the camera, 160 fish at most, ten triangles each, in one mesh refilled per frame |

## Drawing the island fast

The client cuts the island into 32-metre chunks and puts each chunk's ground and trees into one mesh,
with the trees moved into place. Per frame it draws the chunks nearer than full fog, 150 metres in the
Meadows, and inside the camera's view. A chunk is out of view when all eight corners of the box around it are
past the same side of the screen, nearer than the near plane, or past the far one.

[Frames of the client](benchmarking.md#frames-of-the-client) measures what a frame of each land takes, with
the draw calls and triangles.
