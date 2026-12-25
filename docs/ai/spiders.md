# Spiders

The game's spiders walk on a controller written by hand, a gait with inverse kinematics for their
legs, while their body and their gait come from the spider that learned to walk by
[reinforcement learning](reinforcement-learning.md).

The Spider is a monster of the Meadows (kind 8 in `data/monsters.txtpb`), two near the start and
sixteen at a camp, which the server moves as it moves the skeletons, at 1.8 m/s when it walks and 3.1
when it runs. Its look is `spider`, which the server doesn't read. The client draws it from the model's
body, five times the size of `common/reinforcement-learning/model.cc`, about 2.8 m across, with the
same ellipsoids, legs and colours, and walks it with `Spiders` (`client/figures/spiders.cc`), which
needs neither MuJoCo nor the policy. A kind's height scales its spider, which makes the Brood Mother,
at a height of 3.2, about 8 m across. Its lengths below grow with the height, and its times with the
square root of the height, which gives a big spider slower, heavier steps.

The body stands where the server has the figure, while its heading turns after the figure's at 2.5
radians a second, which lets it turn on the spot. The legs step as an alternating tetrapod, L1, R2,
L3 and R4 swinging together while the other four hold the body up. A planted foot stays where it was
put, and a half of the legs swings once its feet have strayed from where they're aimed, by 6 cm while
the spider walks and by 20 cm while it stands, which settles its feet when it stops. A swinging foot is
aimed at where it would rest under the body half a stance later, along the body's velocity and its
turn, which centres the stance on the resting spot, and rises 22 cm over the ground on its way. A swing
lasts as long as the body takes to go 55 cm, from 0.3 s at a walk to 0.18 s at a run, which speeds the
steps up with the spider.

Each leg reaches its foot by inverse kinematics, in the upright plane through its hip and its foot,
with the femur and the tibia at their lengths of 16 and 24 cm and the knee bent upward. The body stands
as high over the average of its feet as the model does over flat ground, dips by 4 cm while a half is
up, and tilts with the plane that fits the ground under its feet, at most half a radian, its feet on
the terrain's heights (`Terrain::Height`). Attacking, it rears up 20 cm, tipped nose up, with L1 and R1
raised, and stabs them down ahead as the blow lands, 0.6 s into the Spider's swing of 0.9 s, or as
its kind's `fight` times it for another kind. Dead, it sinks onto the ground over 0.8 s with its legs
folding in one after another, and it stands again when its figure comes back.

## Spiders of bones

The bosses of [Campus Martius](../gameplay.md#standards) walk on the same controller, with `bones` in their
look. `AddSkeleton` in `client/figures/spiders.cc` replaces the ellipsoids with a spine of ten vertebrae that
arches over six pairs of ribs, a heart that glows between them, and the [skull](../figures.md) of
the skeletons at the front, four times as wide. Legs get a knuckle at each end of their bones. The
heart has the color of the boss's faction, or of embers without one, and the bones are stained with
40% of it.

They have ten legs where the other spiders have eight, in five pairs 30 degrees apart (`kBoneMounts`).
Neighboring legs swing in turn, L1, R2, L3, R4 and L5 together and then the other five, which keeps
five feet on the ground at a walk.

## Cost

`nanommo_spiders_bench` (`tools/bench/spiders`) walks a crowd of spiders after figures going round in
circles, as the client does, and prints what they cost a frame.

```sh
./build/bin/nanommo_spiders_bench 16
```

Eighteen spiders walking over the island took about 3 µs a frame together on an M4 Pro, measured
outside the client while the controller was written.
