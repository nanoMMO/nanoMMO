# Figures and the rig

`data/figures.txtpb` holds the parts of the players' bodies, their skins, hair colours and hairs,
and `data/rig.txtpb` the skeleton they are posed on, with its legs, stance, idle, walk, run and death,
and the builds. Monsters of other shapes, such as the Wildcat on four legs, have rigs of the same
message in the monsters file ([Monsters](monsters.md#creatures-on-their-own-rigs)). How the client
builds, animates and draws them is in [Characters](graphics.md#characters).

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
| figures | `body` | Round-ended limbs between joints of the rig, balls at a joint and shells through rings on joints, which can be mirrored left to right |
| figures | `skins`, `hair_colors` | Colours as 0xRRGGBBAA |
| figures | `hairs` | Ways to wear the hair, each with a `name`, the `locks` grown on load and `parts` |
| figures | `skins_by_id` | How many skins a character from before the choice picks from by its id |
| rig | `joints` | Each with a parent and a position in metres, arms out to the sides |
| rig | `legs` | The joints a leg bends at, from the `hip`, `knee` and `ankle` to the `ball` of the foot and the `tip` of the toes, `mirrored` for a twin on the right, `backward` for an elbow that bends back, as a front leg of a cat does, and `bend`, the way a knee points, such as up and out on a scorpion's legs |
| rig | `height`, `name` | How tall a figure on it stands, 1.8 m when unset, and the name a monster body uses for it |
| rig | `stance`, `idle`, `death` | Moves of keys over time, with keys turning joints, or bones by name |
| rig | `walk`, `run` | The parameters of a step, such as speed, cycle and the share of it a foot is down, with `lands`, when the legs land as shares of the cycle, and a `move` that loops over the cycle, such as a tail that sways, and `fold`, the degrees a hoof folds back while it is in the air |
| rig | `ride` | The pose of a player on a mount, whose keys turn the legs and the arms over the standing pose |
| rig | `tread`, `swim` | Loops over the standing pose for treading water and for a stroke, whose keys stand upright, since the client tips the body forward by the way it swims |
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
| figures | A part has a bone, a shape, an end and a radius at each end for a limb, a size each way for a ball, and for a shell two or more rings with a width, on joints of the rig, with straps that end within them | `a part has no bone to move with`, `a part on the <bone> has no shape`, `a limb on the <bone> needs an end, and a radius at each`, `a ball on the <bone> needs a size each way`, `a shell on the <bone> needs two rings`, `a shell on the <bone> has a ring without a width`, `a shell on the <bone> shares a ring with no joint, or by more than all of it`, `a shell on the <bone> has a strap past its rings`, `a shell on the <bone> has a strap without a width` |
| figures | A hair's locks are well formed | `a way to wear the hair: <what is wrong>` |
| rig | Each joint has a unique name and hangs from a joint listed before it | `a joint has no name`, `there are two joints called <name>`, `the <joint> hangs from a joint that isn't before it` |
| rig | The walk and the run have a speed and a cycle, with the feet down for part of it | `the <gait> needs a speed and a cycle`, `the <gait>'s feet are down for none of its cycle, or all of it` |
| rig | Moves go forward in time, and builds shift joints the rig has | `the <move> goes back in time`, `a build moves a joint <joint> the rig doesn't have` |
| rig | The loops of a swimmer end with the key they begin with | `the <move> doesn't end as it begins` |
| rig | A rig has legs, whose hip, knee and ankle are joints of the rig, each hanging from the one before, with a ball for the tip of the toes | `the rig has no legs to walk on`, `the leg from <hip> needs a hip, a knee and an ankle`, `a leg is on a joint <joint> the rig doesn't have`, `the leg from <hip> has a joint <joint> the rig doesn't have`, `the leg from <hip> has the <joint>, which doesn't hang from the <joint>`, `the leg from <hip> has the tip of its toes without a ball`, `the leg from <hip> bends its knee no way at all` |
| rig | A gait lands all the legs or none, at shares from 0 to under 1, and moves turn bones the rig has, on a rig taller than 0 | `the <gait> lands <n> legs, and the rig has <m>`, `the <gait> lands a leg at <share> of its cycle, which is from 0 to under 1`, `the <move> turns a bone <bone> the rig doesn't have`, `the rig is <height> m tall` |

Across files, the parts of the body, of hairs, of items and of monster bodies sit on joints of the
rig, a monster body on the joints of the rig it names. Both files go into the content hash in full,
since clients and servers have to draw characters alike ([Content](content.md#client-hash)).
