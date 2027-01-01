# 68. Pieces that fall off monsters are rigid bodies in Jolt Physics, which the client runs for show

## Status

Accepted

## Context

The monsters are drawn from parts in `data/monsters.txtpb`, balls and limbs on the joints of a rig,
which makes it cheap to leave one part out of a body and draw it somewhere else. The question came
up on 22 December 2026, after the creatures of 0.118.43, whether parts could fall off a monster as
it is hurt, as machines lose their components in Horizon, starting with the skeleton.

A part that falls has to land on the island's ground, roll down a slope, come to rest on a flat side
and lie on the part that fell before it. The client had no rigid bodies to do that with. MuJoCo
walks the spider ([0064](0064-the-spider-walks-with-a-policy-trained-by-ppo-in-mujoco-with-hne-and-run-without-libtorch.md)),
with a model of jointed bodies that is compiled once, while pieces come and go by the second.

The servers decide all that counts in a fight, and a forearm in the grass changes none of it.

## Decision

The client links Jolt Physics 5.7.0, which `CMakeLists.txt` fetches by its archive's hash, and keeps
it behind `client/physics/physics.h`. `Physics` holds one Jolt system per land, with the land's
ground as a height field, convex hulls for shapes and at most 64 bodies (`Physics::kMost`), the
oldest of which goes as one more is dropped.

- The bodies are for show. The servers, the protocol and the client hash stay as they were, and a
  client works out which pieces a monster has lost from the share of its health that the server
  sends (`client/figures/limbs.h`). Two players see the same pieces missing and see them lie in
  different places.
- Jolt is built with RTTI and exceptions on, as the game is, and with AVX, AVX2, LZCNT, TZCNT, F16C
  and FMA off, which leaves SSE 4.2 as what an x86 computer needs. Its object stream, debug
  renderer and profiler are off.
- Jolt's jobs run on the frame's thread, with `JPH::JobSystemSingleThreaded`. A step for a few
  dozen bodies is shorter than waking a second thread, and the browser's client runs the same code
  on a page with or without threads.
- A step's scratch memory is 1 MiB, from `JPH::TempAllocatorImplWithMallocFallback`.
- `Physics::Update` returns before it steps while all its bodies sleep, which is the common case.

`Limbs::Update` among a hundred skeletons takes 0.001 ms of a frame while all of them are whole,
0.012 ms while 10 pieces fall and 0.038 ms while 40 fall, and 0.002 ms once the 40 lie asleep,
on an M4 Pro ([Pieces that fall off monsters](../figures.md#pieces-that-fall-off-monsters)). The
numbers are the medians of a run outside the repo, which called `Limbs::Update` with the hulls of
the skeleton on the ground of the Meadows, and a run beside other work on the same computer took
about twice as long.

## Alternatives considered

- **MuJoCo, which is already linked.** Its model is compiled from a description of all its bodies,
  and a piece that comes off would mean compiling it again or keeping a pool of spare bodies parked
  out of sight. It simulates the spider well because the spider's body is always the same.
- **Bullet or PhysX.** Neither was built here, since the question named Jolt. Jolt documents a
  build from one CMake file for the five platforms of the client, and lets the game pick its job
  system, which matters on a page whose threads may be turned off.
- **A few handwritten lines.** A point that falls and bounces is easy, and looks like one. A bone
  that lands on its end, tips over and comes to rest along a slope needs the contacts and the
  stacking that an engine has.
- **Bodies on the servers.** Each client would then see the same forearm in the same place, for a
  placing per piece per tick in the protocol and a physics step in the world's tick, to agree on
  something that changes no rule.
- **A baked fall.** A clip per piece is cheap to play and ignores the ground it lands on.

## Consequences

- Another library comes into the client's build, at about 3 MB as a static library on macOS.
  Android, Windows, Linux and the browser fetch and build it the same way, and this record was
  written with macOS alone built.
- The link is `PRIVATE`, which keeps Jolt's headers out of what includes the client's. Its compiler
  flags reach the client's sources on x86 with GCC and Clang, as `-msse4.2 -mpopcnt`.
- `.clang-format` names Jolt's headers, since `Jolt/Jolt.h` has to come before the rest of them.
- The cap is on bodies in a land, for all the monsters in sight together. At 48 loose pieces
  (`Limbs::kMany`) the oldest crumble early, which is how a crowd of dying skeletons stays under
  it.
- The height field holds a body that is over it. A thin bone that lands on its end can turn its
  middle under the ground in one step, which one forearm in forty did in the first runs, and
  `Physics` turns a body at two turns a second at its fastest and puts one whose middle is under
  the ground back on it.
- Pieces fall through figures, trees and buildings. Adding those as bodies is a matter of more
  shapes in `Physics`, and of what they would cost in a town.
- The rigid bodies are there for the next thing that should fall, such as loot, a tower's stones
  or a felled tree. The stones came next, with 128 bodies at most and 96 loose pieces
  ([Buildings](../buildings.md#towers-of-campus-martius)).
