# Debugging with gdb

Logs, metrics, traces and Tracy show what the code reports and how long it took, while a debugger
stops a process and shows the threads, stacks and variables, and steps it a line or a function at a
time. The servers ship in Linux containers built with GCC, which is why they are debugged with gdb
in a Linux container with the same build, as is the client, on a virtual display there. gdb doesn't
run on Apple silicon, and the Docker image is identical on a Mac and on Ubuntu. On a Mac, LLDB
debugs the client built there.

## The debug build

The release build carries no debug information. The `debug` preset builds the server, the client
and their tests for a debugger, in `build-debug/`.

```bash
cmake --preset debug
cmake --build --preset debug
```

| Flag | Effect |
|---|---|
| `-O0` | each line runs where written, and each variable can be printed |
| `-g3` | debug information including macro definitions |
| `-gz` | compressed debug information |

| Build | Size |
|---|---|
| release server | 8.5 MB |
| debug server | 75 MB (153 MB without `-gz`) |
| `build-debug/` | 2.7 GB |

All builds, libraries included, keep frame pointers from `CMakeLists.txt`, which lets gdb, perf and
the sanitizers walk the stacks without the preset asking. `ctest --preset debug` runs the tests it
built.

## The debug image

The Dockerfile `debug` stage builds the debug preset on top of the `build` stage. The image holds
both builds, with the sources at `/src`, where the compiler saw them, which lets gdb show source
lines. It is the build image, about 6.4 GB, and isn't deployed.

```bash
docker build --target debug -t nanommo-debug .
docker run --rm -it nanommo-debug gdb -q --args build-debug/bin/nanommo_server_tests --gtest_filter='World.Kills*'
```

| Package | Purpose |
|---|---|
| gdb | |
| gdbserver | lets a debugger elsewhere drive a program here |
| `libc6-dbg` | names C library frames, which otherwise show as `??` |
| xdotool | presses keys on a virtual display |

The debug build compiles through a separate ccache mount, since the debug objects would evict the release
build's from a shared one. While the image builds, gdb runs a world test to a blow and checks the
printers' output for the player, the monster and the world, and does the same for a client
interpolation test (`GdbPrinters.Server` and `GdbPrinters.Client`, from `scripts/gdb/check.py`). CI
builds the image with the slow checks, nightly in a private repository.

## gdb's settings

gdb reads `.gdbinit` in the folder it starts in once that folder is marked safe, which the debug image
does for `/src`. On your Linux machine, add this line to `~/.config/gdb/gdbinit`, with the folder
you cloned to.

```
add-auto-load-safe-path ~/nanoMMO/.gdbinit
```

- Structs print a field per line, and protobuf messages print without their static members.
- Thread start and exit messages are off.
- Command history persists across sessions in `.gdb_history`.
- `step` enters our functions and steps over those of the standard library and of FetchContent
  libraries, such as `std::min`, which gdb reports in two lines at start.

## Printers for our types { #printers-for-our-own-types }

A player or a monster is a struct of 40 fields, and a world holds them in `IdMap`s, which `print` would
dump in full. `scripts/gdb/nanommo.py`, loaded by `.gdbinit`, prints each as one line.

| Type | Prints as |
|---|---|
| `nanommo::Player` | `bot1, 65 health, kRun at (4.012, -37.240), target 4`, to the millimetre |
| `nanommo::Monster` | `kind 4, 5878 of 6000 health, kAttack at (9.400, -44.731), prey 20` |
| `nanommo::World` | `30 players, 122 monsters, 8 NPCs, step 1998 at 99.90 s` |
| `nanommo::Interpolation` | `20 snapshots, from 1796158529.23 to 1796158530.43 s` |
| `nanommo::Interpolation::Snapshot` | `at 5.10 s, 2 players, 0 monsters` |
| `nanommo::Figure` | `you (1), MOTION_IDLE at (0.0, 1.8, 0.0)` |
| A protobuf message | `<nanommo.items.Weapon, pb to see it>` |

| Command | Does | On a core |
|---|---|---|
| `print/r` | prints the raw struct | yes |
| `pb` | prints a message as text with the program's `DebugString`, minus protobuf's `goo.gle/debugproto` first line | no, it runs in the program |
| `$monster(world, id)`, `$player(world, id)` | finds one in a world's `IdMap` by id, in memory | yes |

