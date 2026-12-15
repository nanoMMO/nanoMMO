# The world file

`data/world.txtpb` describes each land's island and what stands on it, with its schema in
`common/content/world.proto`. The lands themselves, their names, seeds and which of them is a dungeon
or the battle land, stay in `common/terrain/lands.h`, as do the gates, which the server's teleports,
the bots and the client read before content is loaded. The world servers, the clients, the bots and
the tools build each island from the world's seed and this file, alike to the bit, which is why the
file is in the clients' hash ([Client hash](content.md#client-hash)).

The file has a `defaults` entry and one `lands` entry per land, named as in `kLands`. A part that a
land's entry leaves out, such as `trees` or `rocks`, comes whole from the defaults, so that a land
with its own `trees` block sets all of its tree fields. `wading`, `clearing` and `coast.stretch` keep
a value of 0 that a land writes. Lengths and heights are in metres, shares go from 0 to 1, colours
are 0xRRGGBBAA, and places are `x` east and `z` south of the land's middle.

## The schema

??? note "common/content/world.proto"

    ```protobuf
    --8<-- "common/content/world.proto"
    ```

## Fields

| Field | Unit | Default | Read by | Meaning |
|---|---|---|---|---|
| `wading` | m | 0.4 | terrain | how deep into the sea players wade |
| `clearing` | m | 16 | terrain, content checks | the treeless middle, and the Campus Martius field its bases, standards and towers stand in |
| `islet` | m | 0 | terrain | the islet off the south-east shore at the end of a causeway |
| `coast.warp` | m | 0 | terrain | how far noise pushes the coast in and out, past about 110 m |
| `coast.stretch` | ratio | 1 | terrain | longer from north-west to south-east than across |
| `coast.fjords` | count | 0 | terrain | winding channels of sea from the coast to 70 m out |
| `coast.skerries` | m | 0 | terrain | rocks and islets off the coast |
| `ridges` | m | 0 | terrain | sharp ridges over the hills |
| `terraces` | m | 0 | terrain | level shelves this far apart |
| `ring` | m | 0 | terrain | a ridge round the middle at this distance, with gaps |
| `volcano` (`x`, `z`, `height`, `crater`) | m | none | terrain | a cone whose crater floor is under the sea |
| `lake.across`, `lake.out` | m | none | terrain | a lake this wide, its middle this far out at an angle from the seed |
| `lake.beach`, `lake.bed` | m | none | terrain | the heights of its beach and its bed |
| `lake.dry` | m | none | terrain | the height low ground within about 60 m of the middle is lifted to, as grass |
| `old_wood.across`, `old_wood.out` | m | none | terrain | a wood across the middle from the lake, the one place tall trees and giants grow |
| `old_wood.tall`, `old_wood.giants` | share | none | terrain | its shares of tall trees and giants, in place of the land's |
| `town.radius` | m | none | terrain, server, client | the wall's distance from the middle, which monsters keep inside of (`Terrain::InTown`) |
| `town.bulge` | share of radius | none | terrain | how far the wall bulges out and dips in |
| `town.bank_low`, `town.bank_rise` | m | none | terrain | the bank under the wall, low where noise is low, rising by about `bank_rise` where it is high |
| `town.way_in` | m | none | terrain, client | the width of each of the four ways in, at the quarters |
| `town.palisade` | | none | client | the wall's kind, logs in bundles of `bundle`, `stake_gap` apart, leaning `lean` and fanning `fan` radians, `stake` tall |
| `town.campfires` | places | none | client | campfires inside the wall |
| `trees.tall`, `trees.giants` | share | 0.08, 0.01 | terrain | the shares of trees that grow tall and into giants, outside an old wood |
| `trees.size`, `trees.tall_size`, `trees.giant_size` | times a usual tree | 1.15 + 0.7, 2.1 + 0.8, 3.5 + 2.5 | terrain | `smallest` and `spread`, as a die rolls them. A tree at least `giant_size.smallest` keeps 1.5 m of room round its trunk |
| `rocks.spacing` | m | 4 | terrain | the grid squares, at most one rock in each, or 0 for no rocks |
| `rocks.out`, `rocks.boulders_out` | m | 8, 14 | terrain | how far past the clearing or the town wall rocks and boulders start |
| `rocks.chance`, `steep`, `high`, `coast`, `most` | share | 0.03, 0.35, 0.2, 0.22, 0.85 | terrain | a square's chance of a rock, and how much more it is on steep, high or coastal ground, up to `most` |
| `rocks.boulders`, `rocky_boulders` | share | 0.1, 0.25 | terrain | the share of rocks that are boulders, and how much more on rocky ground |
| `stones` (`color`, `top`, `top_share`, `foot`, `foot_share`) | colour, share | none | client | the colours `GrowRock` gives a land's rocks, boulders and campfire stones |

## An example

The Ashlands are ragged and ridged, under a volcano whose crater holds lava, with players kept out
of the sea (`wading: 0`) and rocks of black glass, red at the foot. The rest of the island, its
trees, rocks and clearing, comes from the defaults.

```protobuf
--8<-- "data/world.txtpb:ashlands"
```

## Code

`common/content/world.h` holds the loader. `ParseWorld` reads and checks the text, `ReadWorld` reads
the file from a folder for tests and tools that need the islands alone, and `ReadContent` reads it
with the rest into `Content::world`. `LandOf` gives a land's entry with the defaults filled in, and
`ShapeOf` turns it into the `IslandShape` (`common/terrain/terrain.h`) that `Terrain(seed, shape)`
takes. `PlainShape` is the defaults alone, a round island with the default trees and rocks, which
the terrain, server and client tests, the fuzzer and the client bench build.

| Construction site | Shape from |
|---|---|
| World server (`server/world/copies.cc`) | `ShapeOf(content.world, land)` |
| Client (`client/main.cc`) and offline play (`client/net/local_connection.cc`) | `ShapeOf(content.world, land)` |
| Cinema (`tools/cinema`) | the content it reads, or `ReadWorld` for `heights` and `scout` |
| Tests, fuzzer, client bench | `PlainShape`, or `ShapeOf` for a land's own island |

The client reads the rest of a land's entry when it builds the land's meshes. `Palisade` and
`CampfireSpots` take the entry's `town`, and `StonesOf` turns its `stones` into the colours
`GrowRock` takes.

The numbers keep the arithmetic that produced the island before the file existed, so that a value
written as the old literal parses to the same float and the island comes out bit for bit the same.
The terrain test pins a fingerprint of the round island's heights and trees.

## Checks

`ParseWorld` refuses the following, with the land's name in the message.

- An entry for a land that isn't in `kLands`, two entries for one land, or defaults with a name.
- A number below zero, apart from places and a lake's bed, and a `coast.stretch` of 0.
- Tall trees and giants that add up to more than all of a land's trees, or of its old wood's.
- A campfire where the lake can be, at whatever angle a seed puts it, or outside the town's wall at
  its nearest.
- A town whose wall bulges in to the middle, or a palisade without logs in its bundles or a gap
  between them.
- A town whose wall reaches the lake's beach, wherever a seed puts the lake.
- A town whose wall runs across a gate of the land, counting the 3 m past a gate's middle where
  players arrive (`kArrival`).

The checks hold for each seed, since the lake's angle is the one part that a seed moves. A campfire
that a seed's island puts in the sea or in a tree isn't drawn (`CampfireSpots`).
