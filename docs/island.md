# The island

A land's island comes from a seed, the game server's `NANOMMO_WORLD_SEED` (1 by default) plus the
land's own (see [Lands](worlds.md#lands)). The server sends the seed to each client with its id, and
both build the same island from it in `common/terrain/`, which keeps the island off the network.

| | |
|---|---|
| Ground | 256 × 256 cells of 2 m, 512 m a side, two triangles per cell |
| Heights | Value noise at the corners, a hashed random number at each integer point of the seed, smoothed between them. Five octaves, each twice as fine and half as strong as the last, make the hills, and four larger ones the mountains. The edge sinks into the sea, and the middle, where players start, is gentle and above it. Past the middle, each land's shape in the [world file](world.md) sets it apart (below). |
| Tree grid | 4 m squares, one tree at most, between beach and rock, outside the clearing (16 m from the middle, 56 m in Campus Martius) |
| Tree sizes | Mostly 4 to 7 m, about one in twelve 8 to 12 m, one in a hundred a giant of 17.5 to 30 m, which clears trees in its trunk or within 1.5 m of it |
| Wading | Up to the knees, 40 cm |

- A player stands on the triangles as the client draws them, not on the noise between corners.
- Trees grow in woods where the noise is high, in up to 43 squares in a hundred, and alone in about 2
  in a hundred elsewhere. A square's hash sets the tree's place in it, facing and size.
- The server lets players and monsters walk the whole island and wade into the sea, while trunks hold
  them about a metre from a tree's middle, more for a tall tree's thicker trunk, up to about two
  metres for a giant (`Terrain::TrunkReach`). Running into the sea or a tree, they slide along
  whichever way stays open. A player saved somewhere that is now sea starts in the middle.

Each land's entry in `data/world.txtpb` ([The world file](world.md)) has a shape, which `ShapeOf` turns into the `IslandShape` that `Terrain` takes, and which changes its island past 50 m from
the middle and leaves the middle as the round island had it, to the bit, for the people, monsters and
gates that stand there. The shapes are made from these.

| Field | What it does | Lands |
|---|---|---|
| `coast.warp` | Noise pushes the coast up to this many metres in and out, into bays and headlands | Meadows 70, Ashlands 90, Crypt 30, Campus Martius 25 |
| `coast.stretch` | Longer from north-west to south-east than across | Crypt 1.6 |
| `coast.fjords` | Winding channels of sea from the coast in to 70 m from the middle, about evenly round it | Meadows 2 |
| `coast.skerries` | Rocks and islets off the coast | Meadows |
| `ridges` | Sharp ridges over the hills, from ridged noise | Ashlands 9 m |
| `volcano` (`height`, `crater`) | A volcano, with a crater whose floor is under the sea, which in the Ashlands is lava | Ashlands, 42 m high at (70, −120) |
| `terraces` | Level shelves this many metres apart, from above the beach, with steep steps between | Crypt 4 m |
| `ring` | A ridge round the middle at this distance, like an amphitheatre's, with gaps to walk through | Campus Martius 120 m |

The server and the clients have to produce the same heights and trees to the last bit, since the server
decides where trees block and the client draws them. Compilers for Arm, and for x86 with `-march`
options that have FMA, fuse a multiply and an add into one instruction that rounds once, which would
make a slightly different island on a Mac than on an x86 server. `common/terrain/CMakeLists.txt` turns
that off with `-ffp-contract=off`, and the noise and the shapes avoid `std::sin`, `std::pow` and the like, whose results
differ between standard libraries. A fjord's direction takes its sine from a Taylor series
(`SineOfTurn`), a volcano's slope a square root, which IEEE rounds the same everywhere. The terrain test pins a fingerprint of the heights and trees, which fails
on a machine that builds another island.

The client colours faces by height and slope, sand on beaches, grass, rock on steep slopes and high
ground, snow on peaks, each face slightly lighter or darker than its neighbours. Triangles don't share
corners, which gives each the normal of its face and flat shading.