`watch -l $monster(*this, 7).health` stops wherever that health changes. The printers and the two
functions read memory without calling into the program.

## A running server

`compose.debug.yaml` runs the worlds from the debug image, on top of `compose.yaml`, for your
machine. `compose.prod.yaml` and `scripts/deploy.sh` don't read it.

```bash
export COMPOSE_FILE=compose.yaml:compose.debug.yaml
docker compose up -d --wait server
BOTS=30 docker compose --profile load up -d bots
docker compose exec server gdb -q -p 1
```

- The server runs as root, since the build image has no user, and gdb attaches as root.
- On Ubuntu, Yama lets a process trace one it didn't start when it has `SYS_PTRACE`, which the file
  grants. Docker Desktop's kernel has no Yama.
- Docker's seccomp profile refuses the call gdb's `run` makes to disable address randomisation, which
  is why the file turns seccomp off for these containers, and runs get the same addresses.
- Cores can be as large as the process, and `cores/` holds them on this machine.

The debug server is unoptimised and slower. With 30 bots a tick took 4 ms on a Mac, and a few
dozen bots is a sensible limit.

### What a stop does to the world

A breakpoint stops all server threads. The world thread doesn't tick, and clients carry their
player on and stop the others after 0.1 s.

| When | Effect |
|---|---|
| on resume | the world drops the missed ticks, logging "5.994477215s behind, so the ticks missed are let go" after six seconds, and player inputs beyond the last five are lost |
| past 10 s stopped | player leases in Redis expire, the server drops those it can't renew ("dropped bot11 without saving them, as their lease isn't this instance's any more"), and Consul's check of the world goes critical |

Keep stops on a live server short, or use breakpoints that don't stop it.

- `break server/world/world_players.cc:16 if id == 14` stops for one player, with the id the log prints on
  join, "bot14 joined, as player 14". `break nanommo::World::Act if id == 14` would also match the monster
  `Act`, which has no `id`, and gdb disables that location.
- `dprintf server/world/world_combat.cc:520,"%s hit monster %u, %d left\n", $_as_string(player.name), monster_id, monster.health`
  prints a line and continues, though the server still stops for gdb to print. With 30 bots on a
  boss it printed 128 lines in six seconds, and the average tick went from 4 ms to 17.6 ms.
- SIGINT, from `^C` or `kill -INT 1`, stops the server without reaching it, since gdb keeps it by
  default, and the server doesn't shut down.

`info threads` shows thread names, which the threads set themselves (`server/telemetry/threads.h`), and which
`top -H` and perf show too.

| Thread | Name |
|---|---|
| world (main) | `nanommo_server` |
| Consul | `consul` |
| tracer | `tracer` |
| storyteller (16) | `storyteller` |
| civetweb | `civetweb-master`, `civetweb-worker` |

### Where an exception comes from

`catch throw` stops where an exception is thrown, before a `catch` takes it, with the throwing stack.
A second server in the same container finds the metrics port taken, and civetweb throws in the
`CivetServer` constructor, under `prometheus::Exposer`'s and `main`.

```bash
docker compose exec server gdb -q -ex 'catch throw' --args build-debug/bin/nanommo_server 7790
```

## Cores

A core is a process's memory written to a file, which gdb reads as if the process had just stopped.
In gdb, `gcore cores/ember-hurt` writes one of the attached process and lets it continue. The debug
server's was 645 MB. A crash writes one when `ulimit -c unlimited` allows it, which the override's
`core: -1` permits.

```bash
gdb -q build-debug/bin/nanommo_server cores/core
```

`bt` shows where it was, and `print $_siginfo._sifields._kill.si_pid` the process that sent the
signal. The printers work on a core, while `pb` doesn't.

The kernel's `core_pattern`, shared by a container with the host, decides where a crash's core goes.

| Host | `core_pattern` |
|---|---|
| Docker Desktop | `core`, a file in the process's folder |
| Ubuntu | a pipe to apport, on the host |
| systemd hosts | a pipe to `systemd-coredump`, on the host (`coredumpctl list`) |

A production crash would leave a core of the release build, without debug information, from which
gdb could get little beyond function names. Reading one would need the release debug information
kept apart with `objcopy --only-keep-debug`, which isn't done yet.

## The client

