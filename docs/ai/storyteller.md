# The storyteller

The Storyteller, an NPC of the Meadows and the Ashlands (kind 5 in `data/npcs.txtpb`), writes stories
with a small language model that runs beside the servers.

A storyteller tells a story from a few words a player types into the story window, such as
`dragon castle gold`. The story comes back in chat under the storyteller name, to that player alone.
The name is translated, since the server sends the storyteller's kind, while the story stays
English, as the model writes it ([Translations](../translations.md#what-stays-english)).

The stories come from [nanoMMO-storyteller](https://huggingface.co/nenuadrian/nanoMMO-storyteller), a language model
with 110 million parameters on the Hugging Face Hub, at the `v1` tag. It started from a model of
[mvGPT](https://github.com/nenuadrian/mvGPT), which is built from scratch in a separate series, and learned to write
about the lands of the game from three words ([Trained models](models.md#the-storyteller)). `storyteller/` is mvGPT's
completions server from the `ep014/end` tag, an OpenAI-style `POST /v1/completions` on port 8000 that batches
concurrent requests, up to 16 at once (`storyteller/README.md`).

## Turning it on

The storyteller is off by default, since the image has PyTorch in it and the first start downloads the
model. Compose leaves the `storyteller` service out unless the `stories` profile is on, and a world asks
for stories once `NANOMMO_STORYTELLER_HOST` names the machine that writes them.

```bash
NANOMMO_STORYTELLER_HOST=storyteller docker compose --profile stories up -d --build
```

| The worlds run | Do |
|---|---|
| Under Compose | The command above, or `COMPOSE_PROFILES=stories` and `NANOMMO_STORYTELLER_HOST=storyteller` in `.env`, which keep it on |
| From `build/` | `docker compose up -d --build storyteller`, then `NANOMMO_STORYTELLER_HOST=127.0.0.1 ./build/bin/nanommo_server` |
| From a [release](../deployment.md#from-a-release) | A storyteller on the `nanommo_default` network, with the name it has there as `NANOMMO_STORYTELLER_HOST` in `.env` |

A world with a storyteller logs `stories from` and the host as it starts, and sets `tells_stories` on the
NPCs that tell them. Without one the client doesn't offer the window for a story, while the Storyteller
still stands in the town and gives quests. This asks the service for a story without the game.

```bash
curl localhost:8000/v1/completions -H 'Content-Type: application/json' \
  -d '{"prompt": "Words: dragon, castle, gold\nStory:", "max_tokens": 100}'
```

## How a story is told

<!-- diagram: story -->

| Setting | Value | Where |
|---|---|---|
| Talking reach | 4 m, checked by client and server | `kTalkReach`, `common/content/npcs.h` |
| Words used | the first 3, lowercased | `kStoryWords`, `server/world/stories.h` |
| Rate | one story per 10 s per player, from a token bucket | `BucketFor`, `server/net/clients.cc` |
| Tokens | 100 at most | `kMaxTokens`, `server/net/storyteller.cc` |
| Requests in flight | 16 server threads | `kThreads`, `server/net/storyteller.cc` (class in `server/net/storyteller.h`) |
| Timeout | 10 s | `kTimeoutSeconds`, `server/net/storyteller.cc` |
| Chat line | at most 200 bytes | `kMaxChatLength`, `common/protocol/chat.h` |
| Host | `NANOMMO_STORYTELLER_HOST`, empty by default, which turns stories off | `server/main.cc` |

- A click casts a ray from the camera through the mouse (raylib's `GetScreenToWorldRay`), and the
  client picks the nearest talking NPC along it, by a box around where a person stands
  (`GetRayCollisionBox`, `client/render/picking.h`), when you're within talking reach. The cursor turns
  into a hand over one. Whether an NPC tells stories comes from the server, as `Npc.tells_stories`, for
  the kinds with `talks` in `data/npcs.txtpb`.
- The words go to the server with your input, as `talk` with the NPC id. The server checks that the
  NPC is in your land, talks and is within 4 m, and cleans the words like a chat line
  ([Chat](../chat.md)).
- The prompt is the one that the model learned from, `Words: dragon, castle, gold\nStory:`
  (`server/world/stories.h`). The vocabulary has 32,768 pieces of words, with single bytes among them, which spell
  each word that a player types.
- `MVGPT_REPO` and `MVGPT_REVISION`, set in `storyteller/Dockerfile`, name another model on the Hub.
- A player who is too far away or asks too soon gets an unnamed line saying so.
- The server asks from 16 separate threads, which keeps the tick from waiting on the model. A story
  takes 3.5 to 4.3 s on one core of an AMD EPYC server, eight asked for at the same moment take up to 9.1 s, and the
  service uses up to 475 MB of memory. One that runs past 10 s fails, as do all requests while the storyteller is
  down, and the NPC then says it can't think of a story. A client from before `tells_stories` gets the
  same answer from a world without a storyteller.
- A story cut off by the token limit ends at the last full stop. The server breaks it into chat
  lines after the last sentence that fits, cleans each like a player's, and sends them over TCP
  like chat.
- `nanommo_stories_total` counts stories told, refused or failed, and
  `nanommo_story_duration_seconds` times them from request to telling. The dashboard shows stories
  a minute and the median and 99th percentile wait.

A server with OpenAI's completions API, such as vLLM, can replace the storyteller, provided the model
writes stories from words like these.
