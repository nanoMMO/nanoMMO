# Code style and checks

## Code style

The code follows [Google's C++ style guide](https://google.github.io/styleguide/cppguide.html), laid
out by clang-format and checked by cpplint. `docker build --target lint .` runs both, as CI does, with
`scripts/po.py check`, which checks that the translation template (client strings and server
sentences) and each language file are up to date, and that the client can show each translation
([Translations](translations.md#the-workflow)).

clang-format sorts the includes too, in the guide's blocks of the file's own header, C system
headers, the C++ standard library, other libraries' headers and the project's own
(`IncludeCategories` in `.clang-format`). Google's preset alone took a library's header in angle
brackets, such as `<imgui.h>`, for a C system header, and put absl's among the project's, so the
file names those libraries, while `includeorder=standardcfirst` in `CPPLINT.cfg` has cpplint check
the same order. An editor that formats on save with clang-format or clangd reads `.clang-format`, and
`scripts/format.sh` lays out the C++ files changed since the last commit, or all of them with
`--all`, with clang-format 18 from `CLANG_FORMAT` or the `PATH`.

| Block | Holds |
|---|---|
| 1 | The file's own header, `client/ui/map.h` for `client/ui/map.cc` |
| 2 | C system headers, such as `<unistd.h>` and `<sys/time.h>` |
| 3 | The C++ standard library, such as `<vector>` |
| 4 | Other libraries and platforms, those in angle brackets first (`<imgui.h>`, `<raylib.h>`, `<openssl/ssl.h>`, `<jni.h>`), then those in quotes (`"absl/..."`, `"asio/..."`, `"gtest/..."`) |
| 5 | The project's own, under `client/`, `server/`, `common/`, `gateway/` and `tools/` |

A comment takes a line, or two where the reason needs it, and says what the code can't, such as a
unit, the thread a function runs on, what happens on an error, or why the code does something odd. It
is technical, in the present tense, and uses the common name of a technique, such as delta
compression. A comment that repeats a name is left out, and tests have none, since their names say
what they check.

In headers the comments of public classes and functions start with `///`, which the
[API reference](api/index.md) is made from. Where three or more parts exchange data, the class that
owns the flow has an ASCII diagram in its comment, as `Server` has for the tick in
`server/net/server.h`, with the real names of the messages, keys and functions. The diagram goes in a
fenced code block, which keeps its spaces on the API pages.

[Patterns in the code](patterns.md) lists the design patterns that the code follows, with where to read
about them, and [Algorithms in the code](algorithms.md) does the same for the algorithms of Sedgewick and
Wayne's *Algorithms, 4th Edition*.

Statics and globals with a destructor live in `absl::NoDestructor`, which the guide asks for, since
they aren't destroyed at exit while other threads may still read them. Clang's
`-Wexit-time-destructors`, which clang-tidy turns on (`ExtraArgs` in `.clang-tidy`), finds a new one.

State belongs to an object that is passed to its users, and clang-tidy reports a global variable that can
change (`cppcoreguidelines-avoid-non-const-global-variables`). The few that remain stand under a
`NOLINTNEXTLINE` with their reason, such as raylib's audio callback, which takes no pointer to the mixer.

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
each job with a fresh one and moves its ccache in and out of the GitHub cache around its builds.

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

AddressSanitizer catches access outside an allocation, while a grid column past the end of its row
is still inside the array, in the next row. `Grid`, the view through which the terrain and the
client read grids (`common/terrain/terrain.h`), checks each index against its own row or column and
stops the program with abseil's `CHECK` in all builds.

ThreadSanitizer's shadow memory clashes with the kernel's addresses when the kernel randomises them
with more than 28 bits. Docker Desktop's kernel uses 18, and Ubuntu's 32 or 33, as on GitHub's
runners or in a Colima VM. There, lower it once after the machine starts.

```bash
docker run --rm --privileged alpine sysctl -w vm.mmap_rnd_bits=28
```

ThreadSanitizer sees thread starts, and the locks and atomics in code it built. Under it, httplib
resolves names without the thread glibc starts for that, and `tsan.supp` suppresses Mesa's threads,
since Mesa draws the client tests in Docker and orders its threads in code ThreadSanitizer can't
follow.

`compose.sanitize.yaml` runs the login server, the world server, its Campus Martius, the saver, the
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

A fuzzer that breaks a check stops, prints the input and saves it as `crash-` plus its hash, which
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
[nanommo.github.io/nanoMMO/coverage](https://nanommo.github.io/nanoMMO/coverage/), from the
public repository, since Pages would expose a private copy's code.

The `coverage` preset links one program at a time (`CMAKE_JOB_POOLS`), which keeps the memory in use
low on GitHub's runners while the compiler still uses all cores.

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
applies on fetch, such as civetweb's fix for a data race on the flag that stops its threads, found by
ThreadSanitizer. A build folder from before the patches moved from `patches/` already has them
applied, and CMake applies them again from the new folder, which GNU patch refuses and macOS patch
reverts. Delete those libraries once, and CMake fetches and patches them afresh.

```bash
rm -rf build*/_deps/raylib-* build*/_deps/prometheus-cpp-*
```

## The docs site

The pages in `docs/` are also a site at
[nanommo.github.io/nanoMMO](https://nanommo.github.io/nanoMMO/), built by MkDocs from
`mkdocs.yml` with Material for MkDocs.

| File | Role |
|---|---|
| `docs/theme/overrides`, `docs/assets/stylesheets/theme.css` | the look, in the game colours, with fonts from `client/assets/fonts` and `docs/theme/fonts` |
| `docs/theme/hooks.py` | adds the postmortems and decisions to the menu, from their folders and the decision index groups, adds the API reference, points links that leave `docs/` at GitHub, and links the files and folders that the text names in backticks |
| `docs/theme/api.py` | makes the API reference, a page per area of the code, from the headers' comments through Doxygen's XML |
| `docs/theme/api.yml` | the API reference's areas, with each area's headers and the guide page that explains it |

The API reference is part of the site, in its navigation and its search. Doxygen reads the headers
into XML as the build starts, and `api.py` writes a page for each area that `api.yml` names, with
each class, function and constant that has a comment, its class's own members marked private, in the order of its header, and a link to its
line on GitHub. A qualified name in backticks on a guide page, such as `Players::Save`, links to its
entry when one entry has that name. A link such as `[the world](api:server/world/world.h)` or
`[Copies::Join](api:Copies::Join)` names an entry outright, and fails the build once the entry is
gone, as does a header in none of the areas or in two.

The path of a file or a folder in backticks, such as `server/net/session.h`, links to it on GitHub in a
new tab, as long as it exists. A name without its folder, such as `session.h`, does too when one file
has that name, or when one is in the folder of the file named before it on the page.

A broken link, to a page or a heading, fails the build. `docker build --target docs --output site .`
builds the site, which CI publishes with the coverage report from the public repository. The build in
Docker has no git and leaves some folders out, which is why CI writes the list of files to
`docs/theme/files.txt` before it, with `git ls-files`. To preview
while writing, run MkDocs from its own virtual environment, with Doxygen installed for the API
reference.

```bash
python3 -m venv ~/.venvs/mkdocs
~/.venvs/mkdocs/bin/pip install mkdocs==1.6.1 mkdocs-material==9.8.2
brew install doxygen  # or apt install doxygen
~/.venvs/mkdocs/bin/mkdocs serve
```
