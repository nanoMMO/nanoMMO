# Code style and checks

## Code style

The code follows [Google's C++ style guide](https://google.github.io/styleguide/cppguide.html), laid
out by clang-format and checked by cpplint. `docker build --target lint .` runs both, as CI does, with
`scripts/po.py check`, which checks that the translation template (client strings and server
sentences) and each language file are up to date, and that the client can show each translation
([Translations](translations.md#the-workflow)), and `scripts/layers.py` ([Layers](#layers)).

The same stage runs `scripts/palette.py check`, which compares the pictures of the [design guide](design.md) with the
colors in `data/` and in the interface, and `scripts/shop.py`, which checks every id and name in `web/config/shop.php`
against `data/items.txtpb`. For items the Merchant also sells, the price in aurei must match
`data/npcs.txtpb`. The shop can sell items the Merchant doesn't carry.

clang-format sorts the includes too, in the guide's blocks of the file's header, C system
headers, the C++ standard library, other libraries' headers and those of the project
(`IncludeCategories` in `.clang-format`). Google's preset alone took a library's header in angle
brackets, such as `<imgui.h>`, for a C system header, and put absl's among the project's, so the
file names those libraries, while `includeorder=standardcfirst` in `CPPLINT.cfg` has cpplint check
the same order. An editor that formats on save with clang-format or clangd reads `.clang-format`, and
`scripts/format.sh` lays out the C++ files changed since the last commit, or all of them with
`--all`, with clang-format 18 from `CLANG_FORMAT` or the `PATH`.

| Block | Holds |
|---|---|
| 1 | The file's header, `client/ui/map.h` for `client/ui/map.cc` |
| 2 | C system headers, such as `<unistd.h>` and `<sys/time.h>` |
| 3 | The C++ standard library, such as `<vector>` |
| 4 | Other libraries and platforms, those in angle brackets first (`<imgui.h>`, `<raylib.h>`, `<openssl/ssl.h>`, `<jni.h>`), then those in quotes (`"absl/..."`, `"asio/..."`, `"gtest/..."`) |
| 5 | Those of the project, under `client/`, `server/`, `common/`, `gateway/` and `tools/` |

The `CMakeLists.txt` files list their sources one per line, sorted by folder, which lets two branches that
add different files merge without a conflict in most cases.

A comment takes a line, or two where the reason needs it, and says what the code can't, such as a
unit, the thread a function runs on, what happens on an error, or why the code does something odd. It
is technical, in the present tense, and uses the common name of a technique, such as delta
compression. A comment that repeats a name is left out, and tests have none, since their names say
what they check.

In headers the comments of public classes and functions start with `///`, which the
[API reference](api/index.md) is made from. Where three or more parts exchange data, the class that
owns the flow has an ASCII diagram in the comment, as `Server` has for the tick in
`server/net/server.h`, with the real names of the messages, keys and functions. The diagram goes in a
fenced code block, which keeps the spaces on the API pages.

The drawings on the pages of the docs come from
[`docs/theme/diagrams.py`](../docs/theme/diagrams.py), and a comment such as `<!-- diagram: skill -->` puts one
on a page. `DIAGRAMS` has the parts of the client and the servers as boxes in columns, and `FLOWS` has the
messages between them as numbered steps, with a lane for each side.

[Patterns in the code](patterns.md) lists the design patterns that the code follows, with where to read
about them, and [Algorithms in the code](algorithms.md) does the same for the algorithms of Sedgewick and
Wayne's *Algorithms, 4th Edition*.

Statics and globals with a destructor live in `absl::NoDestructor`, which the guide asks for, since
they aren't destroyed at exit while other threads may still read them. Clang's
`-Wexit-time-destructors`, which clang-tidy turns on (`ExtraArgs` in `.clang-tidy`), finds a new one.

State belongs to an object that is passed to the code using it, and clang-tidy reports a global variable that can
change (`cppcoreguidelines-avoid-non-const-global-variables`). The few that remain stand under a
`NOLINTNEXTLINE` with their reason, such as raylib's audio callback, which takes no pointer to the mixer.

## Layers

A file includes headers of the same layer and of those below it. `scripts/layers.py` has a table of the folders that
each folder leaves out, and the lint stage fails with the file and the line of an include that reaches up. Tests may
include everything.

```
  client/app/                                          a frame, the session, the keys
     |
  client/ui/                                           windows, the HUD, names and numbers over the figures
     |
  client/render/   client/figures/   client/scenery/   the passes of a frame, and what there is to draw
     |
     |        server/net/                              sockets, services, what each player is sent
     |           |
     |        server/storage/                          MySQL and Redis
     |           |
  server/world/                                        the rules of the game
     |
  common/                                              the content, the terrain, the protocol
```

- `server/world/` leaves out the network and the databases, since the client links the same rules for playing
  [offline](web.md#offline), in a browser and on a phone too (`nanommo_world` in `server/CMakeLists.txt`).
- Figures and lands leave out the interface. A [film](cinema.md) shows them without a HUD.
- `client/platform/` isn't in the table, because the touch controls in it draw with the looks in `client/ui/looks/`.

## Checking the code

`CMakePresets.json` names the builds, which the Dockerfile stages and CI use. `cmake --list-presets=all`
lists them.

| Preset | Folder | Purpose |
|---|---|---|
| `release` | `build/` | the shipped build |
| `asan`, `tsan` | `build-<name>/` | sanitizers |
| `fuzz` | `build-fuzz/` | libFuzzer |
| `tidy` | `build-tidy/` | clang-tidy |
| `coverage` | `build-coverage/` | coverage report |
| `profile` | `build-profile/` | the server with Tracy zones |
| `debug` | `build-debug/` | [Debugging](debugging.md) |

Separate folders keep a switch between presets from rebuilding the other. The checks below build
with Clang 19 or newer, which their presets ask for. On Ubuntu 26.04 `sudo apt install clang`
installs it. Ubuntu 24.04 ships Clang 18, which crashes generating code for the timers' lambdas, and
there the checks run in Docker, whose stages build with Clang 21 from Ubuntu 26.04.

| Repository | On push | Nightly, or by hand (`gh workflow run CI`) |
|---|---|---|
| public (free runners) | tests, clang-tidy, sanitizers, fuzzers, coverage | |
| private (paid minutes) | tests | clang-tidy, sanitizers, fuzzers |

The private repository makes no coverage report. A check that passed on the same tree
is skipped, as after a rebase that moves commits without changing code, and a newer push to a branch
cancels the checks still running for the previous one.

The Dockerfile stages compile through ccache, in a cache mount that outlives the build, which
compiles protobuf and the other libraries once and then what changed. Builds print the hit rate
(`ccache --show-stats`). The mount lives in the Docker build cache on your machine, while CI starts
each job with a fresh one and moves the ccache in and out of the GitHub cache around the builds. Pull
requests start from the cache of `main` and save none, since GitHub keeps 10 GB for a repository and
drops the oldest caches past that. The jobs of `main` save the objects that their builds have used and
drop the others (the `ccache-trim` stage), which keeps the cache of a job at the size of one build.

#### Sanitizers

| Preset | Sanitizers | Finds | Slowdown | On a finding |
|---|---|---|---|---|
| `asan` | AddressSanitizer, UndefinedBehaviorSanitizer | out-of-bounds and use-after-free access, leaks, signed overflow, bad shifts and casts | about 2× | stops at the first |
| `tsan` | ThreadSanitizer | data races | 5–15× | reports and goes on |

Both instrument all code, libraries included. Each has a workflow preset that configures, builds and
runs the tests in one command, and the `sanitize` Docker stage runs one, `asan` by default.

```bash
cmake --workflow --preset asan
docker build --target sanitize .
docker build --target sanitize --build-arg PRESET=tsan .
```

AddressSanitizer catches access outside an allocation, while a grid column past the end of the row
is still inside the array, in the next row. `Grid`, the view through which the terrain and the
client read grids (`common/terrain/terrain.h`), checks each index against the row or column and
stops the program with abseil's `CHECK` in all builds.

ThreadSanitizer's shadow memory clashes with the kernel's addresses when the kernel randomises them
with more than 28 bits. Docker Desktop's kernel uses 18, and Ubuntu's 32 or 33, as on GitHub's
runners or in a Colima VM. There, lower it once after the machine starts.

```bash
docker run --rm --privileged alpine sysctl -w vm.mmap_rnd_bits=28
```

ThreadSanitizer sees thread starts, and the locks and atomics in code it built. Under it, httplib
resolves names without the thread glibc starts for that, and `tsan.supp` leaves out the calls of Mesa
and of LLVM, which compiles Mesa's shaders. Mesa draws the client tests in Docker and orders the
threads in code ThreadSanitizer can't follow. With Mesa alone left out, ThreadSanitizer saw a lock of
LLVM for each compiled shader without the unlock, and it hangs once a thread holds 128 locks.

`ctest` prints the output of a test at the end. The test presets stop a test after 15 minutes, which
makes one that hangs fail with a name and output. The longest takes about three minutes under
ThreadSanitizer on GitHub.

`compose.sanitize.yaml` runs the login server, the world server, the Campus Martius, the saver, the
bots and the tests from the `sanitize` stage, which puts the bots against sanitized servers. CI opens
Campus Martius and sends 30 bots there in `campus` mode, beside 50 in the Meadows, which creates and
destroys field entities under the sanitizers as standards change hands. Findings go to the logs.

```bash
export COMPOSE_FILE=compose.yaml:compose.sanitize.yaml
docker compose up -d --build login server saver campus
docker compose exec -T redis redis-cli SET campus:Ember "$(( $(date +%s) + 600 ))"
docker compose up -d bots
docker compose run -d --rm bots login server 30 10 101 udp campus
docker compose logs server campus bots
```

`PRESET=tsan` in front of the `up` builds them with ThreadSanitizer, and
`docker compose run --rm tests` runs the tests against MySQL, Redis and Consul with the sanitizers on.

#### Fuzzers

The fuzzers in `tools/fuzz/` run under libFuzzer, which comes with Clang, with the sanitizers on. A
fuzzer is a function taking bytes, which libFuzzer calls with inputs mutated from those that reached
new code.

| Fuzzer | Input | Checks |
|---|---|---|
| `stories_fuzzer` | storyteller output | each chat line fits, in whole characters |
| `world_fuzzer` | client messages | players stay in a real place, with health from 0 to their maximum, bag stacks within their limit in existing slots, worn items in their slots, and quests that the content has, unfinished, with kills up to the count asked |

```bash
docker build --target fuzz -t nanommo-fuzz .
docker run --rm nanommo-fuzz build-fuzz/bin/stories_fuzzer -max_total_time=60
docker run --rm nanommo-fuzz build-fuzz/bin/world_fuzzer -max_total_time=60
```

A fuzzer that breaks a check stops, prints the input and saves it as `crash-` plus the hash, which
the fuzzer replays when given that file.

#### clang-tidy

`.clang-tidy` enables the checks for likely bugs, the static analyzer, the thread and performance
checks, and the `google-*` checks of the style guide that clang-format and cpplint leave, such as
explicit constructors and C++ casts, minus a few that flag intended code, and turns findings into
errors. `Coordinate`'s constructor from metres stays implicit on purpose, which lets a place be
written as `{.x = 2.5f}`, under a `NOLINTNEXTLINE` for both cpplint and clang-tidy.
`docker build --target tidy .` runs it on the code, excluding the tests.

#### Coverage

`docker compose run --rm coverage` builds with Clang's counters, runs all tests against MySQL, Redis
and Consul, and writes the report to `site/coverage`. It includes the servers, the bot and the
client, which counts code that no test reaches at zero. CI publishes it with the docs at
[nanommo.github.io/coverage](https://nanommo.github.io/coverage/), from the
public repository, since Pages would expose a private copy's code.

The `coverage` preset links one program at a time (`CMAKE_JOB_POOLS`), which keeps the memory in use
low on GitHub's runners while the compiler still uses all cores.

`ctest` starts a process per test, over 3,000 of them. `LLVM_PROFILE_FILE` ends in `%4m`, which has the
processes of a program add their counts to four files (`build-coverage/profiles/`). A file per process
filled the disk of the runner.

The first page has the totals, a trend across versions, and folders with a bar for the share of
lines run, which open to their files. Files link to their code as llvm-cov draws it, in `files/`,
with run counts per line. `scripts/coverage/report.py` writes the first page from llvm-cov's
`summary.json`, styles llvm-cov's pages like the API docs (`scripts/coverage/coverage.css`, light and
dark), and writes `badge.json`, which the README badge reads, and `badge.svg` for elsewhere.

The trend comes from `history.json`, with a point per version holding lines, functions, branches and
regions run, and the date measured.

- CI fetches the last published history before measuring, and the report adds the measured version,
  replacing that version's point if there is one.
- `scripts/coverage/history.json` is the seed, with versions measured before the history existed,
  from episodes 28 and 29 on. A published point doesn't replace a seed point.
- Without a published history, the trend starts from the seed. When the site doesn't answer, CI on
  `main` stops instead of publishing a history that lacks the versions measured since.
- A local report continues from `site/coverage/history.json`.

#### Patched libraries

`tools/patches/` holds fixes to fetched libraries that their releases don't have yet, which CMake
applies on fetch, such as civetweb's fix for a data race on the flag that stops the threads, found by
ThreadSanitizer. `tools/patches/apply.cmake` applies the list of a library. In a build folder that has
the library already, it takes off the patches that are in and applies the list again, since GNU patch
refuses a patch that is in and macOS' patch reverts it. After a patch changes or goes from the list, delete
the library, and CMake fetches and patches it afresh.

```bash
rm -rf build*/_deps/raylib-*
```

## The docs site

The pages in `docs/` are also the website, [nanommo.github.io](https://nanommo.github.io), built by
MkDocs from `mkdocs.yml` with Material for MkDocs.

| File | Role |
|---|---|
| `docs/theme/overrides`, `docs/assets/stylesheets/theme.css` | the look, in the game colours, with fonts from `client/assets/fonts` and `docs/theme/fonts` |
| `docs/index.md`, `docs/theme/overrides/home.html` | the home page, whose words, links and episodes are in the front matter of `index.md` |
| `docs/theme/overrides/essay.html` | the layout of a page that is read from top to bottom, such as [About](about.md), chosen with `template: essay.html` in the front matter |
| `docs/theme/diagrams.py` | the diagrams, drawn as SVG when the site is built |
| `docs/theme/hooks.py` | adds the postmortems and decisions to the menu, from their folders and the decision index groups, adds the API reference, points links that leave `docs/` at GitHub, and links the files and folders that the text names in backticks |
| `docs/theme/api.py` | makes the API reference, a page per area of the code, from the headers' comments through Doxygen's XML |
| `docs/theme/api.yml` | the API reference's areas, with each area's headers and the guide page that explains it |

The API reference is part of the site, in the navigation and the search. Doxygen reads the headers
into XML as the build starts, and `api.py` writes a page for each area that `api.yml` names, with
each class, function and constant that has a comment, with the private members of a class marked, in the order of the header, and a link to the
line on GitHub. A qualified name in backticks on a guide page, such as `Players::Save`, links to the
entry when one entry has that name. A link such as `[the world](api:server/world/world.h)` or
`[Copies::Join](api:Copies::Join)` names an entry outright, and fails the build once the entry is
gone, as does a header in none of the areas or in two.

The path of a file or a folder in backticks, such as `server/net/session.h`, links to it on GitHub in a
new tab, as long as it exists. A name without a folder, such as `session.h`, does too when one file
has that name, or when one is in the folder of the file named before it on the page.

A broken link, to a page, a heading, a picture or a file of the repository, fails the build.
`docker build --target docs --output site .` builds the site with the coverage report left out. The build
in Docker has no git and leaves some folders out, which is why CI writes the list of files to
`docs/theme/files.txt` before it, with `git ls-files`. Without that list, links to files outside `docs/`
go unchecked. To preview while writing, run MkDocs from a separate virtual environment, with Doxygen
installed for the API reference.

```bash
python3 -m venv ~/.venvs/mkdocs
~/.venvs/mkdocs/bin/pip install mkdocs==1.6.1 mkdocs-material==9.8.2
brew install doxygen  # or apt install doxygen
~/.venvs/mkdocs/bin/mkdocs serve
```

### Accessibility

The `accessibility` job of CI checks the built docs and the page of the browser client against WCAG 2.2 A and AA with
[axe](https://github.com/dequelabs/axe-core), in light and dark, on a computer and on a phone.

```bash
npm ci --prefix tools/accessibility
node tools/accessibility/check.mjs site   # CHROME=/path/to/chrome for another browser
```

It prints the element and the reason of each finding. A diagram of `docs/theme/diagrams.py` and a new color in
`theme.css` are the usual causes, with a contrast under 4.5:1.

### Where it is deployed

The website is deployed from a separate repository,
[nanoMMO/nanommo.github.io](https://github.com/nanoMMO/nanommo.github.io), because GitHub serves an
organization's main address from there. Three branches of it hold the parts of the website.

| Branch | What it has | Pushed by |
|---|---|---|
| `docs` | the home page and the docs | the `docs` job of `.github/workflows/ci.yml`, minutes after a merge |
| `coverage` | the coverage report | the `coverage` job, which compiles all of the code again and takes longer |
| `main` | the pages of the videos | the repository the videos are made in |

Both jobs run on pull requests as well, and push from `main` alone, through `.github/workflows/website.yml`
with a deploy key that the environment `website` holds. A push to a branch there runs the
`.github/compose.py`, which joins the parts, puts the newest three episodes on the home page, and stops the
deployment when an address that the videos link to is missing. Pages that lived under
`nanommo.github.io/nanoMMO/` until December 2026 redirect to their new address.
