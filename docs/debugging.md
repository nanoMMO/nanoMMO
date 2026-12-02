# Debugging with gdb

The logs say what the code chose to say, and the metrics, the traces and Tracy say how long things
took. A debugger stops a process and shows it as it is at that moment, with its threads, each
thread's stack of calls and the variables in them, and lets it go on a line or a function at a
time. The servers ship in Linux containers, built with GCC, so we debug them with gdb, in a Linux
container with the same build, and the client too, on a display of its own there. gdb doesn't run
on a Mac with Apple's chips, and the Docker image is the same on a Mac and on Ubuntu. On a Mac,
LLDB debugs the client built there.

## The debug build

The release build, which the servers and the client ship as, has no debug information. The
`debug` preset builds the server, the client and their tests for a debugger, in `build-debug/`.

```bash
cmake --preset debug
cmake --build --preset debug
```

It compiles at `-O0`, so each line runs where it was written and each variable is there to print,
with `-g3`, the debug information with the macros' definitions too, and `-gz`, which compresses
it. The release server is 8.5 MB. The debug server is 75 MB, and would be 153 MB without `-gz`, and
`build-debug/` takes 2.7 GB. All the builds have frame pointers, the libraries' too, from
`CMakeLists.txt`, so the preset doesn't ask for them, and gdb, perf and the sanitizers can walk the
stacks. `ctest --preset debug` runs the tests of what it built.

## The debug image

The Dockerfile's `debug` stage builds the debug preset on top of the `build` stage, so the image
has both builds, with the sources at `/src`, where the compiler saw them, and gdb can show each
line. It's the build image, about 6.4 GB, and it isn't deployed.

```bash
docker build --target debug -t nanommo-debug .
docker run --rm -it nanommo-debug gdb -q --args build-debug/bin/nanommo_server_tests --gtest_filter='World.Kills*'
```

It has gdb, gdbserver, which lets a debugger elsewhere drive a program here, `libc6-dbg`, which
names the C library's frames, which show as `??` without it, and xdotool, which presses keys on
a virtual display. The debug build compiles through a
ccache mount of its own, as its objects would push the release build's out of the one they share.
As the image is built, gdb runs one of the world's tests to a blow and checks what the printers
below say about the player, the monster and the world, and one of the client's interpolation's
tests (`GdbPrinters.Server` and `GdbPrinters.Client`, from `scripts/gdb/check.py`). CI builds the image with the slow checks, at night in a private
repository.

## gdb's settings

gdb reads `.gdbinit` in the folder it starts in, once it's been told the folder is safe, which the
debug image tells it for `/src`. On a Linux machine of your own, add this line to
`~/.config/gdb/gdbinit`, with the folder you cloned to.

```
add-auto-load-safe-path ~/nanoMMO/.gdbinit
```

It prints a struct a field to a line, and protobuf's messages without their static members, which
are the same in each message. It doesn't announce each thread that starts or ends, and it keeps the
commands of one session for the next, in `.gdb_history`. `step` goes into our functions and over
those of the standard library and of the libraries FetchContent fetched, such as `std::min`, which
gdb says in two lines as it starts.

## Printers for our own types

A player or a monster is a struct of 40 fields, and a world holds maps of them, which `print` would
show in full. `scripts/gdb/nanommo.py`, which `.gdbinit` loads, prints each as a line.

| Type | Prints as |
|---|---|
| `nanommo::Player` | `bot1, 65 health, kRun at (4.0, -37.2), target 4` |
| `nanommo::Monster` | `kind 4, 5878 of 6000 health, kAttack at (9.4, -44.7), prey 20` |
| `nanommo::World` | `30 players, 122 monsters, 8 NPCs, step 1998 at 99.90 s` |
| `nanommo::Interpolation` | `20 snapshots, from 1796158529.23 to 1796158530.43 s` |
| `nanommo::Interpolation::Snapshot` | `at 5.10 s, 2 players, 0 monsters` |
| `nanommo::Figure` | `you (1), MOTION_IDLE at (0.0, 1.8, 0.0)` |
| A protobuf message | `<nanommo.items.Weapon, pb to see it>` |

