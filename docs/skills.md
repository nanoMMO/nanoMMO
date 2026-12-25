# Skills

A skill is an entry in `data/skills.txtpb`, in protobuf text format, whose schema is
`common/content/skills.proto`. Its `effect` is the server's (what it does to whom, and when), and its
`look` is the client's (the icon, the move and the effects drawn with it), while `level` and
`cooldown_ms` are read by both. What each skill does in play is in [Gameplay](gameplay.md#skills),
and the website's [About page](https://nanommo.github.io/about/) has each one in motion, drawn
by the client from this file.

## The schema

??? note "common/content/skills.proto"

    ```protobuf
    --8<-- "common/content/skills.proto"
    ```

| Field | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, and the English name, translated as `skill <id>` ([Translations](translations.md)) |
| `level` | both | The level a trainer teaches it from. It can't be left out, since protobuf reads a missing level as 0 |
| `cooldown_ms` | both | Counted from the start of the skill |
| `effect` | server | Timing, reach, damage, healing, pushes, blows and strides, below |
| `look` | client | `icon` (a Font Awesome code point), `move`, `fx`, `art`, `stop_ms` and the `element`, by the id of its part, whose colour the trail of the weapon's tip glows in |
| `next`, `window_ms` | both | The skill that a second press within the window chains into, as Strike goes into Return Cut |

The file also lists `starting`, the skills all players know from their first login, `attack`,
the swing that starts in the first slot of the hotbar, and `fishing`, whose `cast`, `wait`, `bite` and `reel` name the skills a player
fishing takes the poses of ([Fishing](gameplay.md#fishing)). Those four are poses alone, which the
world starts as fishing goes on, and the hotbar leaves them out. A kind of NPC teaches the ids its
`teaches` lists ([Learning skills](gameplay.md#learning-skills)).

## The effect

| Field | Meaning |
|---|---|
| `cast_ms`, `hit_ms` | How long the skill holds the player, and when within that it lands |
| `reach`, `damage`, `heal` | How far it reaches in metres, its damage, and what it heals the player |
| `all`, `arc` | Whether it lands on each monster in reach or the nearest, and the width of the slice in front of the player, in degrees, which is a full circle when unset |
| `blast` | Lands on each monster within this many metres of the target, in place of the target alone. The middle is where the target stands at the first blow, and the later blows land there too, also once the target has died. It pushes them away from the middle, and the target away from the player |
| `weapon`, `pace` | A swing of the weapon held, with its reach, damage and timing in place of the skill's, and `pace`, the share of the weapon's swing it takes in time and damage, which makes a chain of quick swings hurt as much a second as one slow one |
| `push` | How far each target is knocked away from the player, in metres |
| `blows` | Several landings, each with its `at_ms`, `push` and `lift` (a throw up, in metres), which share the damage |
| `strides` | Where the skill takes the player, `ahead` metres by `at_ms` with an `ease`, and they stay where the last one leaves them |
| `burn`, `burn_ms`, `chill_ms` | Fire, which hurts the monsters hit by `burn` a second for `burn_ms`, and frost, which slows them to half speed for `chill_ms`, bosses aside |

## The look

| Field | Meaning |
|---|---|
| `move` | Keys of the rig, each at `at_ms` with an `ease` (`SMOOTH`, `SNAP`, `GATHER`, `SETTLE` or `LINEAR`), turns of joints in degrees, and the body's `lift`, `ahead` and `aside`. In the swing of a monster, `tracks` for its feet as well ([Swings](monsters.md#swings)) |
| `variants` | Other moves of a monster's swing |
| `casts` | Moves for the skills of the monsters that swing with this one, by the `name` of the skill ([The blade of a skeleton](monsters.md#the-blade-of-a-skeleton)) |
| `fx` | What the skill sounds like and how it moves the camera. Each has a `kind` (`TRAIL`, `GLOW`, `RING`, `SPARKS`, `SHAKE`, `ZOOM`, `GLYPH` and others), at the player or the target, from `from_ms` for `for_ms`, with a color that sets the pitch and tints the hotbar |
| `art` | What the skill looks like, in the same message as `fx` with other kinds (`BRUSH`, `SNOWFLAKE`, `RIFT`, `LETTER` and others). An art also has `stay_ms`, the time it takes to settle and dissolve after `for_ms`, a list of `shades`, the `piece` it throws and how far `ahead` it is. An art without a color takes the player's own. The client hash leaves it out |
| `stop_ms` | How long the move holds still at the moment of the hit, which gives a blow its weight |
| `element` | The element of the skill, by the id of its part, such as Fire (4), whose colour the ribbon behind the weapon's tip glows in. A skill without one leaves a faint white ribbon, and a designed skill takes its element's. The client hash leaves it out |

[Graphics](figures.md#skill-art) describes how the art is drawn, and [the sounds](sound.md#sound-effects) come from the fx.

## An example

Thrust is a starting skill that steps into a stab 2.4 m long, landing 520 ms into a 1.4 s cast for
35 damage and a 0.4 m push. Its move has three keys, and its five fx are what it sounds like. Its art is
a needle of light through three rings of air, with splinters and a short light where it lands.

```protobuf
--8<-- "data/skills.txtpb:thrust"
```

## Adding a skill

1. Add a `skills` entry with the next free id, its `level`, `cooldown_ms`, `effect` and `look`.
2. Have a trainer teach it, by adding its id to the `teaches` of a kind of NPC in `npcs.txtpb`, or
   list it in `starting`.
3. Run `scripts/po.py` for its name, and translate it in `client/assets/po/ro.po`.

The servers and the client refuse a file whose skills break these rules (`common/content/skills.cc`).

| Rule | Why |
|---|---|
| A skill has a `level` | Without one it would be everyone's from the start |
| `hit_ms` is at most `cast_ms` | A skill lands before it's over |
| `blows`, `strides` and the move's keys go forward in time and end within `cast_ms` | A swing's are checked against the weapon's own time instead |
| A variant is as long as the `move`, and a `repeat` plays entries there are | The blow of a variant lands with that of the move |
| A `blast` goes with neither `all` nor `weapon` | It has a target to be around, and a reach apart from the weapon's |
| `starting`, `attack`, each `next` and the `fishing` poses name skills that exist | |
| A `GLYPH` fx cuts a letter of `common/content/glyphs.cc` | The client couldn't draw another, and would leave it out of the skill |
| An `art` lasts longer than 0 ms, and a `LETTER` is one of the same glyphs | It would be over before a frame showed it |
| A part's `id` is from 1 to 255 | A designed skill's id holds its parts' ids, a byte each |

A skill without its `effect`, its `move`, its `variants`, its `casts` and its `art` goes into the content hash, which
makes a new name or icon a client rebuild, while damage, reach and timing change with a restart of
the world servers ([Content](content.md#client-hash)). A server takes a client whose moves or art
differ from its own, since they change the picture alone. The parts go into it the same way, and since 0.118.23 the
`fishing` poses go in whole, which makes a pose moved to another skill a client rebuild too.

## Designed skills

Players design their own skills from the file's `parts`. A designed skill is one shape, one
element and at most one modifier, and it starts from its shape's effect and look. The parts'
`cooldown_ms`, `damage`, `reach`, `burn`, `burn_ms` and `chill_ms` add up, and the parts' `times`
multiply the sums, with the damage's factor on the burn as well.

| Part | Kind | What it gives the skill |
|---|---|---|
| Bolt | Shape | 30 damage on the monster picked, from up to 10 m away, ready again after 6 s |
| Nova | Shape | 25 damage on all within 4 m, ready again after 12 s |
| Cone | Shape | 28 damage on all in a 90° slice 6 m long, ready again after 9 s |
| Fire | Element | A burn of 5 a second for 4 s, with the damage times 0.8 |
| Frost | Element | Half speed for 3 s, with the damage times 0.9 |
| Lightning | Element | The damage times 1.3 and the cooldown times 1.25 |
| Might | Modifier | The damage and the cooldown times 1.5 |
| Haste | Modifier | The damage times 0.75 and the cooldown times 0.5 |
| Reach | Modifier | The reach times 1.5 and the cooldown times 1.2 |

A Fire Bolt with Reach does 30 × 0.8 = 24 damage, burns for 5 × 0.8 = 4 a second over 4 s, and
reaches 10 × 1.5 = 15 m, ready again after 6 × 1.2 = 7.2 s. Its level is the highest of its parts'.
The shape's fx and art take the element's color, those at the player's feet grow with the reach, and
the element adds its own from the moment the shape lands. The element's art is written for one target,
as the small snowflake under a Frost Bolt. For a shape that hits all in its reach, `Designed()` moves
that art to the player, scales it by the reach (by half of it and further forward for a cone) and
triples its count, which turns the same line of data into the ice of a Frost Nova.

```protobuf
--8<-- "data/skills.txtpb:fire"
```

A designed skill's id holds its parts' ids, a byte each, above `kDesigned`, which is 1 << 24, as
`DesignedId` in `common/content/skills.h` makes it. `ParseSkills` makes all designed skills as it
reads the file, 36 from nine parts, and the servers and the client find one by its id with
`FindSkill` as they find a skill of the file's.

A player sends a design as `Input.design`, the parts' ids and a name. `World::Design` refuses an
unknown part or two of a kind, a player below the skill's level, a skill they've designed already, a
fifth design, and a name that isn't 3 to 20 letters and spaces. It works the numbers out from its own
copy of the file, which keeps a client from forging them, and from then on the player knows the skill
as one learnt from a trainer. The names come to their client once a second, in `World.designs`, in
one part of the world alone. A designed skill is saved as a learnt one is, with its name in
`player_skills.name` ([Saving](saving.md)), and stays with the player for good, as a learnt one
does.

In the game, the button "Design a skill" on the Skills page of the menu and `/design` in the chat open
a window of the parts, with those past the player's level greyed out, and what the picked ones make
below them, worked out from the client's copy of the file. The window suggests a name from the parts,
such as Fire Bolt of Reach, which the skill gets unless the player types another, and says how many
more skills they can design.

Above the parts, `SkillPreview` (`client/render/skill_preview.h`) plays the picked skill over and over,
by the player on a skeleton. The two are in a `Rehearsal` like the one of `--view`
([Content](content.md)), which casts the skill by the rules of the game. The figures and the effects are
drawn as in the land, into a texture for the window. On a screen that's too short for the picture and the
parts, the window leaves the picture out.

Once the server agrees, the skill takes the next free slot on the hotbar under its name, and its
tooltip says it's the player's own design.

![The button "Design a skill" on the Skills page, and the designer, where a Fire Bolt hits a skeleton above the parts](screens/skill-designer.webp)

A burn hurts the monster once a second as a blow of the player's, with its threat, kill and
experience theirs, until the fire's out, the monster dies or heads home, or the player leaves. A
chill halves the speed of the monster's steps and swings, and the rest of what it does but a push or
a fall, and leaves a boss alone, as a push does. Neither touches another player in a duel or at war.
