# The storyteller

The Storyteller, an NPC of the Meadows and the Ashlands (kind 5 in `data/npcs.txtpb`), writes stories
with a small language model that runs beside the servers.

A storyteller tells a story from a few words a player types into its window, such as
`dragon castle gold`. The story comes back in chat under the storyteller name, to that player alone.
The name is translated, since the server sends the storyteller's kind, while the story stays
English, as mvGPT writes it ([Translations](../translations.md#what-stays-english)).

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
  ([Chat](../gameplay.md#chat)).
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