`print/r` prints the struct as it is. `pb` prints a message as text, with the program's own
`DebugString`, which runs in the program, so the program has to be running. protobuf starts that
text with a line of its own, `goo.gle/debugproto`, so that programs don't parse it as text format,
and `pb` leaves the line out. `$monster(world, id)` and `$player(world, id)` find one in a world's
map by its id, as it is in memory, so that `watch -l $monster(*this, 7).health` stops wherever its
health changes. The printers and the two functions read memory and don't call into the program, so
they work on a core too.

## A running server

`compose.debug.yaml` runs the worlds from the debug image, on top of `compose.yaml`, on a machine of
your own and not on a server. `compose.prod.yaml` and `scripts/deploy.sh` don't read it.

```bash
export COMPOSE_FILE=compose.yaml:compose.debug.yaml
docker compose up -d --wait server
BOTS=30 docker compose --profile load up -d bots
docker compose exec server gdb -q -p 1
```

The server runs as root there, as the build image has no user of its own, and gdb attaches to it
as root. On Ubuntu, the kernel's Yama lets a process trace one it didn't start if it has the
`SYS_PTRACE` capability, which the file gives the server. Docker Desktop's kernel has no Yama and
needs none. Docker's seccomp profile refuses the call gdb's `run` makes to turn off address
randomisation, so the file turns seccomp off for these containers, and each run of a program has
the same addresses. Cores can be as big as the process, and `cores/` is the folder for them on
this machine.

The debug server is slower than the release one, as none of it is optimised. With 30 bots, a tick
took 4 ms on a Mac, so keep to a few dozen.

### What a stop does to the world

A breakpoint stops the whole server, all of its threads. The world's thread doesn't tick while it's
stopped, and the clients carry their own player on and stop the others after a tenth of a second.
When it goes on, the world finds it's behind and lets the ticks it missed go, "5.994477215s
behind, so the ticks missed are let go" after six seconds, and each player's inputs past the last
five are gone. Past ten seconds, the players' leases in Redis run out, and the server drops those
it can't renew, "dropped bot11 without saving them, as their lease isn't this instance's any more",
and Consul's check of the world goes critical. Keep a stop on a live server short, or use a
breakpoint that doesn't stop it.

- `break server/world.cc:1146 if id == 14` stops for one player, with the id the log gives as they
  join, "bot14 joined, as player 14". `break nanommo::World::Act if id == 14` would take the
  monsters' `Act` too, which has no `id`, and gdb turns that location off.
- `dprintf server/world.cc:1608,"%s hit monster %u, %d left\n", $_as_string(player.name), monster_id, monster.health`
  prints a line each time it's reached and goes on. Each one still stops the server for gdb to
  print. With 30 bots on a boss, it printed 128 lines in six seconds, and the tick took 17.6 ms on
  average, where it had taken 4.
- SIGINT, from `^C` or `kill -INT 1`, stops the server and isn't passed on to it, as gdb keeps it
  by default, so the server doesn't shut down.

`info threads` names each thread. The world's is the main one, `nanommo_server`. Consul's is
`consul`, the tracer's `tracer` and the storyteller's sixteen `storyteller`, which they name
themselves (`server/threads.h`), and civetweb's are `civetweb-master` and `civetweb-worker`.
`top -H` and perf show the same names.

### Where an exception comes from

`catch throw` stops where an exception is thrown, before a `catch` takes it, with the stack that
threw it. A second server in the same container finds the metrics' port taken, and civetweb throws
in `CivetServer`'s constructor, under `prometheus::Exposer`'s and `main`.

```bash
docker compose exec server gdb -q -ex 'catch throw' --args build-debug/bin/nanommo_server 7790
```

## Cores

A core is a process's memory, written to a file, which gdb reads as if the process had just
stopped. `gcore cores/ember-hurt` in gdb writes one of the process it's attached to, as it is at
that moment, and the process goes on. The debug server's was 645 MB. A crash writes one when the
shell's limit allows it, `ulimit -c unlimited`, which the override's `core: -1` lets it raise.

```bash
gdb -q build-debug/bin/nanommo_server cores/core
```

`bt` shows where it was, and `print $_siginfo._sifields._kill.si_pid` which process sent the
signal. The printers work on a core, and `pb` doesn't, as the program isn't running.

Where a crash's core goes is the kernel's `core_pattern`, which a container shares with its host.
On Docker Desktop it's `core`, a file named `core` in the process's folder. On Ubuntu, it's a pipe
to apport, and on hosts with systemd, to `systemd-coredump`, which run on the host, outside the
container, and keep the core there (`coredumpctl list`).

