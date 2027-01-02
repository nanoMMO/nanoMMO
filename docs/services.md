# The services of a world server

A world server is one program, in which a single thread runs the sockets, the messages of the clients and
the 20 ticks a second. `Server` (`server/net/server.h`) accepts the connections, logs the players in and
passes what they send to a set of classes called services. There is a service for chat, one for guilds,
one for parties and so on, and each keeps the data in it private. They share the thread of the game, which lets
them call each other directly and work without locks.

<!-- diagram: services -->

## What the services do

| Service | What it does | What it keeps | Guide |
|---|---|---|---|
| `Clients` | Sends messages, notices and refusals to players, and limits how often a player can chat, trade, craft or report | The session and the rate limits of a player | [Networking](networking.md) |
| `HeldPlayers` | Saves the players who changed after a tick, renews their leases once a second and passes a player to another instance | The leases, the progress saved last, and where a player goes back to after Campus Martius | [One instance at a time](saving.md#one-instance-at-a-time) |
| `ChatService` | Takes the lines of all channels, whispers, emotes, dice, item links and map marks, sends the earlier lines at login, and passes on what the other instances of the world said | The lines of the tick, and who is muted until when | [Chat](chat.md), [between instances](chat.md#between-instances) |
| `GuildService` | Founds, joins, leaves and disbands guilds, moves aurei in and out of their banks, starts wars between them and sends members their guild | The guilds of the players here, and the wars of the world | [Guilds](guilds.md), [guild wars](guilds.md#guild-wars) |
| `FriendService` | Adds friends to a player's list and removes them, and tells players which of them come and go | The friends lists of the players here | [Friends](friends.md) |
| `PartyService` | Invites to parties, and sends members the health and level of the others | The parties, and the message each party got last | [Parties](parties.md) |
| `PlayerActions` | Takes what players do with NPCs, items and each other, which covers shops, quests, trades, duels, crafting, fishing and the deliveries from the website | The deliveries that wait for room in a bag | [Trading](trading.md), [quests](quests.md) |
| `CampusMartius` | Opens and closes the battlefield on the server that runs it, and sends players there from the other worlds | The opening hours, the countdown and the kills by faction | [Campus Martius](factions.md#campus-martius) |
| `GameMasters` | Takes the commands of game masters and the reports of players | The names of the game masters, and the time and weather they set | [Game masters](game-masters.md) |
| `Snapshots` | Sends clients the units around their player after a tick, over UDP where it works | What each client has already, and the UDP address | [What each player gets](networking.md#what-each-player-gets) |
| `Updates` | Sends bags, quests, trades and drops over TCP when they change | The revisions sent last | [Networking](networking.md) |

The code of a service is in `server/net/`, in a header and a source file with the name of the class, such as
`server/net/chat_service.h` for `ChatService`. [The servers](servers.md) has the parts around them, among
them the monsters, the storage and the programs that run beside the worlds.

## The order of a tick

`Server::Tick` calls them in this order, 20 times a second.

1. The next input of each player is applied to their land.
2. `GuildService::ReadWars` asks for the wars again once five seconds have passed, and `CampusMartius::Step`
   opens, starts or closes the battle.
3. `Copies::Step` moves the lands on, which is where movement, fights and monsters happen, by the rules in
   [the parts of a world](#the-parts-of-a-world).
4. The notices that came out of the step go to their players, and the events go to Redis.
5. `HeldPlayers::SaveTick` saves the players who changed, and `RenewLeases` keeps them on this instance.
6. `Snapshots` sends the units in view, before the messages of `Updates`, `ChatService`, `GuildService`,
   `FriendService` and `PartyService`, because a client has to know a unit before it hears of what happened to it.

A message from a client is handled between two ticks, by `Server::HandleInput`, which hands it to the
service it's meant for.

## The parts of a world

A land is a `World` (`server/world/world.h`), which has the rules of the game and knows neither clients nor
storage. The client runs one as well when a player is offline. `World` steps the players and the monsters,
with their movement, skills and blows, because a blow touches both sides at once. Trading, duels, quests and
the rest of the rules are in classes that `World` holds, and a service reaches them through it, as in
`land.trading().Ask(id, name)`.

| Part | What it does | What it keeps | Guide |
|---|---|---|---|
| `Trading` | Trades between two players in reach of each other | The offers, and who asked whom | [Trading](trading.md) |
| `Dueling` | Duels, from the request to the winner | The duels, their countdowns and flags | [Duels](duels.md) |
| `GuildWars` | Tells whether two players are at war | The wars of the guilds, and the kills in them until the server takes them | [Guild wars](guilds.md#guild-wars) |
| `Bags` | Moves, wears, uses, throws away and picks up items | What lies on the ground | [The bag](items.md#the-bag), [loot and aurei](items.md#loot-and-aurei) |
| `Professions` | Crafting, harvesting and fishing | What a player makes, harvests or fishes for, in their `Player`, and the harvested crystals and plants of the land | [Crafting](crafting.md), [harvesting](crafting.md#harvesting), [fishing](crafting.md#fishing) |
| `Seating` | Sits players down on benches, chairs and thrones | The seats of a land, and who is on one, in their `Player` | [Sitting down](movement.md#sitting-down) |
| `Townsfolk` | Walks the NPCs, teaches skills, sells items and swears players to a faction | The NPCs | [NPCs](npcs.md) |
| `Quests` | Gives quests, counts the kills and the people met, and hands out the prizes | The quests a player is on and has done, in their `Player` | [Quests](quests.md) |
| `Battlefield` | Hands over the standards and towers of Campus Martius | The field, the captures and the towers that fell | [Campus Martius](factions.md#campus-martius) |

What they share is in `Scene` (`server/world/scene.h`), which has the ground, the players, the clock, the
random numbers, and the notices and events that the server takes after a step. The constructor of a part
takes the scene and the other parts it uses. `Bags`, for example, asks `Trading` whether an item is on
offer.

## Adding a service

Say the game gets mail between players, which needs a `MailService`.

1. Add the message that a client sends for it to `Input` in `common/protocol/nanommo.proto`.
2. Write the class in `server/net/mail_service.h` and `server/net/mail_service.cc`. The constructor takes
   `Copies`, to look players up, and `Clients`, to send them messages.
3. List the source file in `server/CMakeLists.txt`.
4. Add a `MailService` to `Server` as a member, beside the other services.
5. Call it from `Server::HandleInput`, which runs for each message of a client.
6. Call it from `Server::Tick` as well if it has work to do 20 times a second, such as sending new mail.
7. Delete what it keeps about a player in `Server::Leave`, which runs when that player logs out.

Reading the mail from MySQL takes too long for the thread of the game, where it would hold up the tick for
all players. `StorageThread::Run` (`server/storage/storage_thread.h`) does it on another thread and takes two
functions. One runs the query, and the other gets the result back on the thread of the game. The player may
have logged out by then, which the second function has to check.
