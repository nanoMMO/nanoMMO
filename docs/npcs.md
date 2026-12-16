# NPCs

Kinds of NPC, and where each NPC stands, are in `data/npcs.txtpb` (see [Content](content.md)).
NPCs stand near the middle of their land, where players start. The server leaves out an NPC whose
ground isn't walkable, which another world seed can cause.

| Id | Kind | Stands in | Does |
|---|---|---|---|
| 1 | Guard | Meadows, beside the road to the gate | gives quests ([Quests](gameplay.md#quests)) |
| 2 | Merchant | Meadows and Ashlands | has no function yet |
| 3 | Healer | Meadows and Ashlands | gives quests |
| 4 | Ash Warden | Ashlands | gives quests |
| 5 | Storyteller | Meadows (opposite the guard) and Ashlands | tells stories ([The storyteller](#the-storyteller)) |
| 6 | Trainer | Meadows and Ashlands, a few steps from the start | teaches skills ([Learning skills](gameplay.md#learning-skills)) |
| 7–9 | Herald of Concordia, Fortuna, Victoria | Meadows, in a row west of the start | swears players to a faction and sends its own to Campus Martius while it's open ([Factions](gameplay.md#factions)) |

Campus Martius has no NPCs. The client draws an NPC name in green under the pointer, or always with
NPCs on in the settings, and the mark of a quest for you either way.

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
| `lines` | client | What it says over its quests, a `text` per line, translated as `npc <id>`, which shows to a player with the flags in its `needs` and none of those in its `unless` |
| `look` | client | Skin, hair colour, hair by its place in the figures file, the item in its main hand (`weapon`), the items it is `wearing`, and the `color` of what is dyed |

The file also holds `spawns`, each NPC by its kind and land, `x` metres east and `z` metres south of
the middle of the land, facing `yaw` radians.

## An example

The Trainer teaches twelve skills, by their ids in the skills file, and wears the Linen Shirt,
Cloth Trousers and Leather Boots (items 8, 9 and 11) with the Sword in hand.

```protobuf
--8<-- "data/npcs.txtpb:trainer"
```

The Meadows have eight NPCs within ten metres of where players start, with the heralds in a row to
the west.

```protobuf
--8<-- "data/npcs.txtpb:meadows"
```

## Checks

A kind has a skin (`the <name> has no skin`, `common/content/npcs.cc`), and each spawn names a kind
and a land that exist. Across files, a kind's hair is in the figures file, what it wears and holds in
the items file, and what it teaches in the skills file ([Content](content.md#reading-and-checking)).
Kinds go into the content hash with their names, `talks`, looks, `teaches` and `lines`, which makes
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

## The storyteller

A storyteller tells a story from a few words a player types into its window, such as
`dragon castle gold`. The story comes back in chat under the storyteller name, to that player alone.
The name is translated, since the server sends the storyteller's kind, while the story stays
English, as mvGPT writes it ([Translations](translations.md#what-stays-english)).

The stories come from [mvGPT](https://github.com/nenuadrian/mvGPT), a small language model built from
scratch in its own series, trained to write short children's stories from a few words, on the
Hugging Face Hub at its `ep003-sft` tag. `storyteller/` is mvGPT's completions server from its
`ep014/end` tag, an OpenAI-style `POST /v1/completions` on port 8000 that batches concurrent
requests, up to 16 at once (`storyteller/README.md`). Compose runs it as the `storyteller` service,
with the model it downloads on first start kept in a volume. These commands start it and ask for a
story.

```bash
docker compose up -d --build storyteller
curl localhost:8000/v1/completions -H 'Content-Type: application/json' \
  -d '{"prompt": "Words: dragon, castle, gold\nStory:", "max_tokens": 100}'
```

| Setting | Value | Where |
|---|---|---|
| Talking reach | 4 m, checked by client and server | `kTalkReach`, `common/content/npcs.h` |
| Words used | the first 3, lowercased | `kStoryWords`, `server/world/stories.h` |
| Rate | one story per 10 s per player, from a token bucket | `kStoryBurst`, `kStoryRefill`, `server/net/server.cc` |
| Tokens | 100 at most | `kMaxTokens`, `server/world/storyteller.cc` |
| Requests in flight | 16 server threads | `kThreads`, `server/world/storyteller.cc` (class in `server/world/storyteller.h`) |
| Timeout | 10 s | `kTimeoutSeconds`, `server/world/storyteller.cc` |
| Chat line | at most 200 bytes | `kMaxChatLength`, `common/protocol/chat.h` |
| Host | `NANOMMO_STORYTELLER_HOST`, `127.0.0.1` by default, `storyteller` under Compose | |

- A click casts a ray from the camera through the mouse (raylib's `GetScreenToWorldRay`), and the
  client picks the nearest talking NPC along it, by a box around where a person stands
  (`GetRayCollisionBox`, `client/render/picking.h`), when you're within talking reach. The cursor turns
  into a hand over one. Whether an NPC talks comes from its kind.
- The words go to the server with your input, as `talk` with the NPC id. The server checks that the
  NPC is in your land, talks and is within 4 m, and cleans the words like a chat line
  ([Chat](gameplay.md#chat)).
- The prompt is the one mvGPT learned from, `Words: dragon, castle, gold\nStory:`
  (`server/world/stories.h`). Its vocabulary is the 10,000 commonest words of its stories, which has
  dragon, castle and sword, while words such as warden or healer reach it as unknown.
- A player who is too far away or asks too soon gets an unnamed line saying so.
- The server asks from its own 16 threads, which keeps the tick from waiting on the model. A story
  takes a second or two. One that runs past 10 s fails, as do all requests while the storyteller is
  down, and the NPC then says it can't think of a story.
- A story cut off by its token limit ends at its last full stop. The server breaks it into chat
  lines after the last sentence that fits, cleans each like a player's, and sends them over TCP
  like chat.
- `nanommo_stories_total` counts stories told, refused or failed, and
  `nanommo_story_duration_seconds` times them from request to telling. The dashboard shows stories
  a minute and the median and 99th percentile wait.

A server with OpenAI's completions API, such as vLLM, can replace the storyteller, provided its model
writes stories from words like these.
