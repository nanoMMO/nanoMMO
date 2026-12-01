# 56. Debug with gdb in Linux containers, on a debug build of its own

## Status

Accepted

## Context

By episode 107, the servers had logs, metrics, traces, profiles, Tracy and the sanitizers, and each
says what the code chose to say or how long it took. None stops a process to show its threads, its
stacks and its variables at a moment, which is what a debugger does.

The servers ship in Linux containers, built with GCC 15 on Ubuntu 26.04
([0004](0004-build-test-and-check-in-docker.md)), and the release build has no debug information.
Its server is 8.5 MB, with no `.debug_` sections. The game is made on Macs with Apple's chips, where
gdb doesn't run, and LLDB is Apple's debugger.

## Decision

- We debug with Ubuntu's gdb, in the Dockerfile's `debug` stage, built on the `build` stage so the
  sources are at the paths the compiler saw, with gdbserver and `libc6-dbg`. The image isn't
  deployed.
- The `debug` preset builds what we debug at `-O0`, with `-g3` and `-gz`, in `build-debug/`. Every
  build has frame pointers already, from `CMakeLists.txt`.
- `.gdbinit` holds gdb's settings for the game, and `scripts/gdb/nanommo.py` prints our own types,
  a player, a monster and a world as a line each and a protobuf message as its name, with `pb` to
  print one as text. The printers read memory alone, so they work on a core. As the image is
  built, gdb runs a test and checks what they say (`GdbPrinters.Server`).
- `compose.debug.yaml` runs the worlds from that image, with `SYS_PTRACE`, which attaching needs on
  Ubuntu's kernel, seccomp turned off, so that gdb can turn off address randomisation, and no limit
  on cores. The production files don't read it.

## Alternatives considered

- LLDB everywhere, as on the Mac. Apple's lldb reaches a Linux build through gdbserver, but on
  GCC's debug information, in a small program built the way the game is, a breakpoint on a
  function's name stopped before the function had stored its arguments, and printed them wrong,
  and lldb couldn't read GCC 15's `std::string`. gdb reads GCC's own output.
- The release images built with `-g`, so that a production core has its symbols. Every image would
  carry the debug information to each server, for crashes we haven't had, and `-O2`'s code moves
  and drops variables, so stepping through it says less. Keeping the release build's debug
  information apart is the better way to that, and it's left for later.
- An IDE's debugger, such as VS Code's or CLion's. Each is a front end with gdb or lldb underneath,
  set up its own way, and the commands are the same ones the IDE sends.
- Docker's own seccomp profile, with `set disable-randomization off` in `.gdbinit`. It keeps the
  profile, at the cost of addresses that change from one run to the next. The override is for a
  machine of our own, and stays out of production, so seccomp goes off there alone.

## Consequences

- The debug image is about 6.4 GB, a second build of the game, which CI builds with the slow
  checks, at night in a private repository. Its objects have a ccache of their own.
- At `-O0`, the debug server is slower than the release one, so it runs with a few dozen bots.
- A breakpoint in a live world stops all of it. Past ten seconds, its players' leases run out and
  Consul's check goes critical, which [Debugging](../debugging.md#what-a-stop-does-to-the-world)
  says.
- The printers read libstdc++'s strings and maps as GCC 15 lays them out, and a later GCC could
  change that, which the check would find as the image is built.
- A crash in production leaves a core without debug information. Reading it would need the release
  build's kept apart, with `objcopy --only-keep-debug`, which we don't do yet.
