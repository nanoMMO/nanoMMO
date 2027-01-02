# The world file

`data/world.txtpb` defines the lands of a world, with their gates, their islands and what stands on
them, and the biomes they look, sound and feel like, with the schema in `common/content/world.proto`.
The world servers, the clients, the bots and the tools build each island from the world's seed and
this file, alike to the bit, which is why the file is in the clients' hash
([Client hash](content.md#client-hash)).

The file has the `species` of trees and the `decorations` that the lands use by their names
([Trees and decorations](#trees-and-decorations)), a `defaults` entry, the `continent` that joins some of
the lands ([The continent](#the-continent)), one `lands` entry per land and
one `biomes` entry per biome. The
lands are in the order of the file, which the server and the client agree on, as the server tells a
client the land by the place in that order, and the first is where new players start. A part of an island
that a land's entry leaves out, such as `trees` or `rocks`, comes whole from the defaults, so that a
land with a `trees` block sets all the tree fields. `wading`, `clearing` and
`coast.stretch` keep a value of 0 that a land writes. Lengths and heights are in metres, shares go
from 0 to 1, colours of the ground are 0xRRGGBBAA, and places are `x` east and `z` south of the
land's middle.

`ReadWorld` and `ReadContent` put the lands in `Lands()` and their gates in `Gates()`
(`common/terrain/lands.h`), and each land's biome in `BiomeOf(land)` (`common/content/world.h`), for
the code that goes by a land's place. Each program reads the content as it starts, before the first
look at a land.

## The schema

??? note "common/content/world.proto"

    ```protobuf
    --8<-- "common/content/world.proto"
    ```

## Lands and gates

| Field | Meaning |
|---|---|
| `name` | What saves, spawns, the metrics and the logs call it, and the title in the client, translated as `land` |
| `seed` | Added to the world's seed, which gives each land a different island |
| `dungeon` | A party that goes in shares a copy of the land, made at the gate, and a player without a party gets a separate one (see [Worlds and lands](worlds.md#lands)) |
| `open_s` | Of a dungeon, the seconds from the first player who goes in until it closes and puts everyone out at the gate, and 0 for one that stays open. The servers alone read it, and it stays out of the client hash |
| `battle` | The land the factions fight in, run by the world's Campus Martius server, of which a world has one |
| `biome` | The biome, by name |
| `gates` | Rings of stones at `x`, `z`, each leading `to` another land, which has a gate back. `facing` is the way that players look as they arrive, in degrees clockwise from north. Left out, it's the center of the crossing, or the way that they looked before. A gate on a crossing also takes an `inlay` and a mark ([Crossings](#crossings)) |
| `minimap` | Whether the client's minimap and map show the land, which they do unless it says `false`, as Campus Martius does, where they would give away the other side in the lobbies and on the field ([The map and the minimap](interface.md#the-map-and-the-minimap)) |

## The continent

The `continent` says which lands touch and what lies between them. A server uses it when it
[joins the lands](worlds.md#joined-lands), and each land is an island behind the gates otherwise
([Necks and seams](island.md#necks-and-seams)). All the places in it are in the world and not from the middle of
a land.

??? note "The continent in data/world.txtpb"

    ```protobuf
    --8<-- "data/world.txtpb:continent"
    ```

| Field | Unit | Meaning |
|---|---|---|
| `tiles` (`land`, `x`, `z`) | m | The lands from north to south, with the place of their middle, each 512 m south of the one before |
| `sea_floor` | m | The height of the sea floor at the seams |
| `necks` | | One strip of land between each two tiles, in their order |
| `necks.width`, `necks.height` | m | The mean width at sea level and the mean height of the top |
| `necks.north_z`, `necks.south_z` | m | Where the raised ground ends, inside of both lands |
| `necks.north`, `necks.south` | | The road from one land to the other, in the middle of the neck. The two parts meet at the seam and have a `width`, an `earth` color and a spacing of `lanterns` each, as other roads do |
| `necks.dyke` (`width`, `lowest`, `highest`, `gap`) | m | Rock along the seam, with the width at the narrowest places, the range of the crest and the width of the way through it |
| `necks.stretches` | | The ground, the grass and the trees on the way between the two lands, in the order of `at` ([From one land to the next](island.md#from-one-land-to-the-next)). A neck without them goes from one land to the other directly |
| `stretches.at` | share | Where a stretch is alone, from 0 in the northern land to 1 in the southern one |
| `stretches.trees`, `stretches.wild` | | Sizes and number of the trees, with what is left out as in the northern land, and their species |
| `stretches.soil`, `stretches.patches`, `stretches.turf` | | The colors of the ground, and the grass, as in a biome's `floor` and `turf` |

## Fields of an island

| Field | Unit | Default | Read by | Meaning |
|---|---|---|---|---|
| `wading` | m | 0.4 | terrain | how deep paths, monsters' camps, NPCs and scenery go into the sea on foot |
| `liquid` | | below | terrain | how players swim in the land's sea, and whether it burns ([Water and lava](#water-and-lava)) |
| `clearing` | m | 16 | terrain, content checks | the treeless middle, and the Campus Martius field that the bases, standards and towers stand in |
| `clearing_fade`, `clearing_flat` | m, share | 24, 0.15 | terrain | how far the gentle middle takes to give way to the land's slopes, from 4 m inside the clearing, and the share of the hills' height the middle keeps |
| `relief.height`, `relief.hills`, `relief.peaks` | m | 3, 7, 60 | terrain | the land's base height, how far the hills' noise lifts and sinks it, and how high the squared noise of the peaks lifts it |
| `relief.hill_scale`, `relief.peak_scale` | m | 90, 140 | terrain | the size of a hill and of a mountain in the noise, above 0 |
| `relief.coast_falls` | share of half the island | 0.55 | terrain | how far out the land starts sinking into the sea, over the next 0.4 |
| `relief.sea_floor` | m | −12 | terrain | the height of the sea floor, which the coast, the skerries and the volcano's foot fall to |
| `relief.beach_top` | m | 1.5 | terrain | the top of the beach, where the lowest terrace starts |
| `coast.warp` | m | 0 | terrain | how far noise pushes the coast in and out, past about 110 m |
| `coast.stretch` | ratio | 1 | terrain | longer from north-west to south-east than across |
| `coast.skerries` | m | 0 | terrain | rocks and islets off the coast |
| `ridges` | m | 0 | terrain | sharp ridges over the hills |
| `dunes` (`height`, `apart`, `facing`) | m, m, degrees | none | terrain | sand dunes in rows across a wind that blows toward `facing`, where 0 is east and 90 is south ([Dunes](island.md#dunes)) |
| `terraces` | m | 0 | terrain | level shelves this far apart |
| `ring` | m | 0 | terrain | a ridge round the middle at this distance, with gaps |
| `volcano` (`x`, `z`, `height`, `crater`) | m | none | terrain | a cone whose crater floor is under the sea |
| `lake.across`, `lake.out` | m | none | terrain | a lake this wide, the middle this far out at an angle from the seed |
| `lake.ragged` | m | 0 | terrain | how far noise bends the shore in and out, 0 for a round lake |
| `lake.beach`, `lake.bed` | m | none | terrain | the heights of the beach and the bed |
| `lake.dry` | m | none | terrain | the height low ground within about 60 m of the middle is lifted to, as grass |
| `lake.lilies` | | none | client | up to `count` lily pads from `smallest` to `largest` meters across, in patches where the lake is 0.3 to 1.5 m deep, with one of `colors` each and a flower in one of `petals` on the share `blooming` |
| `old_wood.across`, `old_wood.out` | m | none | terrain | a wood across the middle from the lake, the one place tall trees and giants grow |
| `old_wood.tall`, `old_wood.giants` | share | none | terrain | the shares of tall trees and giants, in place of the land's |
| `old_wood.wild` | weights | the land's | terrain, client | the species that grow wild in the wood, in place of the land's |
| `town.name` | text | none | client | told to a player who walks in, and left untold when empty |
| `town.radius` | m | none | terrain, server, client | the wall's distance from the middle at the four ways in, which monsters stay outside of (`Terrain::Guarded`) and camps keep 15 m from |
| `town.corners` | m | none | terrain, server, client | the radii of the corners of a square wall in the north-east, south-east, south-west and north-west, left out for a round one |
| `town.bulge` | share of radius | none | terrain | how far the wall bulges out and dips in |
| `town.bank_low`, `town.bank_rise` | m | none | terrain | the bank under the wall, low where noise is low, rising by about `bank_rise` where it is high |
| `town.way_in` | m | none | terrain, client | the width of each of the four ways in, at the quarters, which camps keep 30 m from ([Monsters](monsters.md#where-they-live)) |
| `town.palisade` | | none | client | the wall's kind, logs in bundles of `bundle`, `stake_gap` apart, leaning `lean` and fanning `fan` radians, `stake` tall |
| `town.stone_wall` | | none | client | the other kind of wall, courses of stone blocks with merlons along the top ([Town buildings](#town-buildings)) |
| `town.campfires` | places | none | client | campfires inside the wall |
| `town.paving` | | none | client | the cobbled lanes and squares, about `cobble` long a stone, in the colors `stone` and `joint` ([Streets](#streets)) |
| `town.garlands` | | none | client | strings of lights over the streets ([Streets](#streets)) |
| `town.snow` | share | 0 | client | how much of the roofs, the sills and the tops of the walls lies under snow |
| `town.buildings` | | none | terrain, client | houses, clock towers, watchtowers, wells, fountains, gatehouses, windmills, market stalls, flags, trees, automatons, street lamps and what stands about in the streets, inside the wall, which players and monsters walk round ([Town buildings](#town-buildings)) |
| `trees.tall`, `trees.giants` | share | 0.08, 0.01 | terrain | the shares of trees that grow tall and into giants, outside an old wood |
| `trees.share` | share | 1 | terrain | how many of the usual number of trees grow, such as 0.06 in the desert of the Ashlands |
| `trees.lowest`, `trees.highest` | m | 1, 11 | terrain | the heights trees grow between, above the beach and below the rock |
| `trees.size`, `trees.tall_size`, `trees.giant_size` | times a usual tree | 1.15 + 0.7, 2.1 + 0.8, 3.5 + 2.5 | terrain | `smallest` and `spread`, as a die rolls them. A tree at least `giant_size.smallest` keeps 1.5 m of room round the trunk |
| `wild` (`species`, `weight`) | weights | `broadleaf` | terrain, client | the species that grow wild on the island, picked for each tree by a separate die roll, by their `weight` out of the sum, with parts that take the place of the species' ([Trees and decorations](#trees-and-decorations)). A land without them grows the first broad-leaved tree |
| `rocks.spacing` | m | 4 | terrain | the grid squares, at most one rock in each, or 0 for no rocks |
| `rocks.out`, `rocks.boulders_out` | m | 8, 14 | terrain | how far past the clearing or the town wall rocks and boulders start |
| `rocks.chance`, `steep`, `high`, `coast`, `most` | share | 0.03, 0.35, 0.2, 0.22, 0.85 | terrain | a square's chance of a rock, and how much more it is on steep, high or coastal ground, up to `most` |
| `rocks.boulders`, `rocky_boulders` | share | 0.1, 0.25 | terrain | the share of rocks that are boulders, and how much more on rocky ground |
| `stones` (`color`, `top`, `top_share`, `foot`, `foot_share`) | colour, share | none | client | the colours `GrowRock` gives a land's rocks, boulders and campfire stones |
| `channels` | | none | terrain | channels of sea cut through the island, below |
| `pastures` | | none | client | round places where the grass grows tall, low or not at all, below |
| `roads` | | none | terrain, client | trodden ground between places, below, and bridges where it crosses a river |
| `plowed_fields` | | none | terrain, client | ground with furrows, a line across it and grass in rows, below |
| `waymarks` | | none | terrain, client | staffs in piles of stones beside a trail, below |
| `landmarks` | | none | client | what shows from afar where nobody can walk, below |
| `terminals` | | none | terrain, client | broken apparatus that stands in the wild, below |
| `crossing` | | none | terrain, server, client | a round platform outside the town with gates of the land on it, below ([Crossings](#crossings)) |
| `castle` | | none | terrain, client | a castle on a crag, with the rooms, stairs and furniture ([Castles](castles.md)) |
| `canyons` | | none | terrain, client | ways and courts cut into a plateau ([Canyons](island.md#canyons)), with `floor` and `top` as heights over the sea, the width of the walls (`cliff`), the noise of their foot (`ragged`), `ways` with a `width` that go `through` places, `courts` with a `radius` and a `dais`, a [platform](island.md#platforms-in-the-courts) in the middle, the colors of the rock (`sides`, `tops`), and the bowls of fire on the walls (`fires`), which are `apart` meters from each other at a `height` over the floor, with a `flame` of that many meters and a `color` |
| `falls` | | none | terrain, client | waterfalls of the land's sea off the cliffs of hills, below |
| `sky_islands` | | none | terrain, client | islands that hang in the sky over the land, below |

A land's `channels` are fjords and rivers ([Channels and fords](island.md#channels-and-fords)). A
channel sets all the numbers, as protobuf reads one left out as 0, and a channel's numbers are
the same for each seed.

| Field | Unit | Meaning |
|---|---|---|
| `narrowest`, `widest` | m | how far the bed reaches either side of the channel's middle at the head, and 160 m along from there |
| `banks` | m | how far past the bed the banks take to rise to the land, above 0 |
| `bed` | m | the height of the bed, below the sea |
| `route` | places | the line the channel follows from the head, which is the first place, or none for a fjord that the seed winds in from the coast to the head 70 m from the middle, about evenly round the island with the land's other fjords |
| `ford` | m | the depth under the sea that the bed rises to where the town's four ways in, continued out across the island, cross the channel, or 0 for none, in a land with a town |

A land's `terminals` are frames of dark metal about 1.8 m high around a pane of black glass, cracked
across, with thick cords that go into the ground. They are solid and stay off the minimap. The
client calls one a "Standing glass", and the F key, a click or a tap from up to 4 m away shows the world as
wires for ten seconds ([The standing glass](frame.md#the-standing-glass)).

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | where it stands, outside the town |
| `facing` | degrees | the way the pane faces, clockwise from north |
| `seed` | | picks one of three shapes by the remainder by 3 (a slab, a desk or two posts), the cracks, the missing panels and the cords |
| `lean` | degrees | how far it leans to the right, from −25 to 25 |
| `sunk` | m | how much of it is in the ground, from 0 to 0.8 |
| `cover` | | what has settled or grown on it, `COVER_MOSS`, `COVER_IVY`, `COVER_ASH`, `COVER_SNOW` or `COVER_DUST` |

A land's `falls` are waterfalls of the sea there, water, lava or ooze as the biome has it
([Falls](island.md#falls)). A fall sets all the numbers.

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | the middle of the lip |
| `facing` | degrees | the way it falls, clockwise from north, as a compass reads them |
| `height` | m | how high the lip is over the sea, which the hill is lifted to where the ground is lower |
| `width` | m | how wide the falling stream is |
| `pool` | m | how far across the pool at the foot is, from the cliff out, wider than the stream |

A land's `sky_islands` hang over it ([Floating islands](island.md#floating-islands)). Their shape
comes from the numbers and the `seed` of their entry, which keeps it the same in worlds of
different seeds. A field that is left out is 0, apart from `wide`.

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | the middle of the island over the land |
| `height` | m | the mean height of the top over the sea |
| `across`, `wide` | m, share | the length of the island along `facing`, and the width as a share of that, which is 1 when left out |
| `facing` | degrees | the direction of the length, clockwise from north |
| `deep` | m | from the top down to the lowest tip of the rock |
| `ragged` | share | how far the outline swings in and out, as a share of the radius |
| `hills` | m | how high the hills on top are |
| `open` | m | the diameter of a level circle in the middle that is kept free of trees and rocks, for a building |
| `trees`, `rocks` | share | the chance of a tree or a rock on a square of 4 m |
| `bob` | m | how far the island moves up and down, which the client draws and the server leaves out |
| `seed` | | picks the outline, the hills, the trees and the rock below |
| `falls` (`facing`, `width`) | degrees, m | waterfalls over the edge on that side, from a spring on top |

### Water and lava

A land's `liquid` says how players move in the sea, rivers and lakes ([Swimming](movement.md#swimming)). A
land that leaves it out swims by the defaults, and one that writes it sets all the fields.

| Field | Unit | Default | Ashlands | Meaning |
|---|---|---|---|---|
| `floats` | m | 1.3 | 1.3 | the depth of the soles at which a player swims, about chest height, over `wading` |
| `pace` | share | 0.7 | 0.35 | the speed of a swim as a share of walking and running, up to 1. Wading slows down to it in proportion to the depth |
| `dive`, `rise` | m/s | 1.2, 1.4 | 0.6, 0.7 | the vertical speeds with the keys held |
| `buoyancy` | m/s | 0.4 | 0.4 | the speed up without them |
| `current.strongest` | share of the fastest swim | 1.25 | 1.25 | the speed of the current at the edge of the land, over 1 |
| `current.from` | m | 40 | 40 | how far inside the edge the current starts |
| `burn.afloat`, `burn.dived` | share of full health a second | none | 0.12, 0.24 | the damage of lava at the surface and to a diver. A liquid with a `burn` is lava |
| `burn.lasts` | s | none | 3 | how long the burn goes on after the player leaves |

### Jumps

A land's `jump` says how high players jump there and how they fall ([Jumping](movement.md#jumping)). A land
that leaves it out jumps by the defaults, and one that writes it sets all the fields.

| Field | Unit | Default | Meaning |
|---|---|---|---|
| `height` | m | 1.15 | how high the soles get with the key held, up to 2, which stays under the parapets and walls |
| `rising`, `falling` | m/s2 | 16, 21.6 | the pull down on the way up and on the way down |
| `let_go` | share | 3 | multiplies `rising` once the key is up, which makes a tap a low jump, at least 1 |
| `fastest_fall` | m/s | 18 | the speed a fall stops growing at |
| `steering`, `coasting` | m/s2 | 12, 3 | how fast the keys change the speed over the ground in the air, and how fast it drops without them |
| `early`, `late` | s | 0.12, 0.1 | how long before a landing a press counts, and how long after a step off an edge |

### Dashes

A land's `dash` says how far players dash there ([Dashing](movement.md#dashing)). It takes the defaults as a
whole, as `jump` does.

| Field | Unit | Default | Meaning |
|---|---|---|---|
| `distance` | m | 5.1 | the way over open ground, on top of the walk of the same time |
| `lasts` | s | 0.22 | how long it takes, with a start at twice the mean speed, up to 50 m/s |
| `cooldown` | s | 3 | the time from the start of a dash to the next one, at least `lasts` |

The clients draw moves over 60 m/s as a leap from place to place, which is where the limit of 50 m/s comes from.

### Flight

A land's `ceiling` is the highest level of a mount with wings over the sea in meters, 140 in the Meadows and in
Candlemere and 90 in the Ashlands ([Flying](pets-and-mounts.md#flying)). Wings don't open in a land without one, such
as Campus Martius. The land's `flight` has the rest, with the same defaults for all lands.

| Field | Unit | Default | Meaning |
|---|---|---|---|
| `steering`, `coasting` | m/s2 | 14, 7 | how fast the keys change the speed over the ground, and how fast it drops without them |
| `lifting` | m/s2 | 16 | how fast the speed up or down changes |
| `clearance` | m | 1 | the least height over the ground without V, and over what a mount can't land on |
| `lift` | m/s | 12 | the fastest that a rider below the least height is carried up |
| `thins` | m | 14 | the distance below the `ceiling` over which the climb fades out |
| `over_town` | m | 4 | the least height over the town, above the highest roof |
| `town_slope` | m | 20 | the distance outside the town's wall over which the least height rises to that |
| `wades` | m | 0.5 | the deepest water that a mount with wings takes off from |
| `settle` | m/s | 8 | the fastest that a rider over the `ceiling` sinks, which happens where it falls on the way to [another land](island.md#one-world-for-joined-lands) |
| `rest` | s | 30 | the time on the ground in which a tired mount recovers |

## An example

The Ashlands are a desert of dunes under a volcano whose crater holds lava. Paths and camps are kept
out of the sea (`wading: 0`), which burns (`liquid`), and the rocks are black glass, red at the foot. The
hills are low under the dunes (`relief`), and few trees stand, all of them charred (`trees`, `wild`). The
rocks and the clearing come from the defaults.

```protobuf
--8<-- "data/world.txtpb:ashlands"
```

## Town buildings

A town's wall is a `palisade` or a `stone_wall`, and the `buildings` stand inside it, each at `x`,
`z` with the front facing `facing` degrees clockwise from north, as a compass reads them, and of one
kind, written as the kind's block, such as `house {}`. The client draws each from a few numbers and
colours ([Buildings](buildings.md#buildings)), and a number a building leaves out comes from the
first building of that kind, as an item's sword does. Colours are 0xRRGGBBAA and lengths are in
metres.

```protobuf
buildings {
  x: 12.3 z: 6.8
  facing: 270
  house { width: 4.4 depth: 3.6 timbered: false hipped: true roof: 0x5A6470FF }
}
```

`ShapeOf` gives the terrain each building's footprint (`IslandShape::buildings`), a circle for a
watchtower, a well, a fountain, a windmill, a flag's pole, a lamp's post, a heap of barrels, crates or sacks, and a tree,
under the tips of a fir's lowest boughs or round a broad-leaved tree's trunk. A stall, a cart, a bench and the
like block a rectangle, and a gatehouse the two towers with the passage open. A house blocks the walls and the
bay of the shop window (`FrontOf`), and players enter it by the door, while a house or a clock tower with a `passage`
blocks the two piers beside the arch, which players walk through. `Terrain::Walkable` turns players away within 0.3 m of
a footprint (`Terrain::kBuildingRoom`), so that the server, the client's prediction, the paths that
walks follow and the monsters' camps all go round them as they do round a tree. A gatehouse at one
of the town's ways in stands where the wall crosses the way (`Terrain::WayIn`), facing out, with a
passage as wide as the way, and the wall, of either kind, stops inside the towers (`WallStops`).

| Kind | Field | Default | Meaning |
|---|---|---|---|
| `stone_wall` | `height`, `thickness` | 2.6, 1 | how tall it stands to the walkway, without the merlons, and how thick it is |
| | `course`, `block` | 0.42, 0.85 | how tall a course of blocks is and about how long a block is, on average |
| | `uneven`, `worn` | 0.7, 0.4 | how much the courses and the blocks differ, from 0 for equal blocks to 1, and how much of the wall is damaged, from 0 to 1, which chips corners, drops blocks and courses and breaks merlons |
| | `batter`, `footing` | 0.2, 0.6 | how much thicker the foot is than the top, and how tall the boulders along the foot are, or 0 for none |
| | `repairs`, `buttresses`, `drains` | 24, 26, 30 | the mean distances along the wall between areas repaired in `brick` or in small pale stones, between buttresses and between the spouts that drain the walkway, or 0 for none |
| | `merlon`, `merlon_length`, `crenel` | 0.6, 0.8, 0.55 | how tall the merlons along the outer side of the top are, or 0 for a flat top, how long each is, and the gaps between them |
| | `piers` | 0.9 | how much taller than the wall a square pier at each side of a way in stands, or 0 for none |
| | `stone`, `mortar`, `moss`, `moss_share` | grey, dark grey, green, 0.2 | the blocks' colour, each a little lighter or darker, the mortar between them, and the moss that climbs about `moss_share` of the foot and lies on the ledges over it |
| | `brick`, `tufts`, `seed` | red-brown, 0.6, 4343 | the color of the brick repairs, the small plants in the joints per meter of wall, and what the wall's irregularities are rolled from |
| | `creeper` | none | the ivy that climbs the wall, in the fields below, which a wall without the block goes without |
| | `creeper.share`, `creeper.height` | 0.5, 3 | the share of the wall's length it covers, half as much on the inside, and the height of most of it, while a few old plants reach the top and hang over it |
| | `creeper.leaf`, `creeper.density` | 0.17, 60 | the length of a leaf and the leaves per square meter |
| | `creeper.leaves`, `creeper.stem` | three greens, brown | the colors of the leaves, from those in the shade to those in the sun, and of the stems |
| | `verges` | none | rows of the biome's plants along the foot, each a `plant` by name and the mean `spacing` between two of them |
| `tower` | `height`, `radius`, `taper` | 7, 1.8, 0.12 | a round watchtower's shaft to the parapet, the radius at the foot, and how much narrower it is at the top |
| | `sides`, `slits`, `merlons` | 10, 4, 10 | the sides round, from 5 to 32, the arrow slits up the shaft, and the merlons round the parapet, 0 for a plain parapet |
| | `roof`, `overhang` | 2.6, 0.45 | how tall the cone of a roof on four posts over the parapet is, 0 for an open top, and how far the eaves reach out |
| | `stone`, `roof_color`, `wood`, `pennant` | grey, red, brown, gold | the colours, and the pennant's, 0 for none |
| `house` | `width`, `depth`, `height` | 5, 4.4, 2.5 | the width of the front, the depth and the height of a storey |
| | `storeys`, `jetty` | 2, 0.32 | the storeys, from 1 to 4, and how far each over the ground floor juts out past the one under it, on carved brackets |
| | `pitch`, `overhang`, `hipped`, `gabled` | 54, 0.45, false, false | the pitch of the roof in degrees, from 10 to 70, how far it reaches past the walls, whether it slopes down to all four sides, and whether a gable faces the street with the ridge running back from it |
| | `sweep`, `sag` | 0.5, 0.26 | how far the eaves sweep out, from 0 for a straight slope to 1, and how far the middle of the ridge hangs down |
| | `crooked`, `seed` | 0.8, 0 | how far the house leans, bends and twists as it rises, from 0 to 1.5, and what the lean, the timbers, the side with the door and the other quirks roll from, 0 for the place of the house |
| | `timbered`, `windows` | true, 2 | timbers over the walls of the upper floors in one of six patterns, or plaster with quoins, and the windows on the front of a floor, as many on the back and one on each end |
| | `dormers`, `oriel`, `turret` | 0, false, false | the windows under little roofs on each long slope of the roof, from 0 to 4, a bay window that hangs from the first floor, and a round corner room under a pointed roof |
| | `shopfront`, `sign` | false, `TRADE_NONE` | a bay of small panes beside the door, and the shape on the board that hangs over the street, a sword, a potion, a boot, a loaf, a fish, a book, a tankard, a sack or a hammer |
| | `passage` | 0 | the width of an arch through the ground floor in place of a door, for a house with a floor over it |
| | `chimneys`, `chimney` | 1, 1.3 | the stacks, from 0 to 4, and how far they rise past the ridge |
| | `stone`, `flowers` | gray, 0 | the stones of the ground floor, 0 for walls as those over it, and the flowers in the window boxes, 0 for no boxes |
| | `walls`, `beams`, `roof`, `door`, `glass`, `smoke` | cream, dark brown, red-brown, brown, dark blue, pale grey | the colours, the beams' being the quoins' on a stone house, the windows' by day, which are lit from inside at night, and the chimney's smoke, 0 for none |
| `clock_tower` | `width`, `depth`, `height`, `spire` | 5.4, 4.6, 13, 10.5 | a tower with a clock on each side, whose hands tell the land's time of day, the height to the eaves and the spire's from there to the tip |
| | `passage`, `crooked` | 3.2, 0.6 | the width of the arch through it, 0 for none, and how far it leans |
| | `stone`, `walls`, `beams`, `roof`, `face`, `hands` | | the colors |
| `lamp` | `height`, `reach` | 3, 8 | a lantern on a post, which lights up at dusk, and how far the light falls |
| | `iron`, `glass` | dark gray, amber | the colors |
| `prop` | `kind` | `BARRELS` | `BARRELS`, `CRATES` or `SACKS` in a heap, a `CART`, a `BENCH`, a `NOTICE_BOARD`, a `WOODPILE` or a `PLANTER` |
| | `count`, `wood`, `color` | 3, brown, by kind | how many barrels, crates or sacks, from 1 to 6, the wood, and the color of the goods, the flowers or the roof |
| `well` | `radius`, `height`, `roof` | 0.9, 0.8, 2.3 | the ring of stones, the height, and how high the ridge of the roof on two posts is over it, 0 for no roof, posts or winch |
| | `stone`, `roof_color`, `wood`, `water`, `bucket` | | the colours |
| `fountain` | `radius`, `rim` | 3.6, 0.5 | the basin to the outside of the rim, and the rim's height, low enough to sit on |
| | `bowls` | 1.7 at 1.75, 0.9 at 2.9 | the bowls over the basin, from the lowest up, up to 4, by `radius` and `height` of the lip, each less than 0.8 times as wide as what the water falls into and over 0.4 m higher |
| | `ornament` | `HERON` | a bronze heron with a lantern in the beak on top, lit at night, or `NONE` |
| | `coins`, `moss_share` | 60, 0.5 | the coins on the bottom, up to 200, and how much moss grows on the stones, from 0 to 1 |
| | `stone`, `moss`, `tiles`, `metal` | | the colors, the tiles' being the bottom of the basin seen through the water |
| `automaton` | `name` | | a clockwork figure of `automatons.txtpb` ([Automatons](#automatons)) |
| | `lift` | 0 | the height of the feet above the ground, where one above 0 hangs on a wall and has no footprint |
| | `across`, `deep` | 1.6, 0 | the footprint, a circle without `deep` |
| | `chair` | none | a place to sit `ahead` of the figure, facing it, with the seat at `height` ([Sitting down](movement.md#sitting-down)) |
| `gatehouse` | `way` | `NONE` | `NORTH`, `EAST`, `SOUTH` or `WEST` for one of the town's ways in, or `NONE` to stand at the place of the building, as an arch over a street |
| | `span`, `height`, `arch` | 3.5, 5.2, 3.4 | the passage's width away from a way in, the towers' height, and the arch's height at the top, lower than the towers |
| | `tower`, `depth`, `roof` | 2.4, 3.2, 2.2 | each tower's width, the depth from front to back, and the pyramid roofs on the towers, 0 for merlons |
| | `stone`, `roof_color`, `portcullis`, `pennant` | | the colours, the portcullis 0 for none, and the pennants on the roofs, 0 for none |
| `windmill` | `height`, `radius`, `taper`, `sides` | 7, 2.2, 0.35, 8 | the tower to the cap, the radius at the foot, how much narrower it is at the top, and the sides round |
| | `sails`, `sail_length`, `sail_width`, `turns` | 4, 5, 1.1, 8 | the sails, from 2 to 8, their size, and how many turns they make in a minute in a light wind |
| | `body`, `cap`, `wood`, `cloth` | white, brown, brown, cream | the colours |
| `stall` | `width`, `depth`, `height`, `stripes` | 2.8, 1.8, 2.4, 6 | the market stall's size, the height of the awning at the front, and the stripes on it |
| | `awning`, `stripe`, `wood`, `goods` | red, cream, brown, red, green and orange | the colours, and the goods in the crates, a crate for each colour, up to 16 |
| `flag` | `height`, `fly`, `drop`, `tails`, `emblem` | 6, 1.6, 0.9, 2, none | the pole's height, how far the cloth flies and hangs, and how many tails the end is cut into, from 1 to 8. With the `emblem` of a faction, the flag hangs from a bar in the color `cloth`, `drop` long |
| | `cloth`, `band`, `pole` | blue, gold, brown | the colours, the band along the cloth's edges 0 for none |
| `tree` | `species`, `fir`, `broadleaf` | | a tree of one of the world's species, by name, in the shape of the species with the parts that `fir` or `broadleaf` gives in their place ([Trees and decorations](#trees-and-decorations)) |

The ground floor of a house is a room (`HouseRoom` in `common/terrain/house_rooms.h`) where it leaves 2.4 m or more
between the walls and the door is as high as a player. `PlanOf` turns the room into a `StoreyPlan`, as a bridge and
a castle have one ([Storeys](castles.md#storeys)), with a floor of storey 1, four walls 16 cm thick with a doorway about
1 m wide, and steps that slope down to the ground. A body keeps 0.3 m from the walls inside as it does
outside. The footprint of such a house is `hollow`, which turns away a walk over the ground and leaves the way
through the door to the storeys. The walls stand upright and square there, while the drawn ones lean by a few
centimeters at the height of a player.

`Route` finds the way into a room and out again. The spots that NPCs and monsters are placed on and the
wanderings of the monsters keep to the ground outside, and a monster can follow a player it hunts through a door.
Rain and snow end on the roof, for which the plan has a cover at the ceiling and another at the top of the house.

A building of any kind can wear `decorations`, a star on the top, presents round the foot, and on a
fir the lights and baubles ([Trees and decorations](#trees-and-decorations)).

The Meadows town is a village of 44 houses inside an old wall with ivy and moss on it. The wall is a square with
rounded corners of 17 to 26 m, which is 39 m from the middle at the ways in and up to 51 m at a corner. The high street comes in from the south, bends between two rows of shops and
opens on a cobbled square 34 m across, where players start by a fountain with two bowls and a bronze heron. The
arch under the clock tower ends the view across the square and leads out to the north, and the tower's star shows
the way back from the woods. A fir with fairy lights, baubles, a gold star and presents fills the northwest corner.
The merchant stands behind the market stall, the healer by the apothecary, the trainer by the armory,
the storyteller by the bookshop and the heralds by their hall, all facing the square. A ring of narrow lanes runs
behind the houses, past a small court with a well and a second row of houses by the wall, and one of the lanes goes
under a house with a passage. Four back lanes lead through the corners of the town. Five clockwork figures stand about the square ([Automatons](#automatons)). The square
stays open for a hundred players and more, which a test counts, as it checks the way on foot to each NPC, gate, campfire and door
from the middle and from each way in.

```protobuf
buildings {
  x: -8.6 z: -13.6
  facing: 150
  house {
    width: 6.6 depth: 5 storeys: 3 gabled: true oriel: true dormers: 2
    seed: 11 crooked: 1.3 pitch: 57 sign: TRADE_TANKARD
  }
}
buildings { x: -5.2 z: -9.2 lamp {} }
buildings {
  x: -7.4 z: -7.6
  facing: 140
  prop { kind: NOTICE_BOARD }
}
```

### Automatons

An automaton is a clockwork figure that repeats a program, such as a violinist or a street sweeper.
[data/automatons.txtpb](../data/automatons.txtpb) (`common/content/automatons.proto`) has the figures. A town places
them as buildings of the kind `automaton`, and a castle as fittings of the kind `AUTOMATON`
([The schema](castles.md#the-schema)). The client alone draws and plays them
([Clockwork figures](buildings.md#clockwork-figures)), while their footprints are in the terrain as those of other
buildings and fittings are. Players don't fight or talk to them, and can sit down across from the chess player
([Sitting down](movement.md#sitting-down)).

```protobuf
--8<-- "data/automatons.txtpb:sweeper"
```

| Field | Unit | Meaning |
|---|---|---|
| `scale` | | the figure's size as a multiple of the rig's, 0 for 1 |
| `joints` | m | joints added to the players' rig, such as a key in the back or a violin, each on a `parent` listed earlier, or on the ground without one |
| `body` | | a body of the monsters file on the players' rig, such as the skeleton's, drawn under the pieces |
| `sets`, `pieces` | | the shared sets of pieces it has, and the pieces for this one alone |
| `spins` | turns | joints that turn at a steady rate `per_minute` while the clockwork runs, or `per_day` of the game, as the hands of a clock do |
| `moves` | | moves in the schema of a skill's `move`, with `turns` of joints and `tracks` that hold a hand or a foot on a joint |
| `acts` | ms | the program, each act playing `moves` at once for `ms`, or for the length of the longest move |
| `acts.starts`, `acts.ends` | rate | the speed of the clockwork at the start and at the end of an act, 1 when left out, which winds a figure down and lets it stand still at 0 |
| `acts.blend_ms` | ms | the cross-fade from the act before |
| `acts.sound` | | a loop that starts and stops with the act ([Loops at a place](sound.md#loops-at-a-place)) |
| `ticks`, `snap` | per second, share | the steps the clockwork moves in, and the part of a step in which it moves, 0 `ticks` for smooth motion |
| `stand` | | height of the plinth or box it stands on, as a multiple of the scale, up to 3 |
| `hourly` | | plays the acts once at each full hour of the game, and rests at the end of the last one between |

A piece is rigid and moves with one `joint`. It is a `TURNED` shape with rings of `radii`, a `BALL`, a `BOX`, a `GEAR` with
`teeth`, a `PLATE` cut to an `outline` or a `BOWL`, which is a turned shape cut in half and built of ribs, in the frame of
the rig's T-pose, with `worn` for how much the brightness differs from face to face. A `mirrored` piece or joint gets a copy on the right.

| Figure | Where | Program |
|---|---|---|
| `violinist` | on a stone pedestal by the fountain, 1.9 m over the square | the waltz twice, a wind-down, 13 s of rest |
| `dancer` | on a musical box, on a pedestal as high across from the violinist | turns in step with the violinist's program |
| `sweeper` | at the end of the high street | sweeps, leans on the broom, sweeps slower and stops |
| `chess player` | at a table with an empty chair by the clockmaker's house | plays a pawn, waits, takes the move back, ponders, dozes off |
| `hour keeper` | in a clock on the clockmaker's house | comes out at each full hour, bows and waves |
| `bard` | on a keg in the great court of Candlemere's castle | the lullaby twice, a bow, a look round the court |

The violinist's moves follow the notes of the tune, which has 32 bars of 3/4 at 66 beats a minute and holds a note
longer in bars 15 and 31. The bow changes direction with the slurs and the angle with the string, the left hand
moves up the neck for the high notes, and the body stands still while a note is held.

![The bard in the great court of Candlemere's castle, playing the lute](screens/castle-bard.webp)

The bard is a skeleton in a hat and a short cape, and the lute has a ribbed bowl, a rose, frets and a peg box that bends
back. The quill in the right hand crosses the strings on each eighth of the lullaby that has a note, down on the odd ones and
up on the even ones, and the left hand goes to the frets that each half bar needs.

`CheckAutomatons` refuses a figure without a name or acts, one with the name of another, a piece, a spin or a joint on a
joint that isn't there or comes later in the file, a piece without a size, an act with a move the figure doesn't have, of
no length or faster than 4 times the clockwork's speed, a `stand` outside 0 to 3, and a town or a castle that places a
figure the file doesn't have. `CheckContent` refuses a `body` that the monsters file doesn't have on the players' rig.

### Streets

The client alone reads a town's `paving` and `garlands`, which leave where players walk as it is.

```protobuf
paving {
  cobble: 0.36
  stone: 0x9A948AFF
  joint: 0x6E685EFF
  squares { x: 0 z: 1.5 across: 23.6 }
  lanes { width: 4.4 route { x: 0 z: -32 } route { x: 0 z: -9 } }
}
garlands {
  from { x: -1.6 z: 15.6 } to { x: 6.4 z: 15.4 }
  height: 5 sag: 1.1 bulbs: 18 colors: [0xFFB347FF, 0x7FB6FFFF]
}
```

| Kind | Field | Meaning |
|---|---|---|
| `paving` | `cobble`, `stone`, `joint` | about how long a cobble is, from 0.2 m, the color and the color between the cobbles |
| | `squares` | round places `across` meters wide, paved in rings round `x`, `z` |
| | `lanes` | streets `width` meters wide along a `route` of two places or more, whose bends are rounded, and which thin out over 8 m past an end in the open |
| `garlands` | `from`, `to`, `height`, `sag` | the two ends of a string of lights, their height over the ground, and how far the middle hangs under them, which has to leave 2.5 m for a rider |
| | `bulbs`, `colors` | the bulbs, from 1 to 60, in their colors in turn, from 1 to 16 |

## Crossings

A land can gather the gates on a `crossing`, a round platform of worn stone on a knoll outside the town. The
Meadows have theirs at (58, 43), 72 m south-east of the middle, called The Tapers after the tall stones with fires
on top that stand round the edge. A road with lanterns leads there from the town's east way in.

![The Tapers, a platform of worn stone with the gates to the Crypt, the Ashlands and Candlemere](screens/gates.webp)

| Field | Unit | Meaning |
|---|---|---|
| `name` | text | told to a player who walks up to it and written on the map, translated as `crossing` |
| `x`, `z` | m | the center |
| `facing` | degrees | the side of the way in, clockwise from north, where no gate or taper stands |
| `across` | m | the diameter of the platform, without the 1.8 m of steps round it (`kCrossingSteps`) |
| `height` | m | how high the platform is above the sea, 0.5 m over the ground at the foot of the steps (`kCrossingRise`) |
| `slope` | m | how far the knoll takes to fall to the land around it |
| `seed` | | the sizes and places of the tapers, and the stones and plants of the paving |
| `stone`, `joint`, `moss` | color | the paving, what lies between the stones, and what grows there |
| `tapers` (`count`, `height`, `stone`, `flame`) | m, color | standing stones spread over the edge between the gates and the way in, `smallest` to `smallest` plus `spread` tall |
| `signposts` (`x`, `z`, `facing`, `wood`) | m, degrees, color | posts beside the roads, with an arm that points to `facing` |

The magic of a gate within the platform hangs over the paving, which takes the place of the steps and pillars
that gates have elsewhere. The `inlay` colors the paving from the center to the gate, and one of three marks behind
it shows something of the land it leads to.

| Mark | What it is | Fields |
|---|---|---|
| `basalt` | columns of basalt, of which the lower ones have molten tops | `sides`, `tops`, `embers`, `height` |
| `ruin` | a broken wall round a pointed arch, with a lantern of cold light in it | `stone`, `moss`, `light`, `height` |
| `banners` | an outcrop with three banners on poles | `stone`, `wood`, `cloth`, `band`, `height` |

- `PadsOf` (`common/content/crossing.h`) gives the terrain the knoll and the platform as pads, and `FootprintsOf`
  the tapers, the posts and the marks, which players walk round as they do round a building.
- Monsters stay off the platform and 4.8 m round it, and their camps too (`Terrain::Guarded`), as they do in a town.
- Players who arrive through a gate of a crossing come out facing the center (`ArrivalYaw`), 3 m in from the gate,
  and the camera turns behind them. It does so at a gate with a `facing` as well, such as the one of Candlemere, which
  has the bridge and the castle in view.
- `TapersOf` spreads the tapers by the angles that are left between the gates and the way in, in proportion to the
  room in each gap, which lets a crossing with other gates use the same numbers.
- The place of The Tapers fits the usual seed, 1. The lake turns round the middle with the seed
  (`NANOMMO_WORLD_SEED`), and with seed 2 it overlaps the platform.

## Trees and decorations

The world's `species` are the kinds of trees, each with a `name` and a shape, a `fir` or a
`broadleaf`, which towns plant as buildings (`tree { species: "fir" }`) and lands grow wild
(`wild { species: "fir" weight: 1 }`), each by name. A tree or a wild one can give parts
of a shape, which take the place of the species', such as `fir { height: 3 }` for a
smaller fir, and a part neither gives comes from the first fir or broad-leaved tree. A wild tree's
numbers are for a tree of the usual size, which the size of the tree multiplies, and the land's biome
multiplies the colours. `LandOf` fills each land's trees, wild ones and buildings' decorations in
from the names, so that the terrain, the server and the client read the filled ones.

| Shape | Field | Default | Meaning |
|---|---|---|---|
| `fir` | `height`, `radius` | 6.5, 2.2 | the height to the top, and how far the lowest boughs reach, while players walk under their tips, to three quarters of the radius |
| | `tiers`, `boughs` | 5, 9 | the tiers of boughs, from 2 to 12, each narrower than the one under it, and the boughs round each tier, from 4 to 16 |
| | `bare` | 0.7 | how high the tips of the lowest boughs are over the foot, on the bare trunk, below the height. A wild fir whose lowest boughs would hang under 10 m stands higher on a longer bare trunk, out of the camera's view of a player, as a broad-leaved tree's leaves do |
| | `needles`, `trunk` | dark green, brown | the colours |
| | `bark` | `SCALED` | the pattern of the trunk, `GROOVED`, `SCALED`, `BANDED` or `CHARRED` ([Bark](scenery.md#bark)) |
| `broadleaf` | `height` | 5 | how tall a planted one is, or a wild one of the usual size, before it grows to lift the leaves over 10 m ([The island](island.md)) |
| | `crown` | `CLOUDS` | the shape of the crown, below |
| | `trunk`, `bark` | brown, `GROOVED` | the color and the pattern of the bark, such as `trunk: 0xE4DFD2FF bark: BANDED` for a birch |
| | `leaves` | greens, a few in autumn colors | the colors of the parts of the crown in turn, from 1 to 16 |
| | `leafless` | false | leaves out the leaves, as on the charred trees of the Ashlands |

| `crown` | Shape | Species |
|---|---|---|
| `CLOUDS` | Flat clumps at the ends of long boughs, with the sky between them | `broadleaf` |
| `DOME` | One wide, rounded mass on a short, stout trunk | `oak`, `maple` |
| `COLUMN` | A tall, narrow crown along the trunk, more than twice as tall as it reaches out | `poplar` |
| `SPRAYS` | Many small, hanging clumps on thin boughs | `birch` |

![A river of the Meadows with oaks, birches and a poplar on the banks and red maples behind them](screens/tree-crowns.webp)

The world's `decorations` are what buildings and trees wear, each with a `name` and a kind. A
building wears one by name, with the parts it gives in their place, as
`decorations { name: "gold star" star { size: 0.8 } }` does, or describes one without a name, and a
part neither gives comes from the first decoration of that kind. A building wears one of each kind
at most, and lights and baubles hang on a fir alone. Colors that it gives, such as a list of
`colors`, take the place of all of the named one's.

| Kind | Field | Default | Meaning |
|---|---|---|---|
| `star` | `color`, `size` | gold, 0.5 | a star of five points on the top, `size` from the middle to the points, which glows steadily, more brightly at night. A building's top is the highest of the faces over the middle, such as a pennant's pole on a watchtower's roof |
| `lights` | `bulbs`, `colors` | 2, red, gold, blue, green and pink | strings of bulbs along a fir's boughs, from 1 to 4 a bough, from the top out to each tip, which glow and twinkle, more brightly at night, in their colors in turn, from 1 to 16. A fir that wears them casts a warm light round it at night |
| `baubles` | `size`, `colors` | 0.12, red, gold and silver | baubles hung under the tips of alternate boughs of a fir, in their colors in turn, from 1 to 16 |
| `presents` | `count`, `paper`, `ribbon` | 5, red, green, blue and cream, gold | presents round the foot, under a fir's lowest boughs or out past a building's walls, from 1 to 12, wrapped in the papers in turn, from 1 to 16, each tied with a ribbon and a bow |

The Meadows mix six species, by these weights. The other lands grow the defaults' broad-leaved trees.

| | `broadleaf` | `oak` | `birch` | `poplar` | `maple` | `fir` |
|---|---|---|---|---|---|---|
| The Meadows | 4 | 5 | 4 | 2 | 1 | 2 |
| Their old wood | | 3 | 1 | | | 4 |
| Candlemere | 1 | 1 | 2 | | | 8 |

A land's `pastures` override the patches that the biome's `turf` grows in
([Grass](scenery.md#grass)). A later pasture lies over an earlier one, although it can't grow grass
back where an earlier one is bare. The client hash leaves them out, since the client alone draws grass.

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | the middle |
| `across` | m | how wide it is, with a ragged edge over the last 3 m |
| `grass` | | `BARE` for none, `LOW` for short grass or `TALL` for tall |

A land's `roads` are trodden ground that the grass and the plants keep off
([Undergrowth](scenery.md#undergrowth)). Apart from their bridges they change how the ground looks and
leave the height and the walking alone. Their places fit the island of the usual seed, 1, whose trunks
and boulders they go round, which a test checks.

| Field | Unit | Meaning |
|---|---|---|
| `width` | m | how wide it is, with a ragged edge |
| `earth` | color | the color of the ground on it |
| `through` | places | where it bends, two or more, joined by a smooth curve |
| `lanterns` | m | how far apart lanterns on posts stand beside it, on alternate sides, or 0 for none. They light up at night |
| `bridge` | | a footbridge at each place where the road crosses a channel with a `route`, below |

A road's `bridge` lies where the road's curve crosses the line of the channel (`BridgesOf` in
`common/content/roads.h`), which moves the bridge along when the road or the river moves. The deck is the
straight line between two points of the road, one half a length before the crossing and the other half a
length after it. The road has to run straight there to within a meter. [Bridges](island.md#bridges)
describes what the terrain makes of it.

| Field | Unit | Meaning |
|---|---|---|
| `width` | m | between the rails, 1.6 at least |
| `rise` | m | how far the middle is over the line between the ends |
| `style` | | `ARCH`, or `RAMPS` for a slope up, a level middle and a slope down |
| `length` | m | from 6 to 48, or 0 for twice the channel's `widest` and seven tenths of the `banks` |
| `wood` | color | the color of the wood, or 0 for a plain brown |
| `lanterns` | | whether a lantern hangs from a post at each end |

A land's `plowed_fields` have furrows that end at a straight line, with plants in rows past it and a plow beside
the middle ([Plowed fields](scenery.md#plowed-fields)). Quests and films place things by the middle of the line,
which stays free. The plow is solid, and trees and boulders keep off a circle around the whole field
(`GroundOf` in `common/content/plowed_fields.h`). The ground keeps the same height, which lets a field lie across a
gentle slope.

```
  rows      . . . . . . . .
            . . . . . . . .
  x, z  ->  -------*-------   line
  furrows   | | | | | | | |   the plow came up from here
            | | | | | | | |
```

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | the middle of the line |
| `facing` | degrees | the way that the plow went, clockwise from north |
| `across` | m | the width of the field |
| `furrows`, `rows` | m | the lengths of the plowed part and of the rows |
| `furrow` | m | from one furrow to the next, 0.3 at least |
| `soil`, `wood` | color | the colors of the turned earth and of the plow |
| `plant`, `spacing` | name, m | one of the biome's plants, which stands in squares of `spacing`, 0.2 at least |

A land's `waymarks` are what a quest means by a mark on a trail, such as the two of "Marks in the Ash". A staff about
2 m high leans in a pile of 16 of the land's stones, with a strip of cloth tied around the top (`BuildWaymark`,
`client/scenery/waymarks.h`). The pile is solid within 0.5 m. A quest names a place beside it, where the player can
stand.

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z` | m | the middle of the pile |
| `facing` | degrees | the side that the cloth hangs on, clockwise from north |
| `wood`, `cloth` | color | the colors of the staff and of the strip |

A land's `landmarks` stand on skerries or out in the sea, where nobody gets to on foot, since the
servers leave them out of their walking. A test walks each island from the middle and checks that
nobody reaches them. Trees and boulders keep half of a landmark's `size` from the middle
(`kLandmarkReach` in `common/content/world.cc`).

![The lighthouse of the Meadows on a skerry](screens/lighthouse.webp)

| Field | Unit | Meaning |
|---|---|---|
| `x`, `z`, `facing` | m, degrees | the middle and the way the front looks, as a building's |
| `size` | m | how high it stands, or how long it lies |
| `lighthouse` | | a tower with courses of `walls` and `bands`, a `roof`, and a `light` whose two beams go round at night |
| `carcass` | | the bones of a giant beast lying belly up, with from 3 to 12 pairs of `ribs` in the air |
| `columns` | | a stack of six-sided basalt columns `across` meters wide, with their `sides` and `tops` |
| `wreck` | | a ship on one side, with holes between the `planks` and what's left of the `sail` |

## Biomes

A biome holds what a land looks, sounds and feels like, which lands name and can share.

| Field | Read by | Meaning |
|---|---|---|
| `day` | client | The sky by day, with `horizon` (the colour the fog fades into), `zenith`, `sun`, `sunlight`, `ambient`, the sun's `disc` and how many degrees across it is overhead (`disc_across`), `clouds`, `cloudiness`, `stars` and the fog from `fog_near` to `fog_far`, colours as red, green and blue from 0 to 1. The client hash leaves the skies out. `lamps` is how far lanterns and windows are lit, and `pools` how far sun and shade are apart under broken clouds, both from 0 to 1 ([Dark days](art-styles.md#dark-days)). `inks` holds the eight inks that a print of the land is made with at that hour (`paper`, `key`, `ground`, `earth`, `foliage`, `shadow`, `accent` and `sky`), which the woodblock print style pulls the colors of the land to, and a land without them keeps the colors it has |
| `hues` | client | Eight colors with the names of the `inks`, which the colors of the land are matched to. Each is printed in the ink of the hour with the same name, and a biome without them matches to the inks of the `day`. The client hash leaves them out |
| `figure_light` | client | The light on players, monsters and NPCs as a share of the light on the land, as red, green and blue, for a land whose stone is painted dark ([Light on figures](art-styles.md#light-on-figures)). 1 unset. The client hash leaves it out |
| `dawn`, `dusk`, `night` | client, server | The skies the day turns through ([Day and night](sky.md#day-and-night)). A biome without them keeps the day sky at all hours, as the Crypt's does, and the mist comes at any hour |
| `sand`, `grass`, `rock`, `snow`, `trees` | client | The colours of the ground from the beach to the peaks, and what multiplies the colours of the trees |
| `sea` | client | The `deep`, `shallow` and `edge` colours, wave `height`, `wavelength` and `pace`, `glint` and `emission`, for water, lava or ooze. The `crust` has slabs of a `color`, 2.3 times as wide as the `size` in metres, with a melt between them that goes from `shallow` at their rims through `deep` to the `seam` colour, times `glow` where it is hottest, in cuts and rivers by the `seam_width`, a `drift` in metres a second, the share of spots where `bubbles` rise and burst, and the heat `haze`, which the client hash leaves out |
| `underfoot` | client | What a step sounds like on each surface, such as `GROUND_ASH` on the Ashlands' grass |
| `magic` | client | The knot of magic over the gates that lead here ([The magic of a gate](buildings.md#the-magic-of-a-gate)), with the colors of the `strands`, of their far side and the core (`shade`) and of the `sparks`, as 0xRRGGBBAA. A biome that a gate leads to needs all three. The client hash leaves it out |
| `chord` | client | Three notes in hertz, whose root greets a player coming in |
| `weather` | server | The weathers it gets, each with a `weight` out of their sum |
| `climate` | client | What the client does with the weather and what lives there, below |
| `ambience` | client | How loud the `wind`, `lava` and `drips` are at rest, which the climate's weather adds to |
| `shoals` | client | How many shoals of fish swim in the shallows (`count`) and the colours their fish take, one per shoal, as 0xRRGGBBAA (`colors`). A biome without colours has no fish ([Fish](island.md#fish)) |
| `flakes` | client | The burst a body throws off as it crumbles away, as `ASH`, `LEAF` or `DUST` (`shape`), of `count` flakes `size` metres from their middle to their edge, in colours picked at random from `colors` as 0xRRGGBBAA. They start hot in the `edge` colour, which also lights the crumbling edge of the body. A biome without colours throws no flakes ([Crumbling away](figures.md#crumbling-away)) |
| `glow` | client | How the light glows ([Post-processing](shaders.md#post-processing)), with the `bloom`'s share of the frame (0.25 unset), how far short of white a colour still blooms (`soft_bloom`), how wide the bloom spreads (`bloom_reach`, 1 unset), the `haze` in hollows, which thins to a third at `haze_height` metres over the sea (4 unset), and the color that lights the clouds from below at all hours (`under`), such as lava's. The client hash leaves it out, since the servers draw nothing |
| `grade`, `night_grade` | client | The colour grade of the whole frame by day and by night ([Post-processing](shaders.md#post-processing)), each a `lift` that raises the shadows towards a colour, a `gamma` that bends the middle tones and a `gain` that scales the whole, as red, green and blue, leaving the frame as it is where unset, with a `vibrance` that takes dull colors further from grey and a `contrast` that parts the lights from the shadows, both from 0 to 1. The day turns between them, and a biome without a night keeps the day grade. The client hash leaves them out |
| `motes` | client | Specks drifting in the air round the camera, `count` of them in clear weather, `size` metres wide, in `colors` as 0xRRGGBBAA, which `rise` in metres a second (sinking below 0), `wander` metres from side to side, give off a `glow` and catch the sun as much as `shine` says ([The weather](sky.md#the-weather)). At night fireflies in `night_colors`, with a glow of `night_glow`, take their place and light the ground under them. A biome without colours has none, and the client hash leaves them out |
| `aurora` | client | Curtains of light in the sky while the stars are out ([The sky](sky.md#the-sky)), from the color `low` on them to the one `high` up, as red, green and blue from 0 to 1, at a `strength` above 0. A biome without it has none, and the client hash leaves it out |
| `discs` | client | How the sun and the moon look ([The sky](sky.md#the-sky)), how many times as wide they `swell` on the horizon (2 unset), the colours they warm to there (`sun_low`, `moon_low`), how strongly the sky round a low sun takes the colour of the sun (`sky_glow`, 1 unset), the sun's `rays` and `ray_glow`, the darker `patches` on the moon's face, and whether the disc of a biome without a night is the `moon`. The client hash leaves them out |
| `turf` | client | The grass ([Grass](scenery.md#grass)), below. A biome without it has none, and the client hash leaves it out |
| `plants` | both | What stands or lies between the grass, below. The server reads those that players [harvest](crafting.md#harvesting), and the client hash leaves out the others |
| `floor` | client | What colors the ground beyond the height and the slope, with a color and a share from 0 to 1 for all that has the color of grass (`soil`), under trees (`woods`), beside a lake or a river (`mud`) and in `patches` about `patch` meters wide. The client hash leaves it out |
| `flyers` | client | The birds, butterflies and bats, below. The client hash leaves them out |
| `winter` | client | A season in which rain and storms fall as snow ([The weather](sky.md#the-weather)). The ground takes the color of the `snow`, `crowns` is the share of the leaves under snow, from 0 to 1, and `day_paper` and `dusk_paper` replace the `paper` ink by day and at dawn and dusk, which keeps the snow of a print white. The client hash leaves it out |
| `catches` | server | What the water gives a player fishing, each an `item` with a `weight` out of the sum of those the player's level reaches, the `level` in Fishing it takes and the `experience` it gives ([Fishing](crafting.md#fishing)). The client hash leaves them out |

A biome's `turf` grows on the ground that has the `grass` color.

| Field | Unit | Meaning |
|---|---|---|
| `cover` | share | how much of that ground it covers, or 0 for no grass |
| `tall`, `patch` | share, m | how much of it grows tall, in patches about `patch` wide |
| `size`, `tall_size` | m | how high short and tall blades stand, from `smallest` up to `spread` more |
| `width` | m | how wide a blade is at the foot |
| `lean` | share | how far the blades lean in calm air, from upright to lying down |
| `tips` | color | the colors of the tips by patches, from 1 to 3, while the feet take the color of the ground |
| `lowest`, `highest` | m | the heights over the sea that it grows between |
| `shine` | share | how much of the sun shines through a blade |
| `shade` | share | how much thinner and lower it grows within about 5 m of a trunk |
| `heads` | | what a `share` of the blades end in, such as flowers, ears or embers, in 1 to 3 `colors`, `size` m across, with a `glow` that blooms past 1 |

A biome's `plants` are kinds of flowers, ferns, bushes, logs, crystals and the like, too small or too
soft to be in the way ([Undergrowth](scenery.md#undergrowth)). A kind takes one of the shapes below,
whose fields `world.proto` describes.

| Shape | What it is |
|---|---|
| `flower` | From 1 to 9 stalks in a clump, each with petals round a heart (`OPEN`), florets up the stalk (`SPIKE`) or a ball of fluff (`TUFT`) |
| `fern`, `reeds`, `bush` | Fronds from one root, blades with or without seed heads, and lumps of leaves with or without berries, of which the `bloom` share are flowers, or thorny twigs when `bare` |
| `mushrooms`, `crystals`, `candles` | Clusters of up to 9 |
| `log` | A fallen trunk, or a stump when `standing`, with moss or without |
| `litter` | Flat pieces such as fallen leaves, shells or crusts of sulfur |
| `bones`, `crack` | A skull with ribs behind it, and a seam in the ground |

| Field | Unit | Meaning |
|---|---|---|
| `size` | m | the height, a lying log's or a crack's length, or the length of a piece of litter, from `smallest` up to `spread` more, 5 m at most |
| `spacing`, `share` | m, share | the squares of ground that grow one plant at most, and the chance of it |
| `drift`, `drifts` | m, share | how wide the drifts are and how much of the land they cover, or 0 to grow all over |
| `lowest`, `highest` | m | the heights over the sea that it grows between |
| `nearest`, `furthest` | m | how far from the bark of the nearest tree it grows, or 0 for however far |
| `inland` | | whether it grows beside a lake or a river alone |
| `glow` | | the light it gives off by the flowers, caps, berries, flames or cut wood, which blooms past 1 |
| `light` | m | how far the light of a plant that glows falls on what's round it, or 0 for the glow alone |
| `blush` | share | how much of the plant color the ground of the drifts takes |
| `seen` | m | how far off it still draws, 45 unset |

A biome's `flyers` move on the client, without the servers ([Flocks](scenery.md#flocks)).

| Field | Unit | Meaning |
|---|---|---|
| `colors` | color | one a flyer |
| `span`, `body` | m, share | from wing tip to wing tip, and the body's length as a share of that, or 0 for a butterfly's |
| `groups`, `count` | | how many flocks the land has, and how many fly in each, up to 12 |
| `startle` | m | how near a player comes before they take off, or 0 for those that stay on the wing |
| `circle`, `high`, `pace`, `beat` | m, m, m/s, 1/s | how far out and how high they circle, how fast, and their wing beats |
| `hours` | | `ALWAYS`, `DAY` or `NIGHT` |
| `among` | names | the plants that they gather round, or none for open ground from `lowest` to `highest` meters over the sea |

| Climate | What the client does |
|---|---|
| `CLIMATE_TEMPERATE` | Rain and storms that wet the ground, lightning, birds by day and crickets and owls by night |
| `CLIMATE_VOLCANIC` | Ash falling, firestorms of embers, and sparks rising off the lava |
| `CLIMATE_UNDERGROUND` | Pale wisps drifting, water dripping, and wind in the mist |
| `CLIMATE_CALM` | Nothing falls and nothing sounds, as in Campus Martius |

A climate is code (`client/scenery/weather.cc`, `client/sound/ambience.cc`), so a new biome picks one
the client knows, while the sky, colours, sea, sounds and weather can differ. The Ashlands biome has
a red sun in the smoke, ash underfoot, a slow sea of lava that gives off light, and fire on 7 parts
in 20 of the weather.

```protobuf
--8<-- "data/world.txtpb:ashlands-biome"
```

## Code

`common/content/world.h` holds the loader. `ParseWorld` reads and checks the text, `ReadWorld` reads
the file from a folder for tests and tools that need the islands alone, and `ReadContent` reads it
with the rest into `Content::world`. `LandOf` gives a land's entry with the defaults filled in, and
`ShapeOf` turns it into the `IslandShape` (`common/terrain/terrain.h`) that `Terrain(seed, shape)`
takes. `common/content/continent.h` has the tiles, and `JoinedLandOf` and `JoinedShapeOf`, which do the same
for a land with the necks and seams. `PlainShape` is the defaults alone, a round island with the default trees and rocks, which
the terrain, server and client tests, the fuzzer and the client bench build.

| Construction site | Shape from |
|---|---|
| World server (`server/world/copies.cc`) | `ShapeOf(content.world, land)` |
| Client (`client/app/world.cc`) and offline play (`client/net/local_connection.cc`) | `ShapeOf(content.world, land)` |
| Cinema (`tools/cinema`) | the content it reads, or `ReadWorld` for `heights` and `scout` |
| Tests, fuzzer, client bench | `PlainShape`, or `ShapeOf` for a land's island |

The client reads the rest of a land's entry when it builds the land's meshes. `Palisade`,
`StoneWall`, `PlaceBuildings`, `RaiseTown`, `LayCobbles` and `CampfireSpots` take the entry's `town`, and `StonesOf` turns the
`stones` into the colours `GrowRock` takes. `Filled` (`common/content/buildings.h`) gives a building
or a stone wall with the defaults of the kind, for the client, the footprints and the checks alike.

The numbers keep the arithmetic that produced the island before the file existed, so that a value
written as the old literal parses to the same float and the island comes out bit for bit the same.
The terrain test pins a fingerprint of the round island's heights and trees.

## Checks

`ParseWorld` refuses the following, with the land's or the biome's name in the message. The checks of the lands are
in `common/content/land_checks.cc`, where `CheckLand` lists them, and those of the biomes in `biome_checks.cc`.

- A world without lands, two lands or two biomes with one name, defaults with a name, a seed, a
  kind, a biome, gates, a `crossing` or a `minimap`, or a land whose biome isn't in the file.
- A first land that is a dungeon or the battle land, or a world without one battle land.
- A `liquid` whose `floats` isn't over `wading`, a `pace` outside 0 to 1, a `dive`, `rise` or
  `buoyancy` of 0 or less, a `current` whose `strongest` isn't over 1, which a swimmer would get
  through, or whose `from` is 0, or a `burn` without a rate or a time.
- A `jump` whose `height` is 0 or over 2, a `rising`, `falling` or `fastest_fall` of 0, or a `let_go`
  under 1.
- A gate to a land that isn't in the file, a gate without a gate back from the land it leads to, or
  a dungeon without a gate, which is the way out.
- A sky colour without three numbers, fog that doesn't go out from 0, a biome with one or two of
  dawn, dusk and night, a chord without three notes, or a biome without a weather of a weight above 0.
- A `turf` with a share outside 0 to 1, blades of no height or over 3 m, a `width` or a `patch` of 0, a
  `highest` that isn't above `lowest`, or tips or heads without a color or with more than three.
- A pasture without a kind of `grass` or a width, or in a land whose biome has no `turf`.
- A plant without a name, a shape or the colors that the shape takes, a bush with a `bloom` outside 0 to 1, two plants of one name in a biome, a
  share outside 0 to 1, a size of 0 or over 5 m, squares under 0.3 m, a drift without a share of the
  land, or a range of heights or of distances from a tree that doesn't go up.
- A `floor` with a share outside 0 to 1, or patches of no width.
- Flyers without a name or a color, in groups of none or over 12, with a `span`, a `circle`, a `high`, a
  `pace` or a `beat` of 0, or round a plant that their biome doesn't have.
- A road without a width or with fewer than two places, or with lanterns closer than the width.
- A `continent` with fewer than two tiles, or without a neck between each two. The tiles need to be
  different lands of the file, neither a dungeon nor the battle land, at multiples of 512 m and in a row from
  north to south.
- A neck without a width or a height, or one that ends off the road. The road has to go south from place to
  place, stay inside of both tiles and have the two parts meet at the seam.
- A neck between water and lava without a `dyke`, a dyke without a width or a height, or one whose `gap` isn't
  wider than the road and narrower than the neck.
- A stretch without a species, `soil` or `patches`, with an `at` outside of 0 to 1 or before that of the one ahead of
  it, or with a turf whose `cover` or `tall` is outside of 0 to 1 or that has more than three colors of tips.
- A road with a `bridge` that crosses no channel with a route, ends on the way over or bends by more
  than a meter there. The same goes for a bridge that is too narrow, too short, too long or steeper than
  0.6 m a meter, that ends less than 0.4 m over the sea or has the middle less than 1.5 m over it, that
  reaches the wall of the town or that runs into another. The heights are those of the usual seed, 1.
- A terminal in the land's town or at the crossing, leaning over 25 degrees or more than 0.8 m in the ground.
- A plowed field without a width, furrows or rows, with a `furrow` under 0.3 m or wider than the field, a `spacing`
  under 0.2 m, or a `plant` that the land's biome doesn't have.
- A landmark without a kind or a size, columns of no width, or a carcass with fewer than 3 pairs of
  ribs or more than 12.
- A number below zero, apart from places, the bed of a lake or a channel and the sea floor, a
  `coast.stretch` of 0, and hills or peaks whose noise has a size of 0.
- Lilies without colors, with a `largest` under their `smallest`, a `blooming` over 1, or in bloom
  without petals.
- A channel with `banks` of 0, or with two places in a row at one spot in the `route`, which the
  terrain would divide by.
- Tall trees and giants that add up to more than all of a land's trees, or of the old wood's.
- A campfire where the lake can be, at whatever angle a seed puts it, or outside the town's wall at
  the nearest point.
- A stone wall with a size of 0 where it needs one, such as `course`, or a share outside 0 to 1, a
  `batter` as large as the thickness, or a `verges` plant that the land's biome doesn't have or
  without a `spacing`.
- A building of no kind, a size of 0 where the kind needs one, such as a house's `width` (a roof,
  an overhang, a chimney or a taper can be 0), a count outside the range of the kind, a house's `pitch`
  outside 10 to 70 degrees, a house `crooked` over 1.5 or with a `sweep` over 1, a taper of 1 or more,
  or a gatehouse's arch as tall as the towers.
- A fountain with a bowl of 0.8 times the radius of the one below or more, or within 0.4 m of that height, and one
  without a bowl or with more than 4 bowls or 200 coins.
- A passage that leaves less than 0.6 m of wall at either side, or one through a house of one storey
  or with a shopfront.
- A town's `snow` over 1, cobbles under 0.2 m, a lane without a width or with one place, or a string of
  lights that hangs under 2.5 m or has no bulbs or colors.
- A building in a land without a town, or reaching past the town's wall at the nearest point, a gatehouse
  at a way in of a town without ways in or where another gatehouse stands, and a building over the
  middle, where players start, within 4 m of a gate's middle, within 1.2 m of a campfire, or in
  another building. A gatehouse at a way in counts as covering the way from the wall's nearest to
  the furthest, wherever a seed puts the wall.
- An NPC that stands in a building (`CheckContent`, as the NPCs are in another file).
- A town with a number of `corners` other than 4, or with one that isn't above 0 and up to the `radius`.
- A town whose wall bulges in to the middle, or a palisade without logs in the bundles or a gap
  between them.
- A town whose wall reaches the lake's beach, wherever a seed puts the lake.
- A town whose wall runs across a gate of the land, counting the 3 m past a gate's middle where
  players arrive (`kArrival`).
- A crossing without a name, an `across`, a `height` or a `slope`, with tapers of no height, without a gate on
  it, or whose slope reaches the town's wall at the furthest point.
- A gate on a crossing that stands in the quarter of the way in, within 8.8 m of another gate, within 7.4 m of the
  center, which leaves room to arrive, or within 4 m of the edge.
- A gate off a crossing with an `inlay` or a mark.
- A fall with a `height` or a `width` of 0, or a `pool` no wider than the stream, which would fall
  past the pool's sides.
- A fall whose hill and pool reach into the clearing or the town's wall at the furthest point, over a gate
  with the 3 m where players arrive, or to where the lake can be, counting as far out from the lip
  as the corners of the hill's flat top or the width of the pool, whichever is further.
- A floating island without an `across` or a `deep`, with a `wide` outside 0 to 1, a `ragged` of 1 or
  more, `trees` or `rocks` over 1, a tip lower than 24 m over the sea at the bottom of the `bob`, or an `open` circle that comes
  within 3 m of the edge at the nearest point.
- A floating island that can reach within 4 m of another one, as the crow flies over the land, or
  further than 240 m from the middle of the land.
- A fall off a floating island that is narrower than 2.5 m or wider than a fifth of the island.

The checks hold for each seed, since the lake's angle is the one part that a seed moves. A campfire
that a seed's island puts in the sea or in a tree isn't drawn (`CampfireSpots`).
