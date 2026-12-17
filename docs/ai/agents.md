# Agents in the world

A long-term goal, and one of the questions the [README](https://github.com/nenuadrian/nanoMMO#readme)
asks, is a harness through which an AI agent, or a swarm of them, can follow what happens in a world
and change it while it runs, adding quests, items, NPCs and events on the fly and streaming what the
players need to them. It isn't built yet, and this page is the plan, with the parts of the game it
would stand on and what stands in its way.

## A harness as an MCP server

The harness would be a server of its own that speaks the
[Model Context Protocol](https://modelcontextprotocol.io) (MCP), through which an agent such as
Claude, or one built on an open model, finds the tools a server offers and calls them. It would run
beside the world servers, as the storyteller and the recorder do, read the world through Redis and
ClickHouse, and act in it with the rights of a game master in the lands it is given.

| Tool | What it reads or does | What it would use |
|---|---|---|
| `describe` | The lands, their biomes, NPCs, monster camps, quests, items and recipes | `ReadContent` over `data/*.txtpb` |
| `players` | Who plays in a land, where, at what level and in which faction | A new request to the world server |
| `events` | The newest kills, drops, quests, levels and deaths, as the recorder reads them | The Redis stream `events`, in a consumer group of its own ([Analytics](../monitoring.md#analytics)) |
| `history` | Counts over days, such as the quests that players take and rarely finish | The `events` table in ClickHouse |
| `weather`, `time` | Pins the weather or the time of day over a land, or hands it back | `/weather` and `/time` ([Game masters](../gameplay.md#game-masters)) |
| `battle` | Opens Campus Martius | The Redis key `campus:<world>`, as `scripts/campus.sh` sets it |
| `say` | A line in chat from an NPC kind, such as a herald announcing an event | `Chat` with `npc` (5) ([Networking](../networking.md)) |
| `spawn` | Monsters of a kind at a place, for a raid or an escort, which leave once it ends | A new request to the world server |
| `propose` | A new quest, item, recipe, NPC or monster kind, as an entry with the next id | `CheckContent` and the graph checks ([Content](../content.md#checked-as-a-graph)) |

A swarm would split these by role, with a quest writer that proposes quests from the events, a
director that times weather, raids and battles over a land, and the storyteller as one of its voices,
while the harness keeps one queue of changes per land, which stops two agents from changing the same
land at once.

## What stands in the way

- A client and a world agree on their content through the client hash. A quest or an item that a world
  adds while it runs would change the hash of that world, after which the clients built with the old
  content can't log in to it ([Client hash](../content.md#client-hash)). Content made on the fly would need the world to
  send a client the entries it lacks, as messages of their own, with the hash kept over the content
  that ships with the client.
- The client looks up an item, skill, quest or NPC kind by id, and taking one away that a player holds
  or has open can crash it ([Editing with the game open](../content.md#editing-with-the-game-open)). The
  harness would add and change entries, and retire one by hiding it from new players.
- An agent needs bounds that a person sets and can read afterwards. These are the lands it may change,
  a rate per tool, as the token buckets on chat and stories limit a player, and a record of each change
  in the `events` stream, which lets a person review a change and undo it.
- A model that answers in a second or more can't sit in a tick of 50 ms. The harness would send its
  changes to the world servers as a game master sends commands, which a world applies in its next
  step, while the model thinks outside the tick.

## Where it starts

The harness can start with reading alone, with `describe`, `players`, `events` and `history`, from
which an agent reports on a world without changing it. The game master tools come next, since the
world servers already check them. Proposed content can be tried offline first, in a client started
with `--watch data`, which reads the folder again once a file in it is saved and shows the change
without a restart, while a file that fails the content checks leaves the content as it was.