The sea has its own shader, in `client/scenery/sea.h`, on a square of ground cells around the camera, 320
metres across and split as the ground's are, which follows the camera a whole cell at a time.

- Three waves, each with its own direction and length and the speed of a sea wave of that length, move
  the corners in the vertex shader.
- The fragment shader lights each triangle flat with its face normal, from screen-space derivatives of
  the world position, which makes the sea faceted like the ground.
- The vertex shader reads the ground height under each corner from a float texture, one texel per
  corner, which lets the waves lap at the shore, lightens the shallows with the ground showing through,
  and colours the shoreline.
- Past 40 metres the waves calm, as cells a few pixels big would flicker, and the sea fades into the sky
  towards the square's edge.

| Land | Sea liquid |
|---|---|
| Meadows | Water, with foam at the shore and the sun's glint |
| Ashlands | Lava, thick and slow, cooling to a crust at the shore, with glowing crests |
| Crypt | Green ooze |
| Campus Martius | Water, under bronze light |

The colours are the land's look, from its biome in the [world file](world.md#biomes) (`LookOf`,
`client/scenery/atmosphere.h`). A look has the ground, sea and tree colours,
which go into the meshes, and an atmosphere that the shaders read each frame. The atmosphere sets the
sky, which the fog fades into, the fog's start and full distance, the sun direction, the light the sun
adds to a face turned to it, and the ambient light on a face turned away. The Meadows have a warm, low
side sun that sets hill and tree faces apart, and fog from 45 to 150 metres. Fog is per pixel, by
distance, which fades the far sea too. That is the land's day, which the server's time of day and
weather change during play ([Graphics](graphics.md#day-and-night)).

The client grows trees in code (`GrowTree` in `client/scenery/trees.cc`) from seeds derived from their place,
which gives the same trees on all machines. A tree is a five-sided trunk that leans and bends slightly,
with branches that reach out and turn up at an elbow, carrying clumps of leaves, twenty-faced balls
pulled out of shape, in a dark or light green. Taller trees grow thicker trunks for their height, with
more branches higher up and more leaf clumps, and the land's look tints them all. A tree whose lowest
leaves would hang under 10 m, between the camera and the player, stands on a bare trunk that lifts
them to 10 m, and its trunk grows as much thicker as that makes it taller. Until 0.116.6 the
trees were a model by Poly by Google, whose shape and colours the grown ones keep.

## Drawing the island fast

The client cuts the island into 32-metre chunks and puts each chunk's ground and trees into one mesh,
with the trees moved into place. Per frame it draws the chunks nearer than full fog, 150 metres in the
Meadows, and inside the camera's view. A chunk is out of view when all eight corners of its box are
past the same side of the screen, nearer than the near plane, or past the far one.

`nanommo_client_bench`, from `tools/bench/client`, measures it. It walks once around the island middle at 80 metres, the camera
looking over the player at the middle, draws the same frames each run as fast as it can, and prints
frames per second, the median and 99th percentile frame time, and draws and triangles per frame. It
takes the frame count (1200 by default), the seed and a JSON output file.

```bash
./build/bin/nanommo_client_bench
./build/bin/nanommo_client_bench 1200 1 tools/bench/results/frames.json
```

Build as Release (`-DCMAKE_BUILD_TYPE=Release`) to measure.

| Setup | Draws per frame | Triangles per frame | Median frame time |
|---|---|---|---|
| A draw per tree, ground as one mesh, M4 Pro | 1518 | 369,086 | 1.7 ms |
| Chunks, M4 Pro | 20 | about 62,000 | 0.25 ms |
| A draw per tree, Docker with Mesa's llvmpipe | | | 14.8 ms |
| Chunks, Docker with Mesa's llvmpipe | | | 13.0 ms |

On llvmpipe the CPU spends most of its time on pixels, not triangles, which keeps the gain small.

```bash
docker build --target build -t nanommo-build .
docker run --rm nanommo-build xvfb-run --auto-servernum -s "-screen 0 1280x720x24" \
  ./build/bin/nanommo_client_bench 300
```
