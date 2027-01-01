# Spiders

The game's spiders walk on a controller written by hand, a gait with inverse kinematics for their
legs, while their body and their gait come from the spider that learned to walk by
[reinforcement learning](reinforcement-learning.md).

The Spider is a monster of the Meadows (kind 8 in `data/monsters.txtpb`), which the server moves as it
moves the skeletons, at 2.2 m/s when it walks and 5.2 when it runs. Its look is `spider`, which the
server doesn't read. The client walks it with `Spiders` (`client/figures/spiders.cc`), which needs
neither MuJoCo nor the policy. Its hips and the lengths of its legs are those of
`machine-learning/spider.cc` at five times the size, which makes it about 2.8 m across. A
kind's height scales its spider, which makes the Brood Mother, at a height of 3.2, about 8 m across.
Its lengths below grow with the height, and its times with the square root of the height, which gives a
big spider slower, heavier steps.

The body stands where the server has the figure, while its heading turns after the figure's at 2.5
radians a second, which lets it turn on the spot. The legs step as an alternating tetrapod, L1, R2,
L3 and R4 swinging together while the other four hold the body up. A planted foot stays where it was
put, and a half of the legs swings once its feet have strayed from where they're aimed, by 6 cm while
the spider walks and by 20 cm while it stands, which settles its feet when it stops. A swinging foot is
aimed at where it would rest under the body half a stance later, along the body's velocity and its
turn, which centres the stance on the resting spot, and rises 22 cm over the ground on its way. A swing
lasts as long as the body takes to go 55 cm, from 0.3 s at a walk to 0.18 s at a run, which speeds the
steps up with the spider.

Each leg reaches its foot by inverse kinematics, in the upright plane through its hip and its foot, with
the femur and the tibia at the model's lengths of 16 and 24 cm and the knee bent upward. The body stands
as high over the average of its feet as the model does over flat ground, dips by 1.5 cm while a half is
up, and tilts with the plane that fits the ground under its feet, at most half a radian, its feet on the
terrain's heights. Dead, it sinks onto the ground over 0.8 s with its legs folding in one after another,
and it stands again when its figure comes back.

On a flight of stairs or beside a platform, the feet find the highest floor up to 80 cm over the middle
of the spider for each meter of its height (`kClimb`), which is 2.2 m for a boss of Campus Martius
beside a platform of 2 m. The average of feet on two floors would leave the body inside the upper one,
and `Settle` therefore raises it to the ground under four points of the body.

## The body

![A Spider from the front, with eight amber eyes, ivory fangs and banded legs with an ankle in each](../screens/spider.webp)

`AddBody` and `AddLeg` build a spider from 26 parts for the body and seven for each leg. Most are balls
stretched into ellipsoids, and two shapes have their faces.

| Part | How it's built |
|---|---|
| Head and thorax | Two ellipsoids, joined to the abdomen by a waist 20 cm thick |
| Abdomen | `AbdomenFaces`, an egg with a dark leaf along its back, the pale edge of the leaf in one tooth a ring and a chevron at each third ring, and two spinnerets at its end |
| Eyes | Four a side, which glow in amber |
| Jaws | Two, with an ivory fang on each that points down and inward |
| Feelers | Two, bent once, beside the jaws |
| Legs | A thigh, a shin and a foot, each a `TaperFaces`, narrower to its far end with two dark bands |

The ankle is there for the look alone. It stands 56% of the way from the knee to the claw and is bent
outward by 4.2 cm of the model's size, or 21 cm on the Spider, after the inverse kinematics have placed
the knee and the foot.

A Spider bites. In its wind-up it draws back by 12 cm and rises by 12 cm with its nose up and its fangs
apart, and as the blow lands the body goes 42 cm ahead of where it stands and the fangs close, while
all its feet stay planted. The blow lands 0.6 s into the swing of 0.9 s, or as the `fight` of its kind
times it. A Spider that stands rubs its forelegs clean at its fangs or chews now and then.

In a skill, `CastAt` moves the body over its planted feet by the `telegraph_ms` of the skill, for a
spider of height 1.

| Part | What the body does |
|---|---|
| Wind-up, until 0.2 s before the end | It rears as for a swing and rises by another 16 cm in the first 80% of it, and holds there |
| Blow, the last 0.2 s | The forelegs or the fangs come down. A `CIRCLE` drops the body to 30 cm under its stance, and a `CONE` wider than 69 degrees turns it by 57 degrees from one side to the other |
| After it, 0.6 s | It goes back to its stance |

![A spider of bones high over its feet in the wind-up of its Colossal Slam, and down on them after the blow](../screens/bone-slam.webp)

## Spiders of bones

The bosses of [Campus Martius](../factions.md#standards) walk on the same controller, with `bones` in their
look. `AddSkeleton` in `client/figures/spiders.cc` replaces the ellipsoids with a spine of ten vertebrae that
arches over six pairs of ribs, a heart that glows between them, and the [skull](../figures.md) of
the skeletons at the front, four times as wide. Their legs bend at a hip, a knee and an ankle
like those of the other spiders, with a knuckle at each end of the three bones (`AddBoneLeg`). The
heart has the color of the boss's faction, or of embers without one, and the bones are stained with
40% of it. They fight with their forelegs, L1 and R1, which go up while the body rears by 20 cm and stab
down ahead as the blow lands.

They have ten legs where the other spiders have eight, in five pairs 31 degrees apart (`kBoneMounts`).
Their feet stand 27% further out (`kBoneReach`) and their hips up to 44% further along the spine, which leaves room
between the thicker bones of the legs.
Neighboring legs swing in turn, L1, R2, L3, R4 and L5 together and then the other five, which keeps
five feet on the ground at a walk.

## Cost

`nanommo_spiders_bench` (`tools/bench/spiders`) walks a crowd of spiders after figures going round in
circles on level ground, as the client does, and prints the time on one core per frame for the steps
(`Spiders::Update`) and for the legs with their inverse kinematics and the other parts to draw (`Spiders::Parts`).

```sh
./build/bin/nanommo_spiders_bench 16
```

These are the means on an M4 Pro with a release build.

| Spiders | Parts | Steps | Parts to draw | Per spider |
|---|---|---|---|---|
| 16 | 1,312 | 1.6 µs | 23 µs | 1.5 µs |
| 24 | 1,968 | 2.3 µs | 35 µs | 1.5 µs |