The `client` service of `compose.debug.yaml` runs gdb on the debug client offline, which gives it the
world rules without servers, under `xvfb-run` for a display nobody sees. Docker's init runs first,
since `xvfb-run` as a container's first process waits for the X server indefinitely. Mesa draws on
the CPU with a thread per core, and the `-O0` client draws about 16 frames a second.

```bash
docker compose run --rm client
(gdb) run
```

- `^C` stops wherever the main thread is, often inside Mesa, and `thread 1` with
  `frame function main` finds the frame loop.
- A breakpoint in the loop, or in something it calls per frame, stops each frame.
  `break nanommo::HotbarKey` stops whenever the hotbar asks for a key, pressed or not, and
  `break client/platform/input.cc:62` on a key press.
- xdotool presses keys on the display. Hold them longer than a frame, since raylib misses a press
  that starts and ends between two.

```bash
xdotool keydown 1 sleep 0.4 keyup 1
```

`finish` out of `HotbarKey` returns to `Hotbar::Build` and can't show the `std::optional<int>` it
returned ("Cannot access memory at address 0x101010101010101", with this build on Arm). `next`, then
`print key`, shows it. `tbreak` stops once, and `start` is `tbreak main` plus `run`.

`break client/net/interpolation.cc:123` stops in `Shown` once it knows `then`, the server-clock time it
draws at, kDelay behind the newest world. Line 121 has a second location, in the lambda, where
`snapshots_` isn't available.

```
dprintf client/net/interpolation.cc:123,"then %.3f, newest %.3f, %lu snapshots\n", then, snapshots_.back().sent, snapshots_.size()
```

The client handles no signals, while the server has a `signal_set`. gdb keeps SIGINT from it by
default (`info signals SIGINT`), and after `handle SIGINT nostop noprint pass`, `^C` ends it.
`catch signal SIGTERM` stops as one arrives, and `signal 0` continues without it.

## gdbserver

gdbserver runs a program for a remote debugger, which holds the symbols and talks to it over a port.
It is how to debug the client on a phone or a server on another machine.

```bash
docker compose run -d --service-ports --name client-remote client gdbserver :2345 build-debug/bin/nanommo_client --offline
docker compose run --rm --entrypoint gdb client -q -ex 'target remote client-remote:2345' build-debug/bin/nanommo_client
```

The second command runs gdb as the container's first process with `--entrypoint gdb`, which sends
`^C` to gdb instead of to the `xvfb-run` shell that the service otherwise starts. gdb warns that
reading libraries over the port is slow, which `set sysroot` would avoid, and `^C` stops the program
over the wire. `detach` lets it continue, and `docker rm -f client-remote` ends it.

## LLDB on a Mac

On a Mac the debugger is LLDB, from Xcode's Command Line Tools. The client built there, with Apple
Clang and libc++, is native ground for LLDB, whose commands are close to gdb's.

```bash
cmake --preset debug
cmake --build --preset debug --target nanommo_client
lldb build-debug/bin/nanommo_client -- --offline
```

`.lldbinit` gives LLDB one-line summaries of a player, a monster and a client snapshot, as summary
strings of their fields without Python. LLDB reads a `.lldbinit` in the folder it starts in once
`~/.lldbinit` has this line.

```
settings set target.load-cwd-lldbinit true
```

Launching a program under LLDB asks for developer tools permission in a dialog until developer mode
is on, which `sudo DevToolsSecurity -enable` turns on once.

LLDB can drive the Linux client through gdbserver, which speaks the same protocol, with the Linux
binary copied out for the symbols. `.lldbinit` maps `/src`, where the Linux build has the sources, to
the repository folder on the Mac. On GCC debug information, an LLDB breakpoint on a function name can
stop before the function stores the arguments and print them wrong, which a line breakpoint such as
`b interpolation.cc:123` avoids. LLDB also can't read GCC 15's `std::string`.

```bash
mkdir -p build-linux
docker cp client-remote:/src/build-debug/bin/nanommo_client build-linux/
lldb build-linux/nanommo_client
(lldb) gdb-remote 2345
```

| gdb | LLDB |
|---|---|
| `break input.cc:62` | `b input.cc:62` |
| `run` | `r` |
| `bt` | `bt` |
| `info locals` | `v` |
| `print slot` | `p slot` |
| `finish` | `finish` |
| `watch -l monster.health` | `watchpoint set expression -- &monster.health` |
| `info threads` | `thread list` |
| `continue` | `c` |
| `target remote :2345` | `gdb-remote 2345` |
