# Figures and the rig

`data/figures.txtpb` holds the parts of the players' bodies, their skins, hair colours and hairs,
and `data/rig.txtpb` the skeleton they are posed on, with the legs, stance, idle, walk, run and death,
and the builds. Monsters of other shapes, such as the Wildcat on four legs, have rigs of the same
message in the monsters file ([Monsters](monsters.md#creatures-on-their-own-rigs)). How the client
builds, animates and draws them is in [Characters](figures.md#characters).

## The schemas

??? note "common/content/figures.proto"

    ```protobuf
    --8<-- "common/content/figures.proto"
    ```

??? note "common/content/rig.proto"

    ```protobuf
    --8<-- "common/content/rig.proto"
    ```

| File | Part | Holds |
|---|---|---|
| figures | `body` | Round-ended limbs between joints of the rig, balls at a joint, shells through rings on joints, folded sheets and rows of feathers, which can be mirrored left to right |
| figures | `skins`, `hair_colors` | Colours as 0xRRGGBBAA |
| figures | `hairs` | Ways to wear the hair, each with a `name`, the `locks` grown on load and `parts` |
| figures | `eyes` | Shapes of the eyes, each the outline of the left one, convex and clockwise from the front, in radii of the head |
| figures | `eye_lines` | Lines round the eyes, a `brow` measured from the top of the shape and a line `under` the bottom, both empty for none |
| figures | `mouths` | Shapes of the mouth, convex and clockwise from the front, from the middle of the mouth in radii of the head, and empty for none |
| figures | `face` | The places of the left eye and the mouth, and the colors of the eyes, the lines, the mouth and the left half of the face, which are multiplied by the skin |
| figures | `head` | The outline of the head, and the `ridge` down the middle of the face, in radii of the ball ([Figures](figures.md#figures)) |
| figures | `skins_by_id` | How many skins a character from before the choice picks from by id |
| rig | `joints` | Each with a parent and a position in metres, arms out to the sides, and with `hinge` for a joint that moves turn about the axes of the joint in the standing pose, such as the crease of a folded wing |
| rig | `legs` | The joints a leg bends at, from the `hip`, `knee` and `ankle` to the `ball` of the foot and the `tip` of the toes, `mirrored` for a twin on the right, `backward` for an elbow that bends back, as a front leg of a cat does, and `bend`, the way a knee points, such as up and out on a scorpion's legs |
| rig | `height`, `name` | How tall a figure on it stands, 1.8 m when unset, and the name a monster body uses for it |
| rig | `stance`, `idle`, `death` | Moves of keys over time, with keys turning joints, or bones by name. The `death` takes `tracks` for the feet too, as the [idles](#idles) do, and a foot without one goes with the body |
| rig | `idles` | What a standing figure does over the `idle`, as stances, fidgets and a ready stance ([Idles](#idles)) |
| rig | `walk`, `run` | The parameters of a step, such as speed, cycle and the share of it a foot is down, with `lands`, when the legs land as shares of the cycle, and a `move` that loops over the cycle, such as a tail that sways, and `fold`, the degrees a hoof folds back while it is in the air |
| rig | `ride` | The pose of a player on a mount, whose keys turn the legs and the arms over the standing pose |
| rig | `tread`, `swim`, `crawl`, `dive` | Loops over the standing pose for treading water, the slow stroke, the fast one at the surface and the fast one under it. Their keys stand upright, since the client tips the body forward by the way it swims |
| rig | `leaps` | The poses of a jump, below ([Leaps](#leaps)) |
| rig | `dash` | The pose of a dash, as a move from the start of the dash over the standing pose, which the figure leaves over the time between the last two keys ([A dash](figures.md#a-dash)) |
| rig | `flight` | The poses of a flying mount ([Flight](#flight)) |
| rig | `wings` | The joints of a pair of feathered wings, and their poses folded, gliding, sinking and over a beat ([Flight](#flight)) |
| rig | `builds`, `builds_by_id` | Joints a build shifts and how it scales the body (`girth`, `belly`, `limbs`), and how many builds an id picks from |

## The choices

The skins, eyes, mouths, hair colours and `hairs` of the figures file, and the `builds` of the rig, are the choices
in [Making a character](gameplay.md#making-a-character). A `Hair` or `Build` `name` labels it there
("Short" to "Bald", "Slight" to "Heavy"), and a choice without one shows the number. A character's
looks are indices into these lists, which means new entries go at the end, since inserting or
removing one changes the looks of all characters who chose a later entry. Characters from before
looks could be chosen, and the NPCs' builds, are picked by id from the first `skins_by_id` skins
and `builds_by_id` builds, which keeps them as they were when entries are added. The faces of characters from
before their choice, and those of the NPCs, go round the sets of `eyes`, `eye_lines` and `mouths` by id
(`FaceOf` in `common/content/figures.h`). An id that lands on the empty mouth takes one of the others, which
gives 24 ids in a row 18 faces, all with a mouth. An entry added to one of the lists changes theirs.

The `presets` of the figures file are whole looks offered at the top of the character creation as small
busts. Each names an entry in the lists above, a new character starts from one of them, and all of the
choices can still be changed. A preset isn't stored, and `ClientHash` leaves the list out, which means it
can change without a new server.

## Leaps

The `leaps` of a rig are the poses in the air, four moves over time and the `dust` of a landing, as an fx of
the skills file. The client works out from the height it draws whether a figure is off the ground
(`Soar` in `client/figures/animator.cc`), for players and mounts alike.

```
  stand or run            fall                land
  crouch, push off, rise  over the top, down  feet down, knees give
  |--- since the jump --->|-- by the speed -->|--- since the landing, by the impact --->
```

| Field | Played |
|---|---|
| `stand` | From the push off a standing player makes |
| `run` | From the push off on the move, with the leading leg changing from jump to jump |
| `fall` | From the top of the jump on, and from a walk off an edge, blended in by the speed down |
| `land` | For a landing, over the walk or the standing pose, deeper with a harder impact |

A figure in the air takes no steps, which stops the sound of the footsteps, and a landing plays one step.
The client's player leaves the ground in the frame of the key, which puts the crouch into the first moments
in the air.

## Flight

The `flight` of a rig is for a mount with wings, which play over the leaps once the wings carry.

| Field | Played |
|---|---|
| `glide` | Held, for the whole flight |
| `sink` | Held, blended in by the speed down |
| `beat` | Over the glide with each beat of the wings, such as the body that rises on the downstroke |

The `wings` of a rig have the angles of the arm and of the feathers, open and folded, and a `Pose` for the folded wing,
the `glide`, the `sink` and the keys of a `beat`. `FeatheredWings` (`client/figures/wings.cc`) works out the bones
from a pose in the plane of the wing and mirrors them for the right one. Since it blends the angles of a pose and
not the bones, the arm keeps the same length and the feathers slide over one another as the wing folds.

```
  open 1, from above                    open 0, from the side

             wrist                        shoulder o---.__
  shoulder   .-o--. tip                    wrist o--'     `--o elbow
      o--.__o  |\\ `o                          \\\\___________
      |  | |   | \\ \\                          `-----------======  feathers
      |  | |   |  \\  \\
       elbow     feathers
```

| Field | Unit | Meaning |
|---|---|---|
| `open` | 0 to 1 | From the angles in `folded` to those in `open` |
| `raise`, `curl` | degrees | The arm over the horizon, and the hand over the arm |
| `twist` | degrees | The leading edge down |
| `flex` | degrees | The feathers up from the arm, more toward the tip |
| `spread` | multiple | The angle between the feathers of the hand, wide on the downstroke and narrow on the way up |

The client works out from the height and the motion it draws how fast and how deep the wings beat (`Beat` in
`client/figures/animator.cc`), and blends from one to the next with a time constant of 0.2 s.

| Flight | Beats per second | Share of the whole beat |
|---|---|---|
| Climbs | 1.15 | 1 |
| Holds the same height | 0.7 | 0.72 |
| Level at speed | 0.95 for three beats, then a glide of 2.2 s | 0.8, then 0 |
| Sinks | None | 0 |

The phase of the first beat comes from the id of the rider, which has flyers beat out of step. The wings open
in 0.4 s of a jump and fold in the second after a landing.

## Idles

The `idle` of a rig is a short loop, such as breathing, and the `idles` are played over it. A body in
the monsters file can have `idles` as well, which replace those of the rig, as the skeletons' do.

Players stand in one way, upright with the arms down, where they breathe and turn the head a few degrees
(`Idling` in `client/figures/characters.cc`). The idles of `rig.txtpb` with movement are the work of NPCs,
such as a merchant who puts the goods in order, and the guard that a player keeps up after a fight.

| Kind | Played |
|---|---|
| `STANCE` | Held on the last key for 16 to 30 s, then played back while the next one comes in. One without keys stands on the plain idle |
| `FIDGET` | Once, starting and ending as the figure stands, at an irregular time in a slot as long as the longest fidget and 4 to 9 s more |
| `READY` | From a fight until the weapons go to the back, 6 s after their last use |
| `PETTED` | Once, from the moment a pet is under the hand of the owner |

The client picks among those of a kind by `weight`, from the id of the figure and the seconds it has
stood (`Idles::At` in `client/figures/idles.cc`). The same id and time give the same pose, clients
show different figures out of step with one another, and nothing about it goes over the network. A
figure with a `pose` holds the idle of that name instead, or stands without one for `kAtRest`, as the
characters at the login do.

| Field | Limits an idle to |
|---|---|
| `free_hands` | Empty hands, with the weapons and the shield on the back or none worn |
| `over` | A stance, by name, such as a cat's washing to `sit` |
| `npcs` | Kinds of NPC, by id, which play it besides what everyone plays |
| `first` | The moment an NPC stops after a walk or a turn, before the other fidgets, such as a guard who looks along the wall. In the rig file it takes `npcs` |

`either_side` mirrors half of the picks left to right.

A `move` of an idle has `keys`, as a skill's has, and `tracks` for the hands and the feet. A track
is a list of places over time for the `LeftHand`, the `RightHand` or the ankle of a leg, and the limb
follows by two-bone inverse kinematics (`client/figures/rigged.cc`).

| Place | Target |
|---|---|
| without `on` | An offset in meters from where the hand or the foot is without the track |
| with `on` | A point of the bind pose that moves with a joint, such as the chin with the `Head`, on taller builds too |
| `arc` | Meters that the way to the place rises in the middle, for a step |
| `pitch`, `yaw` | Turn of a foot in degrees. It pitches down about the toes and up about the heel |
| `bend` | Direction of the elbow in the frame of the chest |
| `loose` | A foot in the air, which follows the turns of the leg |

A key or a place with a `repeat` plays the `last` entries up to and including it, `times` more
times, each `every_ms` later, which writes a shake from side to side as two keys.

Feet without a track stay where they stand while the body moves over them, and the body comes down
where a leg would be too short. A new idle is an entry in the list, such as the boar's shake.

```protobuf
--8<-- "data/monsters.txtpb:boar-shake"
```

An idle gives way to a walk, a skill, an emote or a fall over the usual blend of a quarter of a
second.

## Examples

The Short hair falls a little over the brow and the ears. The `locks` in it have the parting, the hairline at the front,
temples, sides and back, in units of the radius of the head, and the layers from the lowest to the highest. A layer
has the count of the locks, where they grow, how wide and thick they are, where they end and how they fall
([Figures and moves](figures.md)).

```protobuf
--8<-- "data/figures.txtpb:short"
```

The builds shift the left arm and leg joints out, which the rig mirrors to the right, and scale the
radii of the body.

```protobuf
--8<-- "data/rig.txtpb:builds"
```

## Checks

| File | Rule | Error |
|---|---|---|
| figures | A part has a bone, a shape, an end and a radius at each end for a limb, a size each way for a ball, for a shell two or more rings with a width, on joints of the rig, with straps that end within them, and for a sheet facets of three or more corners | `a part has no bone to move with`, `a part on the <bone> has no shape`, `a limb on the <bone> needs an end, and a radius at each`, `a ball on the <bone> needs a size each way`, `a shell on the <bone> needs two rings`, `a shell on the <bone> has a ring without a width`, `a shell on the <bone> shares a ring with no joint, or by more than all of it`, `a shell on the <bone> has a strap past the rings`, `a shell on the <bone> has a strap without a width`, `a sheet on the <bone> has no facets`, `a sheet on the <bone> has a facet with fewer than three corners`, `a sheet on the <bone> has lines without a width, or wider than their spacing` |
| figures | The parts of a hair are well formed, and a layer of locks has two or more with a width and a thickness | `a way to wear the hair: <what is wrong>`, `the locks of the hair <name> need a count of two or more, a width and a thickness` |
| figures | The outline of an eye and of a mouth is convex and clockwise, or empty for a mouth | `eyes need an outline that is convex and clockwise from the front`, `a mouth needs an outline that is convex and clockwise from the front` |
| figures | A preset picks from the lists of eyes, lines and mouths | `a preset has eyes, eye lines or a mouth past the end of their list` |
| figures | The `head` has all the sizes above 0 and exponents of at least 1 | `the head needs each of the sizes, and exponents from 1` |
| rig | Each joint has a unique name and hangs from a joint listed before it | `a joint has no name`, `there are two joints called <name>`, `the <joint> hangs from a joint that isn't before it` |
| rig | The walk and the run have a speed and a cycle, with the feet down for part of it | `the <gait> needs a speed and a cycle`, `the <gait>'s feet are down for none of the cycle, or all of it` |
| rig | Moves go forward in time, and builds shift joints the rig has | `the <move> goes back in time`, `a build moves a joint <joint> the rig doesn't have` |
| rig | The loops of a swimmer end with the key they begin with | `the <move> doesn't end as it begins` |
| rig | A rig has legs, whose hip, knee and ankle are joints of the rig, each hanging from the one before, with a ball for the tip of the toes | `the rig has no legs to walk on`, `the leg from <hip> needs a hip, a knee and an ankle`, `a leg is on a joint <joint> the rig doesn't have`, `the leg from <hip> has a joint <joint> the rig doesn't have`, `the leg from <hip> has the <joint>, which doesn't hang from the <joint>`, `the leg from <hip> has the tip of the toes without a ball`, `the leg from <hip> bends the knee no way at all` |
| rig | A gait lands all the legs or none, at shares from 0 to under 1, and moves turn bones the rig has, on a rig taller than 0 | `the <gait> lands <n> legs, and the rig has <m>`, `the <gait> lands a leg at <share> of the cycle, which is from 0 to under 1`, `the <move> turns a bone <bone> the rig doesn't have`, `the rig is <height> m tall` |
| rig | An idle has a unique name, a weight and something to play, unless it is a stance, and repeats entries it has | `an idle has the name "<name>", which is empty or another's`, `the idle "<name>" has no weight`, `the idle "<name>" has nothing to play`, `the idle "<name>" repeats more than it has` |
| rig | A fidget ends as it began, and the `over` in it names a stance | `the idle "<name>" doesn't end as it began`, `the idle "<name>" plays over "<stance>", which takes a fidget and a stance` |
| rig | A track is of a hand or an ankle of the rig, one per joint, with places that go forward in time, on joints of the rig and over the ground | `the <move> has a track of the joint "<joint>", which is no hand and no ankle of the rig`, `the <move> has a track of the <joint> without places`, `the <move> has two tracks of the <joint>`, `the <move>'s <joint> goes back in time`, `the <move>'s <joint> goes to a joint <joint> the rig doesn't have`, `the <move>'s <joint> goes under the ground` |

Across files, the parts of the body, of hairs, of items and of monster bodies sit on joints of the
rig, a monster body on the joints of the rig it names. Both files go into the content hash
([Content](content.md#client-hash)), apart from the `idle`, the `idles` and the `armed` moves, which change the picture
alone.
