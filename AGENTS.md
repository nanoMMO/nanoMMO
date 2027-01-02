# Guide for coding agents

nanoMMO is an MMORPG in C++23. The client draws with raylib and Dear ImGui, the servers decide what happens
in the world and run on Asio, and the two exchange Protocol Buffers. MySQL and Redis keep the players.

This page has the commands, the rules of the codebase and the known pitfalls. The full guides are in
[docs/](docs/index.md), and [CONTRIBUTING.md](CONTRIBUTING.md) goes from an issue to a pull request.
[skills/nanommo/SKILL.md](skills/nanommo/SKILL.md) is for helping a person who is new to play, run a server or
contribute.

## Build, test and check

```bash
scripts/doctor.sh                           # lists what the machine is missing
cmake --preset release                      # configures build/ and fetches the libraries
cmake --build --preset release
ctest --preset release -R Glsl              # the tests with Glsl in their name
ctest --preset release -j 8                 # all tests
scripts/format.sh                           # formats the changed C++ files with clang-format 18
docker build --target lint .                # clang-format, cpplint and the translations, as in CI
docker build --target test .                # the build and the tests, as in CI
docker build --target docs --output site .  # the docs site, which fails on a broken link
```

- Run the tests that a change touches while working on it, then all tests and the lint stage once before the
  pull request.