A crash in production would leave a core of the release build, which has no debug information, and
gdb could say little more than the functions' names. Reading one would need the release build's
debug information kept apart, with `objcopy --only-keep-debug`, which we don't do yet.

## The client

`compose.debug.yaml`'s `client` service runs gdb on the debug client, offline, so that it has the
world's rules too and needs no servers, under `xvfb-run`, which gives it a display that nobody sees.
Docker's init runs first, as `xvfb-run` as a container's first process waits for its X server
forever. Mesa draws it on the CPU, with a thread for each core, and the `-O0` client draws about
16 frames a second there.

```bash
docker compose run --rm client
(gdb) run
```

`^C` stops it wherever the main thread is, often inside Mesa, so `thread 1` and
`frame function main` find the frame loop. A breakpoint in the loop, or in something it calls each
frame, stops each frame. `break nanommo::HotbarKey` stops each time the hotbar asks for a key,
pressed or not, and `break client/input.cc:62` when a key is pressed. xdotool presses one on the
display, held longer than a frame, as raylib misses a press that comes and goes between two.

```bash
xdotool keydown 1 sleep 0.4 keyup 1
```

`finish` out of `HotbarKey` gets back to `Hotbar::Build`, and can't show the `std::optional<int>`
it returned, "Cannot access memory at address 0x101010101010101", with this build on Arm. `next`,
then `print key`, shows it. `tbreak` stops once and goes, and `start` is a `tbreak main` and a
`run`.

The interpolation has its own lines. `break client/interpolation.cc:123` stops in `Shown` once it
knows `then`, the time on the server's clock it draws at, kDelay behind the newest world.
Line 121 has a second place, in the lambda, where `snapshots_` isn't there to print.

```
dprintf client/interpolation.cc:123,"then %.3f, newest %.3f, %lu snapshots\n", then, snapshots_.back().sent, snapshots_.size()
```

The client handles no signals, where the server has its `signal_set`. gdb keeps SIGINT from it by
default (`info signals SIGINT`), and after `handle SIGINT nostop noprint pass`, `^C` ends it.
`catch signal SIGTERM` stops as one arrives, and `signal 0` goes on without it.

## gdbserver

gdbserver runs a program for a debugger elsewhere, which has the symbols and talks to it over a
port. It's the way to debug the client on a phone, or a server on another machine.

```bash
docker compose run -d --service-ports --name client-remote client gdbserver :2345 build-debug/bin/nanommo_client --offline
docker compose run --rm --entrypoint gdb client -q -ex 'target remote client-remote:2345' build-debug/bin/nanommo_client
```

The second runs gdb as the container's first process, with `--entrypoint gdb`, so that `^C` goes to
gdb and not to the shell of `xvfb-run`, which the service starts otherwise.

gdb warns that reading the program's libraries over the port is slow, which `set sysroot` would
save, and `^C` goes over the wire to stop it. `detach` lets it go on, and
`docker rm -f client-remote` ends it.

## LLDB on a Mac

On a Mac, the debugger is LLDB, from Xcode's Command Line Tools. The client built on the Mac, with
Apple's Clang and libc++, is LLDB's own ground, and its commands are much like gdb's.

```bash
cmake --preset debug
cmake --build --preset debug --target nanommo_client
lldb build-debug/bin/nanommo_client -- --offline
```

`.lldbinit` gives LLDB a line for a player, a monster and one of the client's snapshots, as gdb's
printers do, as summary strings of their fields, without Python. LLDB reads a `.lldbinit` in the
folder it starts in once `~/.lldbinit` allows it, with this line.

```
settings set target.load-cwd-lldbinit true
```

Starting a program under LLDB asks for the developer tools' permission in a dialog until developer
mode is on, which `sudo DevToolsSecurity -enable` turns on once.

LLDB can drive the Linux client through gdbserver, as it speaks the same protocol, with the Linux
binary copied out for its symbols. `.lldbinit` maps `/src`, where the Linux build has its sources,
to the repository's folder on the Mac. On GCC's debug information, LLDB's breakpoint on a
function's name can stop before the function has stored its arguments, and print them wrong, so
give it a line, such as `b interpolation.cc:123`. It can't read GCC 15's `std::string` either.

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
