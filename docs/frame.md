# A frame of the client

The client draws a frame in the order the parts need one another. This page has that order, what a crowd costs
in it, and the window with the numbers of a frame.

`client/main.cc` reads the arguments and the content, opens the window and makes an `App`
(`client/app/app.h`), whose `Frame()` the loop calls until the window closes. The `App` holds what
the game keeps from one frame to the next, and a frame goes through the parts in the order they
need each other.

A call of `Frame()` is a turn of the [Game Loop](https://gameprogrammingpatterns.com/game-loop.html)
that Game Programming Patterns describes. It takes the input, moves the client on by the time since
the last frame and draws. A world played offline steps inside it at 20 ticks a second, as many ticks as
the time that has passed asks for and five at most (`LocalConnection::Poll`), which is the fixed update
with variable rendering that the chapter ends on.

| Part | Where | What it does in a frame |
|---|---|---|
| Input | `App::Frame` | Lays the HUD out for the screen, reads touches, text fields and Escape, and runs the servers' answers that came back through the main loop's queue |
| Hot reload | `HotReload` | Reads the content folder of `--watch` again once a file in it is saved, for the renderer, the animator, the hotbar and the sounds, and loads the shaders again once one in `client/shaders` is saved ([Shaders](shaders.md#shaders)) |
| Connection | `Session` | Enters the world behind the loading screen, polls it, moves to the next instance a `Move` names and goes back to the login screen when the connection is lost |
| World | `client/app/world.cc` | Sends the keys once a server tick, builds a new land behind the loading screen, places the figures, moves the camera and takes the clicks in the world |
| Windows | `Windows` | Closes the window on top at Escape, opens the others by their keys and draws the previews of the character and the items before the frame |
| Drawing | `App::Draw` | Draws the world into an offscreen frame for the post-processing, or the scene of the login screens ([The login scene](interface.md#the-login-scene)), then the HUD (`hud.cc`), the windows or the login screen, the loading screen and the typing bar |
| Sound | `Sounds` | Plays the music, the ambience and the gates once the frame is drawn |

The app's files are the library `nanommo_client_app`, which the client links on computers, in
browsers and on Android alike. A line typed in the chat turns into the input it sends in `ChatLine`
(`client/ui/chat_commands.h`), which tests call without a window.

### Lands

The renderer draws a list of lands. A `LandScene` (`client/render/land_scene.h`) has the meshes, the textures and
the state of one land around the land's `Terrain::middle()`, such as the ground, grass, sea, castle, doors and fires. What
the lands share stays in the `Renderer`, which is the shaders of the world, the shadow map, the glow map, the
sky, the weather and the characters. `Renderer::set_terrain` replaces all of them with the one that it gets, and
`Add` puts another one beside it. In a world with [joined lands](worlds.md#joined-lands) the game has three of them in
the list, with their middles 512 m apart, and one otherwise.

```cpp
renderer.set_terrain(meadows, 0);
renderer.Add(renderer.Build(ashlands, 1, true));  // uploads a land, then draws it with the first
renderer.Remove(1);                               // frees the GPU memory
```

![The Ashlands and the Meadows in one frame, from above the neck between them](screens/lands.webp)

- `LandSet` (`client/render/land_set.h`) has the lands in the order they were added. When one comes or goes, it
  divides the plane again, and `Renderer::ShareOut` tells the glow map, the sky, the weather and the loose limbs.
- A pass goes over all lands (`Renderer::ForLands`). Opaque passes start with the closest land, for early
  depth rejection, and transparent ones with the farthest.
- `Divide` (`client/scenery/territory.h`) splits the plane into one rectangle per land, called a territory. The
  borders follow the edges of the tiles where they touch, and the outer sides are open. `LandSet::At`
  looks up the land of a place by it.
- A terrain with necks and seams ([Necks and seams](island.md#necks-and-seams)) gets the roads and landmarks of
  `JoinedLandOf`.
- `Renderer::Over` gives a pass the air over a land, which differs by the snow on the leaves and the glow of
  the lava. Fog, light and weather are mixed from those of the lands around the camera's target
  ([From one land to the next](island.md#from-one-land-to-the-next)).
- Another land beside the Meadows adds 0.15 to 0.2 ms to the main thread's part of a frame.

| What | One for | With several lands |
|---|---|---|
| The ground map, `landHalf`, `landMiddle`, the colors of snow and embers | The draws of a land | `Renderer::Enter` sets them in the shared shaders before a land is drawn, in the texture unit and the uniforms that one land takes. It skips them for the land that is set already |
| Players, monsters, drops, gates and clockwork figures | A place | They are drawn with the land they stand on, with the ground map of that land |
| The programs of the grass, the plants, the sea, the falls and the castle | A land | A `LandScene` has them, with their uniforms |
| The sea | A territory | `sea.vert` moves the corners of the grid that are past a border onto it, where the next sea starts. The waves go down to the still height over the last 12 m (`kStills`), which lets two seas with different waves meet without a gap. The sea up to the horizon ends at the borders in the same way. Around a joined land the bottom goes down to 12 m over the first 4 m past the edge of the terrain, since a dyke can end there |
| Swimmers' splashes, flames on burning figures, corrupted ground | A territory | The land whose territory has them draws them |
| Point lights | All lands | The glow map gets the lights of all lands, and `Sight` tables of one land after the other |
| Clouds, shade of the floating islands | All lands | `Sky::Gather` gets the islands of all lands, and the seed of the first |
| Low clouds | A land | Clouds of the ring over another territory are left out |

### Figures between frames

The server sends where the figures are and what they wear. How far a mount has formed and where a pet walks is up to
the client, and classes beside the renderer keep that from one frame to the next. They get what they need as a
`Frame`, move the figures and send petals, while the drawing goes through the batches of the next section.

| Class | Keeps | Runs in |
|---|---|---|
| `Transits` (`client/figures/transits.h`) | The players who come, leave or are drawn into a gate, and the monsters that come back to life | `Renderer::set_figures`, before the figures are put at their height |
| `Mounts` (`client/figures/mounts.h`) | The mounts in view from their first petals to the last, and who is how far into a saddle | `Renderer::set_figures`, once the figures are at their height on the ground or in the water |
| `Pets` (`client/figures/pets.h`) | The pets in view with their way after their owners, and the hearts of stroked animals | `Renderer::Animate`, after the poses, since a pet looks at what the owner does |

The last two follow one timeline (`Summons`, `client/figures/summons.h`), in which petals gather, a body forms, and both
scatter again.

### The batches of a frame

A figure is posed once per frame, although the shadow map, a reflection and the view all show it. `Renderer::Gather`
fills these two before the passes, which then draw the groups that they have in sight.

| Class | Has | Drawn by |
|---|---|---|
| `BodyBatch` (`client/render/body_batch.h`) | The figures, pets and mounts, with the cells of the corrupted ones. The depth pass can't dissolve a figure, which is why one that crumbles is in it twice, with a whole one sinking into the ground for the shadow | The shadow map, the reflection, the view, and what of the swimmers is under the sea |
| `CubeBatch` (`client/render/cube_batch.h`) | The cubes of the gates and lands. Those with a texture take a call each | The shadow map, the reflection and the view |

`SpiderBodies` (`client/figures/spider_bodies.h`) has the meshes that spiders are put together from, and
`Spiders` places them.

### Crowds

- What a player wears is joined into one mesh the first time it is drawn (`Outfits`,
  `client/figures/outfits.h`), with the colors of the skin, the hair and the clothes in it. A player is
  then one draw call for the body and one each for the weapon and the cloak, where the body, the hair
  and each piece of clothing took one each. `Weld` keeps a corner that several faces share once, which
  takes the 31,700 corners of a dressed player to about 9,400, averaged over 50 players. Flat faces share no
  normals, and the corner therefore gets the rounded one ([Shaders](shaders.md)), from which `world.frag` takes
  the side that a face is on. The 256 outfits drawn last are kept.
- `Instances` (`client/render/instances.h`) draws the figures, pets and mounts with what they hold and
  their cloaks, and the cubes of a land that have a plain color. `Renderer::Gather` poses a figure once
  per frame and writes the matrices of the bones, the color and the glow into a texture of 32-bit
  floats, which the shadow map, the reflections and the view all draw from. A vertex fetches the bones
  from there by `gl_InstanceID` (`client/shaders/instances.glsl`), and the figures and weapons that
  share a mesh are one instanced call. With 60 players, 40 pets and 50 monsters in the town, the main
  thread's part of the drawing takes 3.1 ms and 614 calls this way. Posing the figures again in each pass
  and sending up to 128 matrices a figure as uniforms took 7.9 ms and 1,864 calls.
- Figures, pets and mounts out of the camera's sight are left out of the view, and those outside the
  shadow map's square out of the map (`BodyBatch::Draw`).
- What is solid is drawn with blending turned off (`Unblended` in `client/render/render_frame.h`), and the
  world's shader has no `discard` in it. A GPU that sorts a frame in tiles, as Apple's and those of
  phones do, then lights a pixel for the nearest thing on it alone. With a hundred players in front of
  a forest, this halved the time of a frame. The parts of trees and buildings that give way to the camera
  are the exception ([What gives way to the camera](buildings.md#what-gives-way-to-the-camera)).
- `Cloaks::Update` works out the cloaks in sight once per frame. With more than six of them it spreads
  them over up to eight threads, and it sends the vertices to the GPU from the main thread afterwards.
- `Window` gives raylib a batch of 64 vertex buffers in turn. A flush into a buffer that the GPU still
  reads waits for it in the middle of the frame. With one buffer, the interface and the names waited at
  each flush, which took over half of the main thread's time.
- `raylib-empty-batches.patch` leaves the turn to a batch that has vertices. raylib flushes at each change of
  the shader, the blending or the target, which comes to 100 to 130 flushes in a frame with the interface,
  and at most 28 of them draw. The empty ones took a buffer as well, and a ring of 32 came round several
  times in a frame. In the Meadows at 1920×996, on an M4 Pro that streamed another game with OBS, the main
  thread waited for the GPU for 15% of the time. Without those waits it went from 18 to 33 frames a second.
- `MeshPass` (`client/render/mesh_pass.h`) draws the meshes of the land one after the other. raylib's `DrawMesh` binds
  the shader, the textures and the vertices of a mesh, sends the matrices and unbinds all of it again, and a browser
  checks each of those calls. The pass sends what differs from the mesh before. In a frame of the town with three
  players, this takes the matrices from 605 to 160 and the bound textures from 629 to 218.
- `Uniforms` (`client/render/uniforms.h`) leaves out a value that the shader has already ([Shaders](shaders.md)). In the
  same frame of the town this takes the uniforms from 1,095 to 349 and the changes of the shader from 1,328 to 585.
- `FrameClock` (`client/platform/frame_clock.h`) keeps the average at 60 frames a second on computers.
  A frame that is done early sleeps, and macOS ends a sleep late to wake several threads at once, by
  2.5 to 3.3 ms in the middle case and up to 4.5 ms. raylib gives each frame a fixed length, which adds
  the delay to all of them. The game in a full town spent half of the time asleep at 48 frames a second.
  The clock ends each frame at a multiple of 1/60 s (`ShowAt`), which takes a delay off the next one, and
  `WakeSooner` asks macOS for a delay of 2 ms at most. `Window` waits between the drawing and the swap,
  which puts frames on the screen at even times however long their work took.
- The game moves by `FrameClock::step`, the average length of the last eight frames, whose sum keeps up with
  the time. The length of a single frame is known once it has been shown, too late to move by, and a camera
  that follows it jumps ahead after a late frame and falls back after an early one.
- `Weather` draws the drops and flakes in the camera's view (`InView` in `client/scenery/weather.cc`), and looks up
  the ground under a drop while the splash shows.
- The bot's `town` mode with a file of 100 names fills the town to try this.

## Stats for nerds

N opens a window that shows how the client draws a frame and what the server sends it, and Escape or
N closes it again (`NerdWindow`, `client/ui/nerd_window.h`). It stays readable while the other
windows fade when left alone, and closing it puts the world back as it was.

![Stats for nerds, with the times of a frame, the network and the triangles of the town](screens/stats-for-nerds.webp)

| Row | Where it comes from |
|---|---|
| Frames a second, a frame's milliseconds and the worst frame | The time between frames over the last half second, with the last 160 frames as a graph |
| The game's work, drawing the world, drawing the interface | Timers in `App::Frame` and `App::Draw`, which measure the main thread before the GPU takes over |
| Draw calls and triangles | `DrawnSoFar` (`client/render/tally.h`), which counts where raylib calls OpenGL, with the shadow map and the mirror of the water apart |
| Characters and pixels | The figures the renderer was given and the size of the frame |
| To the server and back | `RoundTrip`, from an input's number to the world that answers it |
| Everyone else is drawn | `Interpolation::Delay`, the 60 to 150 ms in the past that the link needs ([Everyone else, a moment in the past](networking.md#everyone-else-a-moment-in-the-past)) |
| Third longest wait | `Interpolation::Wait`, the third longest time that one of the last 80 worlds had to last, plus 4 ms and held between 60 and 150 ms, as in `max(52 + 4, 60) = 60 ms` |
| Updates a second, received and sent | `Link::traffic()`, which `Connection` counts as bytes and messages over TCP and UDP |
| An update | The bytes of the worlds divided by how many came |
| Held back for the budget | The players and monsters that a world left for a later tick ([A budget for each client](networking.md#a-budget-for-each-client)) |
| Inputs without an answer | The moves that `Prediction` still keeps to play again over the server's next answer |
| Your last blow | The chances, the damage and the mean damage of the newest hit or miss at a monster, as [formulas](combat.md) with their numbers (`WorkOut`, `client/ui/formulas.h`) |

![Stats for nerds after a blow at a wildcat, with the chances, the damage and the mean damage worked out](screens/last-blow.webp)

"Where the server has everyone" draws a ring on the ground at the place of each player and monster
in the newest world, while the figures stand where the interpolation has them a moment earlier
([Everyone else, a moment in the past](networking.md#everyone-else-a-moment-in-the-past)).

The window counts draw calls on computers. A browser and a phone call OpenGL without the pointers
that `tally.cc` listens at, and there the row shows the renderer's count of the land.

### The world as wires { #the-world-as-its-wires }

"Show the world as" has the picture, the picture with the wires over it and the wires alone, in
which a triangle is dark with the edges in the color it would have had.

![A standing glass sends a wave through the Meadows that shows the triangles the land is drawn with](screens/wires.webp)

- The fragment shaders draw the wires, since `glPolygonMode` is part of desktop OpenGL and absent
  from OpenGL ES and WebGL. A vertex says which corner of the triangle it is, as (1, 0, 0),
  (0, 1, 0) or (0, 0, 1), and a pixel is on an edge where one of the three numbers it gets is close
  to zero.
- A mesh without an index gets the corners from `gl_VertexID % 3` in `world.vert`. A cloak, a
  waterfall and an outfit share vertices between triangles, and say the corner in `vertexTangent` with a
  `w` of 2, which sets them apart from raylib's default tangent. `Weld` numbers an outfit's corners
  face by face, and keeps a second copy of a corner where two faces can't agree on the number. A blade
  of grass carries the corner in `vertexPosition.z`.
- `client/shaders/wires.glsl` holds the edge's width, the look and the wave, and the shaders of the
  ground, the figures, the grass with the plants, the sea, the falls, the sky and the clouds pull it in
  with `#include "wires.glsl"` ([Shaders](shaders.md#shaders)). The width is 1.1 pixels on a frame 1,080 high,
  and triangles smaller than a few pixels get thinner edges, which keeps a far tree from filling in.
- A change of look crosses the world as a wave from the player, which `Wires`
  (`client/render/wires.h`) moves at 16 m a second and faster as it goes, to 320 m in about three
  seconds. The front glows, the new look comes in over about 20 m behind it, and the sky turns as the
  wave ends.

### The standing glass

The terminals of a land ([Fields of an island](world.md#fields-of-an-island)) set off the same view
without the window (`StandingGlass`, `client/render/standing_glass.h`).

- Within 4 m the F key, a click or a tap starts a wave at the terminal, which leaves the picture with
  the wires over it behind. A line over the hotbar offers it (`DrawKeyPrompt`), after gates in
  reach, and the pointer turns into a hand over the terminal.
- Ten seconds after the click the wave runs back from 320 m to the terminal (`Wires::Recall`), in the
  three seconds or so that it took on the way out, and leaves the picture. The terminal can be used
  again from then on.
- With the view on by N, the terminal leaves the look as the player has it.
- The cells of the pane light up faintly behind the cracks meanwhile (`Panes`,
  `client/scenery/terminals.h`), and a low hum from `Ambience` fades over 18 m. At rest a pane is
  dark, apart from one cell that lights for 0.7 s once in about three minutes.
- The view belongs to the client that clicked. The server and the other players get no message.

### Parts of a frame

The checkboxes under "Draw" leave a part of the world out (`Renderer::Parts`), and those under
"With" turn a pass off for as long as the window is open, without changing the settings.

| Checkbox | What it leaves out |
|---|---|
| Sky | The dome with the sun, moon and stars, and the clouds |
| Land | The ground, the trees and the buildings |
| Grass | The blades |
| Water | The sea, the falls, the fish, the lilies and the mirror pass |
| Props | Gates, campfires, drops and what else stands on the land |
| Characters | Players, monsters, pets and mounts |
| Cloaks | The cloth of the cloaks |
| Effects | Skills, fires and marks on the ground |
| Weather | Rain, snow and what the wind carries |
| Fog, Shadows, Reflections, Soft light, Bloom, Light shafts, Anti-aliasing | The pass of that name |

The draw calls and the triangles change with each checkbox, which shows what a part costs. On the
first day the window showed a round trip of six seconds, with 20 worlds a second sent and 10 read
([Reading the worlds](networking.md#reading-the-worlds)), and 23 ms of the game logic, which
the grass spent writing the tread into a texture that the last frame still drew with
([Grass](scenery.md#grass)).