- The database tests are skipped unless the environment names MySQL, Redis and Consul
  ([Build and test](docs/getting-started.md#3-build-and-test)).
- The client tests open a hidden window. A machine without a display runs them under `xvfb-run -a`.
- CI adds clang-tidy, the sanitizers, the fuzzers and a Windows build.
  [Code style and checks](docs/checks.md#checking-the-code) has the command for most of them.

## See a change in the game

| Command | What it does |
|---|---|
| `./build/bin/nanommo_client --watch data` | Plays offline and reads the content and the shaders again as they are saved |
| `./build/bin/nanommo_client --view data "Woolly Mammoth"` | Shows a creature, a skill, an item or a land alone ([The content viewer](docs/content.md#the-content-viewer)) |
| `./build/bin/nanommo_cinema tools/cinema/trailer.txtpb out shots=earthsplitter still=2.5` | Writes a frame of a film as a PNG through a hidden window ([Without a window](docs/headless.md)) |

## Where to start

| Change | Code | Guide |
|---|---|---|
| A monster, an item, a quest, a skill or a land | `data/`, with the schemas and checks in `common/content/` | [Content](docs/content.md) |
| A rule of the game | `server/world/` | [The parts of a world](docs/services.md#the-parts-of-a-world) |
| What players send and receive | `common/protocol/nanommo.proto`, `server/net/` | [Networking](docs/networking.md), [Adding a service](docs/services.md#adding-a-service) |
| What is saved | `server/storage/`, `db/` | [Saving players](docs/saving.md) |
| The shape of the land | `common/terrain/` | [The island](docs/island.md) |
| Figures, their moves and the effects of skills | `client/figures/` | [Figures and moves](docs/figures.md) |
| Buildings, plants, water and sky | `client/scenery/` | [Graphics](docs/graphics.md) |
| Shaders | `client/shaders/` | [Shaders](docs/shaders.md) |
| Windows and the HUD | `client/ui/` | [The interface](docs/interface.md) |
| Sounds | `client/sound/` | [Sound](docs/sound.md) |

## Architecture

- The server is authoritative. A new request from a client needs a check on the server and a rate limit in
  `BucketFor` (`server/net/clients.cc`), and both go on the page about [anti-cheat](docs/anti-cheat.md).
- `World` has the rules of the game and knows neither clients nor storage. The client runs the same class when a
  player is offline, which is why a rule belongs there and not in `server/net/`.
- `server/world/` leaves out the network and the storage, and `client/figures/` and `client/scenery/` leave out the
  interface. `scripts/layers.py` has the whole table, and the lint stage runs it ([Layers](docs/checks.md#layers)).
- One thread runs the sockets and the 20 ticks a second. A call that blocks, such as a query to MySQL, goes
  through `StorageThread`.
- The server and the clients build the same terrain from a seed, to the last bit. Code in `common/terrain/` avoids
  `std::sin`, `std::pow` and other functions with results that differ between standard libraries.
- A client can't log in to a world with another [client hash](docs/content.md#client-hash). A pull request that changes
  hashed content says that the clients and the servers have to be updated together.
- The ids in `data/` are saved and sent, which makes them permanent. A new entry takes the next free id.
- A migration in `db/` stays as it is once it has run. A change to a table is a new file with the next number.
- A choice that is costly to reverse gets a [decision record](docs/decisions/README.md). Read the existing ones before
  proposing another language, library, database or transport.

## Code

- The style is Google's C++ style guide, with the additions in [Code style](docs/checks.md#code-style).
- New work goes into a function or a class with one job, in place of another block in a long `Draw` or `Step`.
- State belongs to an object that is passed to the code that uses it. clang-tidy refuses mutable globals.
- Comments are technical and take a line or two. They give units, threads, failure behavior and the reason for
  unusual code. Tests have none.
- A change in behavior comes with a test. A purely visual change needs a screenshot in place of one.
- Performance work starts from a measurement and reports the numbers before and after, with the machine and the
  scene. [Stats for nerds](docs/frame.md#stats-for-nerds) and
  [Benchmarking and profiling](docs/benchmarking.md) have the tools.

## Graphics and sound

- The [design guide](docs/design.md) has the direction, the palettes, the limits for light and color, and a list of what
  to look at for each kind of change. `scripts/palette.py update` redraws the pictures there after a change to a color.
- Models, textures, animations and most sound effects are generated by code from numbers in the repository
  ([Drawn from code](docs/graphics.md#drawn-from-code)). Don't add downloaded assets. The music and the
  [sounds of the skills](docs/sound.md#the-recordings-of-the-skills) were made for the game with open models.
- A material has one implementation, which all lands share. Reuse `PrintStrokes` for water, `LayCobbles`,
  `AddStones` and `AddShaft` for stone, `GrowTree` and `AddFir` for trees, and `GrowCreepers` for climbing plants.
- A second state of a material, such as faster water, is a parameter of the same drawing. Blending two drawings
  shows a seam.
- Lands differ in biome and share the [art style](docs/art-styles.md). Compare a new land with the Meadows.
- The wind-up of an attack shows on the attacker and the landing shows as an effect, without markers on the ground.
- Feet stay planted through an attack by inverse kinematics, and the body moves by steps.
- Check a visual change in motion, from close up and from a distance, by day and by night.

## Known pitfalls

C++ and platforms

- GCC rejects designated initializers that are out of declaration order. The build has Clang refuse them too
  (`-Werror=reorder-init-list`).
- `windows.h` defines macros such as `VOID` and `near`, which break enum values and variables with those names.
- Compilers evaluate the arguments of a call in different orders. Calls with side effects go in separate statements.
- `IdMap`, which holds the players and the monsters of a world, invalidates references when a unit is added or
  removed.
- The public compile flags of a library reach the code that links it. The SSE4.2 flag of Jolt changed `absl::Hash`
  between the game and protobuf, and is off for that reason.
- A `Position` has a storey beside x, z and the height. A unit sent home by x and z alone lands on the ground inside a
  platform or a tower, where it reaches nobody and nobody reaches it.
- A field of `World` that goes out in each datagram needs a member in `Parts` (`common/protocol/parts.h`) too, which
  puts the datagrams together and leaves out what it doesn't know. The client then reads the default without an error.
- Two types with one name in `namespace nanommo` share the template code made for them. The linker on Linux keeps one
  copy of `std::span<const Note>::operator[]`, which reads the other `Note` with the wrong size in a build without
  optimization. A type in a header gets a name that no other header has, and one for a single file goes in an
  anonymous namespace.
- cpplint derives header guards from the folder name `nanommo`. In a clone with another name, run the lint stage in
  Docker, which sets the name.

Tests and tools

- `ctest` runs a process per test. A test that relies on the setup of another one passes in the full binary and
  fails there.
- `Lands()` and `Gates()` are empty until the content is loaded, and loading it again invalidates references into them.
- A change in `data/` needs two test programs, `nanommo_content_tests` and `nanommo_content_graph_tests`. The second one
  finds what no new player can reach.
- Git merges two entries with the same id in `data/` without a conflict. Look for duplicates after a rebase, which
  the content checks also refuse.
- Translations are looked up by kind and id. Run `scripts/po.py extract` and `scripts/po.py update` after a change to
  a name, an id or a string that players see.
- `scripts/gdb/nanommo.py` reads the members of `World` and other classes by name. Search it when renaming or moving
  one.
- A new header with `///` comments needs an area in `docs/theme/api.yml`, or the docs build fails.

Rendering

- A shader that doesn't compile shows up in the log while the game goes on. The test `Glsl.EachShaderCompiles` fails
  on it.
- WebGL refuses a struct picked with `a ? b : c`, which desktop drivers take. A browser leaves out what such a shader
  draws. The test `Glsl.NoStructIsChosenByATernary` fails on it.
- A vertex buffer that is written while the GPU still reads it stops the main thread until the GPU is done, and no
  timer of ours names that. Write into the next one of a ring, as `Window` has for raylib's batch. `sample` on macOS
  shows the wait as `semaphore_wait_trap` under `glBufferSubData`.
- `rlSetBlendMode` draws the pending batch, which unbinds the current shader. Call it before `rlEnableShader`.
- In a browser, a question to the driver waits until the GPU process has done all work before it, up to 0.7 s on a first
  visit. `GetShaderLocationAttrib` is one, which is why a shader names the places of the attributes in a `layout`.
- A vertex attribute at location -1 is a silent error on a desktop and can crash a browser. Open the
  [web build](docs/web.md) after a change to meshes or shaders.
- The web build can't wait inside a virtual call, a callback or a `std::function` (`ASYNCIFY_IGNORE_INDIRECT`). Work
  that blocks goes through `MainLoopQueue::Start`. raylib's `GetClipboardText` waits, and
  [the page reads the clipboard](docs/web.md#keys-and-the-clipboard) from the `paste` event.

## Docs

- The page in `docs/` that describes a behavior changes in the same pull request. A page covers one topic.
- Pages are technical and in the present tense, with numbers, limits and file names in tables. They leave out
  walkthroughs of the interface.
- Headings use the common engineering term, such as "Lag compensation".

## Pull requests

- Branch from `main` and keep a pull request to one change.
- Fill in [the template](.github/pull_request_template.md), with what changes and why, how it was tried, and the
  checklist. Tick the checks that ran, and say which ones didn't.
- A change that players can see requires a screenshot from the running game, which covers the interface, figures,
  items, lands, effects, shaders and the entries in `data/` behind them. Add one of before when it changes what was
  there, and a short video for movement. An agent that can't take or upload one asks the person for it, and doesn't
  tick that box of the template.
- Add `Closes #N` when it resolves an issue.
- The version in `CMakeLists.txt` and `CHANGELOG.md` change in the pull request of a release
  ([Versions and dependencies](docs/releases.md)).
