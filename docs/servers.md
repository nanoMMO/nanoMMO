# The servers

The servers are C++ programs on Asio, with a world server per world, which runs its lands at 20 ticks
a second behind a login server that players reach first. The worlds share MySQL and Redis with the
login server, which finds them through Consul, where they register, while two programs work behind
them, the saver, which moves the players that the worlds saved in Redis into MySQL, and the recorder,
which takes their events from Redis into ClickHouse.

The diagram follows a world server through a tick from left to right, from the messages of its
clients to what leaves the tick, with the login server above it, whose lines run over the top to the
services it shares with the worlds.

<!-- diagram: servers -->

| Part | What it does | Code |
|---|---|---|
| Login server | Answers a login or a new account with a session and the characters, and a character with a token for a world, from the worlds that Consul lists | `server/login/`, `server/login_main.cc` |
| Session | Carries the messages of a client over TLS, from the hello with the token of the login server on, and the worlds as well until UDP works | `server/net/session.h` |
| Datagrams | Send a player the worlds over UDP once their token comes in a datagram, to its source address, in parts of up to 1,200 bytes | `server/net/listen.h`, `common/protocol/parts.h` |
| Inputs | Hold the numbered inputs of a player, three deep, until their tick, which lets the client know the tick that moved it | `server/world/inputs.h` |
| Copies | Run the lands, a copy for an open land from the start and one for a party or a player who goes into a dungeon, with the players, monsters and NPCs in them | `server/world/` |
| Monsters | Think per tick in the cells that players receive, and once a second elsewhere | `server/world/monsters.h` |
| Storyteller | Asks mvGPT for the stories that players ask a Storyteller NPC for, on a pool of 16 threads, which keeps the tick from waiting on the model | `server/world/storyteller.h` |
| Services | Take the messages of the players by subject, such as chat, guilds, parties and trades, and send back what comes of them ([Services](services.md)) | `server/net/` |
| Broadcast | Sends a player the players and monsters in their 32 m cell and two cells out in all directions, from pieces serialized once a tick, leaving out what their client has already, within 48 KB a second | `server/net/interest.h`, `server/net/remembered.h`, `server/net/budget.h` |
| Players | Load a player who joins from MySQL, with what Redis has on top, and save the players who changed into Redis after a tick, in one round trip | `server/storage/players.h` |
| Storage thread | Runs the calls to MySQL and the logins in order, on connections that it alone uses, and posts the answers to the game's thread | `server/storage/storage_thread.h` |
| Leases | Hold a player on one instance, with a lease in Redis that the instance renews once a second and that runs out after 10 s | `server/storage/players.h` |
| Events | Add the events of the game to a Redis stream, which keeps the tick from waiting on the analytics | `server/telemetry/events.h` |
| Heartbeat | Registers the world with Consul and sends it heartbeats two seconds apart, on another thread, which keeps a slow Consul from holding up a tick | `server/net/heartbeat.h`, `server/login/consul.h` |
| Metrics | Measure the ticks, the bytes sent and the players for Prometheus, while the spans of the traces go to Tempo | `server/telemetry/` |
| Saver and recorder | Move the players from Redis into MySQL, and the events from the Redis stream into ClickHouse, as separate programs beside the worlds | `server/saver_main.cc`, `server/recorder_main.cc` |

[The services of a world server](services.md) lists the classes that `ChatService`, `GuildService` and the
others are, with what they do and the order a tick calls them in.

The website of the series draws the whole game, from the clients to the storage and the monitoring, on
[its home page](https://nanommo.github.io).
