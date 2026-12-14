# Skills

A skill is an entry in `common/content/skills.txtpb`, in protobuf text format, whose schema is
`common/content/skills.proto`. Its `effect` is the server's (what it does to whom, and when), and its
`look` is the client's (the icon, the move and the effects drawn with it), while `level` and
`cooldown_ms` are read by both. What each skill does in play is in [Gameplay](gameplay.md#skills),
and the website's [About page](https://nanommo.nenuadrian.com/about/) has each one in motion, drawn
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
| `look` | client | `icon` (a Font Awesome code point), `move`, `fx` and `stop_ms` |
| `next`, `window_ms` | both | The skill that a second press within the window chains into, as Strike goes into Return Cut |

The file also lists `starting`, the skills all players know from their first login, and `attack`,
the swing on Space. A kind of NPC teaches the ids its `teaches` lists
([Learning skills](gameplay.md#learning-skills)).

## The effect

| Field | Meaning |
|---|---|
| `cast_ms`, `hit_ms` | How long the skill holds the player, and when within that it lands |
| `reach`, `damage`, `heal` | How far it reaches in metres, its damage, and what it heals the player |
| `all`, `arc` | Whether it lands on each monster in reach or the nearest, and the width of the slice in front of the player, in degrees, which is a full circle when unset |
| `weapon`, `pace` | A swing of the weapon held, with its reach, damage and timing in place of the skill's, and `pace`, the share of the weapon's swing it takes in time and damage, which makes a chain of quick swings hurt as much a second as one slow one |
| `push` | How far each target is knocked away from the player, in metres |
| `blows` | Several landings, each with its `at_ms`, `push` and `lift` (a throw up, in metres), which share the damage |
| `strides` | Where the skill takes the player, `ahead` metres by `at_ms` with an `ease`, and they stay where the last one leaves them |

## The look

| Field | Meaning |
|---|---|
| `move` | Keys of the rig, each at `at_ms` with an `ease` (`SMOOTH`, `SNAP` or `GATHER`), turns of joints in degrees, and the body's `lift` and `ahead` |
| `fx` | Effects, each of a `kind` (`TRAIL`, `GLOW`, `RING`, `SPARKS`, `MOTES`, `SHAKE`, `SHARDS`, `SPIKES`, `BOLT`, `WAVE` and others), at the player or the target, from `from_ms` for `for_ms`, with a colour, size, count, height and angle |
| `stop_ms` | How long the move holds still at the moment of the hit, which gives a blow its weight |

[Graphics](graphics.md#fx) draws the fx kinds and their sounds.

## An example

Thrust is a starting skill that steps into a stab 2.4 m long, landing 520 ms into a 1.4 s cast for
35 damage and a 0.4 m push. Its move has three keys and its look five effects, a trail and an edge
along the blade, and sparks, a glow and a slash where it lands.

```protobuf
--8<-- "common/content/skills.txtpb:thrust"
```

## Adding a skill

1. Add a `skills` entry with the next free id, its `level`, `cooldown_ms`, `effect` and `look`.
2. Have a trainer teach it, by adding its id to the `teaches` of a kind of NPC in `npcs.txtpb`, or
   list it in `starting`.
3. Run `scripts/po.py` for its name, and translate it in `client/po/ro.po`.

The servers and the client refuse a file whose skills break these rules (`common/content/skills.cc`).

| Rule | Why |
|---|---|
| A skill has a `level` | Without one it would be everyone's from the start |
| `hit_ms` is at most `cast_ms` | A skill lands before it's over |
| `blows`, `strides` and the move's keys go forward in time and end within `cast_ms` | A swing's are checked against the weapon's own time instead |
| `starting`, `attack` and each `next` name skills that exist | |

A skill without its `effect` goes into the content hash, which makes a new look or name a client
rebuild, while damage, reach and timing change with a restart of the world servers
([Content](content.md#client-hash)).
