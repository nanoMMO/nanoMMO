# Anti-cheat

The client runs on the player's machine, which lets a modified one send whatever it likes. The server
decides what happens in the world, takes what a client sends as a request, and checks it against the
world as the server has it ([decision 25](decisions/0025-the-server-checks-what-a-client-asks-for.md)).
Anti-cheat software in the client was the alternative, which the player could patch out.

## What the server checks

| Input | Check | More |
|---|---|---|
| Direction, `x` and `z` | Scaled to unit length when longer, and ignored when a number isn't finite (`World::SetInput`) | [Movement](movement.md) |
| Vertical part, `rise` | Clamped to [-1, 1], and ignored when it isn't finite | [Swimming](movement.md#swimming) |
| Numbered inputs | Applied one a tick from a queue of five (`Inputs`, `server/world/inputs.h`) | [Your moves](networking.md#your-own-moves-before-the-server-answers) |
| Skill | Starts if the player knows it and the cooldown is over on the server, and lands on targets in reach | [Skills](skills.md) |
| `target_player` | Kept for the opponent in a started duel or an enemy at war, and dropped otherwise | [Duels](duels.md) |
| `drawn`, the time that a client says it was drawing | Clamped to the last 200 ms (`kMostRewind`) | [Lag compensation](networking.md#blows-where-the-attacker-saw-them) |
| Item actions | Applied by the bag rules on the server (`server/world/inventory.h`), or refused | [Items](items.md#on-the-server) |
| Purchases | At the price on the server, for a player in talking reach of the merchant with the aurei and the room, and up to a stack at a time (`Townsfolk::Buy`) | [The Merchant](npcs.md#the-merchant) |
| Trades | Checked against the bags, with the offered slots locked and a revision per change | [Trading](trading.md) |
| Guild founding | The server reserves the fee from the character's bag and accepts one founding request per character until MySQL answers | [Guilds](guilds.md) |
| Aurei for a guild's bank | A deposit up to the aurei in the bag. A withdrawal by the leader, up to the aurei in the bank, with the rank and the balance read under a lock on the guild | [The bank](guilds.md#the-bank) |
| A friend by name | Refused unless a character of the world has the name, for the name of the player, for one listed already and past 100. A list shows whether someone plays and their land, which a player can't opt out of | [Friends](friends.md) |
| A seat to sit down on | Refused past 2 m or behind a wall, on a seat that somebody has, and for a player who rides, flies, swims or uses a skill | [Sitting down](movement.md#sitting-down) |
| Chat line | Cleaned of control characters, which stops a line from faking another player's, and dropped over 200 bytes | [Chat](chat.md) |
| Commands of a game master, such as `teleport`, `give` and `ban` | Dropped silently unless the character is one of the world's game masters (`GameMasters::Act`) | [Game masters](game-masters.md) |
| Hello to Campus Martius with a token from the login server | Turned away with the lease released unless the character is sworn to a faction. A sworn one lands at the base of the faction, as a march would put it, and is saved beside the herald of that faction | [Campus Martius](networking.md#campus-martiuss-messages) |
| `forwarded_for`, the address of a page behind the gateway | Taken from private addresses alone, and once | [Accounts](accounts.md) |
| A message over 64 KiB | Closes the connection (`kMaxMessageSize`, `common/protocol/framing.h`) | |

`world_fuzzer` sends the world mutated messages under the sanitizers and checks that the players stay
valid ([Fuzzers](checks.md#fuzzers)).

## Rate limits

A [token bucket](https://en.wikipedia.org/wiki/Token_bucket) per player and kind of action limits how
often a client can ask (`BucketFor`, `server/net/clients.cc`). An action over the limit is dropped, and
the player is told in the chat. Logins have two buckets on the login server.

| Action | At once | Then |
|---|---|---|
| Chat lines, whispers and rolls | 5 | one per 2 s |
| Item actions, purchases and trade actions, from one bucket | 10 | 10 a second |
| Guild actions, the bank included | 3 | one a second |
| Friends added, removed or looked up | 3 | one a second |
| Duel and party actions, from one bucket | 3 | one a second |
| Crafting, fishing, harvesting and the [devices of a dungeon](dungeons.md#devices), from one bucket | 3 | one a second |
| Requests to [sit down](movement.md#sitting-down) | 3 | one a second |
| The start and the end of [cinematics](cinematics.md#while-it-plays) | 3 | one a second |
| Reports | 3 | one a minute |
| Stories | 1 | one per 10 s |
| Logins and new accounts, per address | 20 | one per 2 s |
| Logins and new accounts, per account name | 5 | one a minute |

## The red-team client

`nanommo_cheat` (`tools/cheat/main.cc`) is the server's red-team client, a windowless player that
breaks one client rule at a time and prints what it gets. It runs beside the servers with a separate
account, as `nanommo_cheat <name> <password> <cheat>`. For a trade, a duel or a war it also names a
partner, as `nanommo_cheat <name> <password> <cheat> <partner>`, and the partner runs `take` for a
trade, accepts in their client or runs `duel` for a duel, and runs `feed` for a war.

| Cheat | Sends | Result |
|---|---|---|
| speed | Three running inputs a tick | 5.2 m/s, the running speed, as the server applies one input a tick (`ServerTest.MoreInputsThanTicksDontRunFaster`) |
| teleport | A direction of 1000, then a NaN | 5.2 m/s, since directions are scaled to unit length and a NaN is ignored, which keeps the last keys in force |
| none, a test | A dive of 1000, then a NaN | The dive speed, down to the bed, as the vertical input is clamped to [-1, 1] and a NaN is ignored (`Swimming.AModifiedClientDivesNoFasterAndNoDeeper`) |
| none, a test | A walk backwards with the run key | 1.32 m/s, as the run is ignored, with the facing set by the server (`World.WalksBackwardsFacingAgainstTheWay`) |
| reach | A swing at a monster 20 m away | No hit from there, as the server runs the player up to the monster first |
| rapid | The first skill ten times a tick | No more hits than at the cooldown of the skill, which the server keeps |
| cancel | The weapon into the bag as each blow lands, back two ticks later | No faster swings, as a skill keeps the timings of the weapon it started with and a landed swing plays out (`World.PuttingTheWeaponAwayAfterItsBlowDoesntSwingSooner`) |
| swap | The sword offered, then, with the partner ready, a move of the sword to another slot and then a ready | An offered place is held until the trade ends, which refuses the move and gives the partner the sword (`Trades.WhatsOfferedStaysWhereItIsUntilTheTradesOver`). A trade completes when all places still hold what was offered (`Trades.AnItemMovedAfterItsOfferedIsntGivenTwice`) |
| run | The sword offered, then, with the partner ready, a ready and an immediate logout | A trade saves both bags together as it completes, and a leaving player is saved as they go, which brings it back without the sword (`ServerTest.ATradeAndALeaveLeaveOneSword`) |
| twice | A hello to the world's second instance with a token, once a second for 20 s until let in, while the bot trades the sword away on the first and leaves. On the second, which loaded the bag before the trade, a move of the sword into the bag | A character plays on the instance holding the lease, which makes the second turn it away and lets the trade stand (`ServerTest.ACharacterPlaysOnOneInstanceAtATime`). If the first stalls past a lease, the second can take the character and the first, unable to save it, drops it (`ServerTest.AnInstanceDropsAPlayerWhoseLeaseItsLost`) |
| stale | In a duel, a `drawn` a second before the newest world it has (a client says 60 to 150 ms), to hit the opponent where they were a second ago | Capped at 200 ms since lag compensation came in 0.82.0 (`Inputs.AClaimFurtherBackThanTheMostIsTheMost`), and blows land within reach of where the opponent was then (`ServerTest.ADuelBlowLandsWhereTheClientDrewThemUpToTheMost`). It prints the claim, the distance to the opponent then and now, and the blows that land. The gain over a client beside the server, which draws 60 ms in the past, is about 140 ms, or 0.65 m on a runner |
| farm | In a war with a friend in the other guild, who runs `feed` (stands still until killed, respawns at once and walks back), picks them and swings each tick | 2 kills of 17 scored in 6.5 minutes, as a victim scores for a war once per five minutes at most (`Wars.AVictimScoresOnceEveryFiveMinutes`). The kills still happen |

`walk`, `fight`, `swing`, `take`, `duel` and `feed` keep the rules, for comparison.

A cheat that is found to work gets a fix and a test in the same release. These cheats worked until
they were fixed.

| Cheat | Fixed in | What it got before |
|---|---|---|
| cancel | 0.72.0 | The next swing started once the weapon was back, about twice as often |
| swap | 0.75.0 | The partner got the copy made at the offer while the sword stayed, three swords from two |
| run | 0.75.0 | It left before the tick that would have saved the bag and came back to the pre-trade bag in Redis, three swords from two |
| twice | 0.79.0 | Both instances saved it, and the second wrote the pre-trade bag over the trade, three swords from two |
| farm | 0.92.0 | All scored, 15 to 0 in six minutes, 2.6 a minute, for as long as the war lasted |

## Copied items

An item that doesn't stack carries a random 64-bit serial, which follows it through moves and trades
([Saving](saving.md)). After each flush the saver counts serials shared by more than one `player_items`
row, as an item and a copy of it are the one way to share one. MySQL reads them from their index, a
[B-tree](https://algs4.cs.princeton.edu/62btree/BTree.java.html) with equal serials side by side.

Prometheus gets the count as `nanommo_duplicate_items`, and `ItemsDuplicated` fires once it has been
above zero for a minute ([Alerts](monitoring.md#alerts)). The minute lets a trade the saver read half of
mid-batch become whole at the next flush, 5 s later. The `trades` table records who gave whom each
serial.

A character plays on the one instance that holds their lease, since two instances that both save a
character can copy an item, as `twice` did
([One instance at a time](saving.md#one-instance-at-a-time)).

## What a client is sent

- A client gets the players and monsters in the 32 m cells around the local player, two cells out in all
  directions ([What each player gets](networking.md#what-each-player-gets)), which bounds what a modified
  one can show on a map or through walls to that area.
- A bag goes to the owner alone.
- What a blow was rolled with goes to the player who struck, for blows at monsters. Blows at players leave it out, since it
  has the dodge of the other player.
- The random number of a roll stays on the server. The world draws the rolls and the loot from one `std::mt19937`, whose next
  numbers follow from enough of the earlier ones.
- An invisible game master is left out of what other players get.

## Reports and bans

Players report others with `/report`, and the website lists the reports for someone to handle. A game
master can `/kick`, `/mute` and `/ban`, and the login server turns a banned account away
([Game masters](game-masters.md)).

## What isn't covered

- A client that keeps the rules while a program plays it, as our bots do, isn't detected.
- Walls and hills don't count in what a client is sent, which lets a modified one show the units behind
  them.

## Decisions

| Decision | Topic |
|---|---|
| [2](decisions/0002-an-authoritative-server-at-a-fixed-tick.md) | The server decides what happens in the world |
| [25](decisions/0025-the-server-checks-what-a-client-asks-for.md) | The server checks what a client asks for |
| [28](decisions/0028-a-trade-is-checked-against-the-bags-and-saved-as-one.md) | How a trade is checked and saved |
| [31](decisions/0031-a-character-is-leased-to-one-instance-at-a-time.md) | A character plays on one instance at a time |
| [34](decisions/0034-duel-blows-are-checked-where-the-attacker-saw-the-target.md) | Why the server believes a client up to 200 ms back |
| [74](decisions/0074-gold-for-a-guilds-bank-travels-in-the-bag-until-mysql-has-it.md) | How aurei move between a bag and a guild's bank |
| [42](decisions/0042-a-war-kill-counts-once-and-nobody-leaves-a-war.md) | A victim scores once per five minutes |
