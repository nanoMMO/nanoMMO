# Figures and the rig

`data/figures.txtpb` holds the parts of the players' bodies, their skins, hair colours and hairs,
and `data/rig.txtpb` the skeleton they are posed on, with its stance, idle, walk, run and death, and
the builds. How the client builds, animates and draws them is in
[Characters](graphics.md#characters).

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
| figures | `body` | Round-ended limbs between joints of the rig and balls at a joint, which can be mirrored left to right |
| figures | `skins`, `hair_colors` | Colours as 0xRRGGBBAA |
| figures | `hairs` | Ways to wear the hair, each with a `name`, the `locks` grown on load and `parts` |
| figures | `skins_by_id` | How many skins a character from before the choice picks from by its id |
| rig | `joints` | Each with a parent and a position in metres, arms out to the sides |
| rig | `stance`, `idle`, `death` | Moves of keys over time, each key turning joints |
| rig | `walk`, `run` | The parameters of a step, such as speed, cycle and the share of it a foot is down |
| rig | `builds`, `builds_by_id` | Joints a build shifts and how it scales the body (`girth`, `belly`, `limbs`), and how many builds an id picks from |

## The choices

The skins, hair colours and `hairs` of the figures file, and the `builds` of the rig, are the choices
in [Making a character](gameplay.md#making-a-character). A `Hair` or `Build` `name` labels it there
("Short" to "Bald", "Slight" to "Heavy"), and a choice without one shows its number. A character's
looks are indices into these lists, which means new entries go at the end, since inserting or
removing one changes the looks of all characters who chose a later entry. Characters from before
looks could be chosen, and the NPCs' builds, are picked by id from the first `skins_by_id` skins
and `builds_by_id` builds, which keeps them as they were when entries are added.

## Examples

The Short hair falls a little over the brow and the ears. Its `locks` set the hairline and where the
locks end, at the front, temples, sides and back, in units of the radius of the head, with how they
fall, how wide and thick they are, and the triangles the grown mesh is brought down to.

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
| figures | A part has a bone, a shape, an end and a radius at each end for a limb, and a size each way for a ball | `a part has no bone to move with`, `a part on the <bone> has no shape`, `a limb on the <bone> needs an end, and a radius at each`, `a ball on the <bone> needs a size each way` |
| figures | A hair's locks are well formed | `a way to wear the hair: <what is wrong>` |
| rig | Joints have names of their own, each hanging from a joint listed before it | `a joint has no name`, `there are two joints called <name>`, `the <joint> hangs from a joint that isn't before it` |
| rig | The walk and the run have a speed and a cycle, with the feet down for part of it | `the <gait> needs a speed and a cycle`, `the <gait>'s feet are down for none of its cycle, or all of it` |
| rig | Moves go forward in time, and builds shift joints the rig has | `the <move> goes back in time`, `a build moves a joint <joint> the rig doesn't have` |

Across files, the parts of the body, of hairs, of items and of monster bodies sit on joints of the
rig. Both files go into the content hash in full, since clients and servers have to draw characters
alike ([Content](content.md#client-hash)).
