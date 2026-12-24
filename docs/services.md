# The services of a world server

A world server is one program with one thread for the game, which runs the sockets, the messages of the
clients and the 20 ticks a second. `Server` (`server/net/server.h`) accepts the connections, logs the
players in and calls the services in a fixed order. A service is a class for one subject, such as chat or
guilds, which keeps the data of that subject private. They all run on the same thread, which is why they
call each other directly and work without locks.

```
 client --TCP--> Session --> Server::HandleInput
                                   |
        +---------------+----------+-----+-----------------+
        v               v                v                 v
   ChatService    GuildService     PartyService      PlayerActions
   GameMasters    CampusMartius          |                 |
        |               |                |                 |
        +---------------+-------+--------+-----------------+
                                |
              +-----------------+-----------------+
              v                                   v
           Copies                              Clients
   the lands and who's in them       the sessions, by player id
              |                                   |
              +--> HeldPlayers --> Redis          +--TCP--> client
              +--> Snapshots ----------------------UDP----> client
              +--> Updates ------> Clients
```

## What each one does

| Service | What it does | What it keeps | Guide |
|---|---|---|---|
| `Clients` | Sends messages, notices and refusals to players, and limits how often a player can chat, trade, craft or report | The session and the rate limits of a player | [Networking](networking.md) |
| `HeldPlayers` | Saves the players who changed after a tick, renews their leases once a second and passes a player to another instance | The leases, the progress saved last, and where a player goes back to after Campus Martius | [One instance at a time](saving.md#one-instance-at-a-time) |
| `ChatService` | Takes the lines of all channels, whispers, emotes, dice, item links and map marks, and sends the earlier lines at login | The lines of the tick, and who is muted until when | [Chat](gameplay.md#chat) |
| `GuildService` | Founds, joins, leaves and disbands guilds, starts wars between them and sends members their guild | The guilds of the players here, and the wars of the world | [Guilds](gameplay.md#guilds), [guild wars](gameplay.md#guild-wars) |
| `PartyService` | Invites to parties, and sends members the health and level of the others | The parties, and the message each party got last | [Parties](gameplay.md#parties) |
| `PlayerActions` | Takes what players do with NPCs, items and each other, which covers shops, quests, trades, duels, crafting, fishing and the deliveries from the website | The deliveries that wait for room in a bag | [Trading](gameplay.md#trading), [quests](gameplay.md#quests) |
| `CampusMartius` | Opens and closes the battlefield on the server that runs it, and sends players there from the other worlds | The opening hours, the countdown and the kills by faction | [Campus Martius](factions.md#campus-martius) |
| `GameMasters` | Takes the commands of game masters and the reports of players | The names of the game masters, and the time and weather they set | [Game masters](gameplay.md#game-masters) |
| `Snapshots` | Sends clients the units around their player after a tick, over UDP where it works | What each client has already, and its UDP address | [What each player gets](networking.md#what-each-player-gets) |
| `Updates` | Sends bags, quests, trades and drops over TCP when they change | The revisions sent last | [Networking](networking.md) |

The code of a service is in `server/net/`, in a header and a source file with its name, such as
`server/net/chat_service.h` for `ChatService`. [The servers](servers.md) has the parts around them, among
them the monsters, the storage and the programs that run beside the worlds.

## The order of a tick

`Server::Tick` calls them in this order, 20 times a second.

1. The next input of each player is applied to their land.
2. `GuildService::ReadWars` asks for the wars again once five seconds have passed, and `CampusMartius::Step`
   opens, starts or closes the battle.
3. `Copies::Step` moves the lands on, which is where movement, fights and monsters happen. The rules for
   those are in `World` (`server/world/world.h`), which knows neither clients nor storage.
4. The notices that came out of the step go to their players, and the events go to Redis.
5. `HeldPlayers::SaveChanged` saves the players who changed, and `RenewLeases` keeps them on this instance.
6. `Snapshots` sends the units in view, before the messages of `Updates`, `ChatService`, `GuildService` and
   `PartyService`, because a client has to know a unit before it hears of what happened to it.

A message from a client is handled between two ticks, by `Server::HandleInput`, which hands it to the
service it's meant for.

## Adding one

A new subject gets a class in `server/net/` that takes `Copies` and `Clients` in its constructor. `Server`
holds it as a member, calls it from `HandleInput` for the messages of its subject, and from `Tick` if it has
something to do there. The class drops the data of a player when `Server::Leave` tells it that they left. A
call to MySQL goes through `StorageThread::Run` (`server/storage/storage_thread.h`), with a function for the
query and another that gets the answer on the game's thread, where the player may have left in the
meantime. A slow call on the game's thread would make the tick late for all players.
