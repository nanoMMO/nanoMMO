# NPCs

Kinds of NPC, and where each NPC stands, are in `data/npcs.txtpb` (see [Content](content.md)).
NPCs stand near the middle of their land, where players start. The server leaves out an NPC whose
ground isn't walkable, which another world seed can cause.

| Id | Kind | Stands in | Does |
|---|---|---|---|
| 1 | Guard | Meadows, beside the road to the gate | gives quests ([Quests](gameplay.md#quests)), and is met in the first one |
| 2 | Merchant | Meadows, behind the market stall, and Ashlands | sells pets, cloaks and a horse ([Pets](gameplay.md#pets), [Cloaks](gameplay.md#cloaks), [Mounts](gameplay.md#mounts)) |
| 3 | Healer | Meadows and Ashlands | gives quests |
| 4 | Ash Warden | Ashlands | gives quests |
| 5 | Storyteller | Meadows, by the bookshop, and Ashlands | tells stories ([The storyteller](ai/storyteller.md)), and in the Meadows gives the quest that characters start with |
| 6 | Trainer | Meadows and Ashlands, a few steps from the start | teaches skills ([Learning skills](gameplay.md#learning-skills)) |
| 7–9 | Herald of Concordia, Fortuna, Victoria | Meadows, round the open watchtower at the north-west of the town | swears players to a faction and sends its own to Campus Martius while it's open ([Factions](gameplay.md#factions)) |
| 10 | Gate Guard | Meadows, two just outside each of the town's four ways in | keeps the gate, with a line to say |

Campus Martius has no NPCs. The client draws an NPC name in green under the pointer, or always with
NPCs on in the settings, and the mark of a quest for you either way. What an NPC says when a quest asks
players to meet it is in the quest's `meet` ([Quests and recipes](quests.md#people-to-meet)).

## The schema

??? note "common/content/npcs.proto"

    ```protobuf
    --8<-- "common/content/npcs.proto"
    ```

| Part | Read by | Holds |
|---|---|---|
| `id`, `name` | both | An id from 1, kept for good, and the English name, translated as `npc <id>` ([Translations](translations.md)) |
| `talks` | both | Whether players can talk to it, which makes it a storyteller |
| `teaches` | both | The skills it teaches, by id, which makes it a trainer |
| `sells` | both | The items it sells, by id, with the `price` of one in gold, which makes it a merchant |
| `lines` | client | What it says over its quests, a `text` per line, translated as `npc <id>`, which shows to a player with the flags in its `needs` and none of those in its `unless` |
| `look` | client | Skin, hair colour, hair by its place in the figures file, the item in its main hand (`weapon`), the items it is `wearing`, and the `color` of what is dyed |

The file also holds `spawns`, each NPC by its kind and land, `x` metres east and `z` metres south of
the middle of the land, facing `yaw` radians, on a `storey` of the land's
[castle](castles.md) if it isn't on the ground. A spawn's `where` names the landmark beside it for the
quest tracker, such as "by the bookshop", and changes with the position when the NPC moves to
another one.

## An example

The Trainer teaches fifteen skills, by their ids in the skills file, and wears the Linen Shirt,
Cloth Trousers and Leather Boots (items 8, 9 and 11) with the Sword in hand.

```protobuf
--8<-- "data/npcs.txtpb:trainer"
```

The Merchant sells the pets, the cloaks and the horse, and wears the first pet, which sits behind the
stall.

```protobuf
--8<-- "data/npcs.txtpb:merchant"
```

In the Meadows, the NPCs stand round the square, up to 22 meters from the point south of its
fountain where players start. The merchant stands behind the market stall, facing over its counter,
the guard where the eastern street leaves the square, which is the way to the gates, the healer by
the apothecary, the trainer by the armory, the storyteller by the bookshop and the heralds by their
hall. The gate guards stand 1.5 m outside the wall, beside the posts 4 m either side of each way in,
facing out along the road. A spawn with a `way` stands by where the wall crosses that way, which a
world's seed moves, with `x` across the way to the right looking out, `z` out from the wall and a
`yaw` of 0 facing out (`PlaceOf` in `server/world/npcs.cc`). The content check leaves those out of
its check for buildings, and the server leaves one out where its ground isn't walkable, as it does
other NPCs.

```protobuf
--8<-- "data/npcs.txtpb:meadows"
```

## Checks

A kind has a skin (`the <name> has no skin`, `common/content/npcs.cc`), and each spawn names a kind
and a land that exist. Across files, a kind's hair is in the figures file, what it wears and holds in
the items file, what it teaches in the skills file, and what it sells in the items file at a price
above 0 ([Content](content.md#reading-and-checking)).
Kinds go into the content hash with their names, `talks`, looks, `teaches`, `sells` and `lines`, which makes
a change to them a client rebuild.

## On the server and the client

An NPC is a small `Npc` in each land's `World`, with ids apart from the monsters', and has no health,
level, experience or AI. NPCs aren't saved, since the content restores them each time a server
starts.

- NPCs don't move, which lets the server put them into their interest cells once, as it spawns them,
  and players get the NPCs near them as they get players and monsters
  ([What each player gets](networking.md#what-each-player-gets)).
- They don't change either, and go out by kind once a second with the names and levels, in one
  world message out of 20.
- The client keeps an NPC for 3 s after the world it last came in (`kNpcTimeout`,
  `common/protocol/parts.h`), which covers one or two lost UDP datagrams. It drops NPCs gone for
  longer, such as when you walk away, and a new land starts empty.
- The client draws NPCs as people, on the players' characters, in what their kind wears and with
  their own skin and hair ([Characters](graphics.md#characters)), and picks one by a box around
  where a person stands. Until episode 45 they were balls of their kind's colour and size.

Sent by kind, the Meadows' four NPCs took 74 bytes per world message, half of what their names and
looks took. An NPC that walked a round, or whose look changed, would have to go out with each world
like a monster, or in its own message on each change.
