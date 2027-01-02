# Saving players and migrations

After each tick the game server saves the players who changed into Redis, one hash per player and world,
`player:<world>:<character id>`, and adds the key to the set `players:unsaved` (see
[Worlds](worlds.md)). The save is one round trip, a Lua script that checks the players' leases and runs
the commands as a unit, which Redis keeps whole or not at all (`Redis::TransactionIf`, see [One instance
at a time](#one-instance-at-a-time)). It takes a few milliseconds a tick with hundreds of players, and
the server holds as many players as it did without saving. Writing each change to MySQL as a statement
instead pushes the tick past the 50 ms at around 50 players, since a save then takes two round trips,
prepare and run, plus a commit that waits for the disk.

| Change | Saved |
|---|---|
| Experience, health, items, skills, quests, the faction or the land | After the tick it happened in, with the player's place |
| The place within a land alone, as of a player who walks | Once in 20 ticks (`HeldPlayers::kPlaceTicks`), with the turns of the players spread over the ticks |
| All of it | When the player leaves, moves to another instance or completes a trade |

<!-- diagram: saving -->

| Field | Holds |
|---|---|
| `world`, `player` | The world and the player's id |
| `x_mm`, `z_mm`, `land` | Where the player is, in whole millimetres from the land's middle, which `players` has in the columns of the same names (V23) |
| `experience`, `health`, `weapon` | Current values, `weapon` being the main hand |
| `skills` | Known skill ids, separated by commas, a designed skill's with the name after an `=` |
| `items` | The bag's `Inventory` message in protobuf bytes, aurei included, written once the bag revision moves, which also adds the key to `items:unsaved` |
| `quests` | The `Quests` message the client gets, in protobuf bytes |
| `faction` | The faction id, empty for none |

A trade changes two bags between ticks. Saved apart, a cut-off save or a player leaving before the
next tick would make or lose an item, which is why a completed trade saves both players in one
transaction before either hears of it, and a player who leaves is saved on the way out
([decision 28](decisions/0028-a-trade-is-checked-against-the-bags-and-saved-as-one.md)). During a
handover a leaving player is not saved, because the next instance has loaded them already.

Items that don't stack carry `items.Stack.serial`, 64 random bits from `std::random_device`, set by
`Scene::Give` and on a new player's kit. An item saved before serials gets one when next loaded,
which moves the bag revision for saving. Potions and bones stack and have none. The serial follows
the item through moves and trades into the row's `state` in MySQL, a field that needed no migration,
and tells a copy from the original.

A completed trade also writes a record to the Redis stream `trades`, in the same script as both bags,
with a unique id (`RandomHex`), the two characters, and what each gave as protobuf JSON for a
`TradeSide`, serials included.

### Items on the ground

Drops are kept in the memory of a world (`Drops`, `server/world/drops.h`) and aren't saved. A restart, a
crash or a handover to another instance loses those that nobody took, which is a loss of up to three
minutes of loot and leaves one copy of an item at most.

| Moment | Where the item is |
|---|---|
| The kill | A new serial, on the ground |
| Picked up | In the bag, and off the ground in the same call of `Bags::PickUp`, which gives it to the first of two takers in a tick |
| The end of that tick | Saved with the bag |
| A crash before that | In no bag, and gone with the world |
| Dropped from a bag | On the ground, where others can't take it until the bag without it is saved (`Dropped::unsaved`) |
| That save fails, or the player lost their lease | Back in the bag of the last save, and removed from the ground (`Copies::BagLost`) |

`nanommo_saver` takes the unsaved players once per five seconds and writes them to `players`, 500 per
`UPDATE` of the character rows, which the login server created (see
[Characters](accounts.md#characters)), joined to a table of the batch's rows. Since a learned skill
stays learned, the saver inserts all known skills into `player_skills` each time and `INSERT IGNORE`
skips existing rows. Deleting a character deletes the skills too. A deleted character, one whose hash is
gone, or one saved by account before characters existed is skipped, which keeps one player from
holding back the rest. The saver writes what is left when it stops.

The sets `players:unsaved` and `items:unsaved` mark what Redis has newer than MySQL, as the flag does in
the [Dirty Flag](https://gameprogrammingpatterns.com/dirty-flag.html) pattern of Game Programming
Patterns. A player who changes on many ticks between two flushes goes to MySQL once.

A batch moves from `players:unsaved` into `players:saving` in one script and stays there until MySQL
commits, after which that set is deleted. If MySQL fails, or the saver dies holding a batch, as one
killed while MySQL hangs does, the next flush moves it back to the unsaved set first. The queue
delivers at least once, as the trades stream does. Before episode 89 the batch came out with `SPOP`
and a MySQL error alone put it back, which let a saver killed mid-flush lose the batch silently
([Reliability](reliability.md#what-the-experiments-found)). The saver assumes one instance of it runs.

| Metric | Meaning |
|---|---|
| `nanommo_unsaved_players` | Players in either set, counted once |
| `nanommo_saver_flushed_timestamp_seconds` | End of the last successful flush, whose age is the saves' objective |

Bags are written when they change. The saver moves each mark from `items:unsaved` into `items:saving`
before reading the hash, which re-marks a bag that changes in between. A bag's old rows are deleted
and the new ones inserted, and a failure between the two would empty it, which makes each batch one
transaction, player rows first since the bag rows need them.

| Column or table | From | Holds |
|---|---|---|
| `player_skills` | V6 | A row per known skill |
| `player_items` | V7 | A row per bag stack and worn item, with the place (`bag 0` to `bag 35`, or a slot such as `main hand`), the item, the count, and `state`, what's particular to that item such as rolls, as protobuf JSON for a stack. Fields a later server adds to a stack go into `state` without a migration. |
| `players.items_revision` | V8 | The bag revision, which keeps a player who emptied their bag from getting the kit again |
| `players.quests` | V9 | Protobuf JSON for `Quests`, with the player's flags and their experience in the crafting professions, read and written whole with the player. A hash without quests leaves the stored ones, and changed quests carry their revision, which lets a player who gave up all of them save as none. |
| `players.gold` | V12 | Aurei from the bag message, written with the bag rows, so an unchanged bag keeps the stored number |
| `trades`, `player_items.serial` | V13 | Trade records (below), and the serial MySQL derives from `state`, indexed |
| `players.build`, `skin`, `hair_color`, `hair` | V16 | Looks, `TINYINT UNSIGNED`, NULL for a character from before looks, whose id then picks them. The login server writes them at creation, they don't change, and the game server reads them with the row, which keeps them out of Redis and the saver. |
| `players.eyes`, `eye_lines`, `mouth` | V24 | The rest of the looks, as V16 has them, NULL for a character from before the choice |
| `players.faction` | V18 | `TINYINT UNSIGNED`, NULL for none, sworn at a herald ([Factions](factions.md#factions)) |
| `player_skills.name` | V21 | The name a player gave a skill they designed, NULL for a skill from a trainer ([Skills](skills.md#designed-skills)) |

The `players` table and the website's rankings are at most about five seconds behind the game. A
faction is permanent, and the saver writes one where the row has none,
`COALESCE(players.faction, saved.faction)`, which a hash from before factions or one with another
faction can't switch. A world reads the MySQL value as the player enters, or the Redis one while the
saver has yet to move it.

A player in Campus Martius is saved by their herald in the Meadows, as a dungeon player is saved
outside the dungeon, with experience, health, bag and skills as they are, which logs them in by their
herald after a logout there or a crash. The dead are saved healed. The kills stay in memory
([Worlds](worlds.md#campus-martius)).

Per batch, the oldest trades in the stream go first, up to 250, each with both players, which gives
MySQL a trade record with both later bags, or none of it. The saver inserts each into `trades` in the
batch's transaction, timed from the stream entry id. The trade id is the primary key and
`INSERT IGNORE` skips duplicates, which records a trade once when a batch committed unbeknown to the
saver, as on a dropped connection, is retried. A record leaves the stream once it is in MySQL.
Deleting a character keeps their trades.

After each flush the saver counts serials shared by more than one `player_items` row, which finds
[copied items](anti-cheat.md#copied-items).

Redis writes the append-only file to disk once a second, which bounds a crash's loss at about a second.
A crash of the game server leaves Redis with the players as of the last tick, except that those who
walked stand where they were up to a second before. On join the game server reads a player from Redis
first, as it is newer, then from `players`, and the bag from Redis or else `player_items`.

```bash
docker compose exec redis redis-cli HGETALL player:Ember:1
docker compose exec redis redis-cli SCARD players:unsaved
docker compose exec redis redis-cli SCARD players:saving
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM player_items'
docker compose exec redis redis-cli XRANGE trades - +
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM trades'
docker compose logs saver
```

## One instance at a time

During a handover a world runs as two instances (see
[Deploying without downtime](deployment.md#deploying-without-downtime)), each knowing the
players on it, and a character could say hello to both and be saved by each over the other, which copied
items (`twice` in [Anti-cheat](anti-cheat.md#the-red-team-client)). A character therefore plays on the
one instance that holds their lease.

| | |
|---|---|
| Key | `playing:<world>:<character>` |
| Value | The instance id as Consul names it, from world and port, and a fencing number from the counter `fencing:<world>`, higher for each lease, as in `Ember-7777 42` |
| Lasts | 10 s (`PlayerCache::kLease`), renewed once a second |

- The instance takes the lease on hello, before loading the player, in a Lua script. A free lease
  goes to the instance with the next number. A lease held elsewhere turns the player away with
  `refused player 7: they're playing on Ember-7777`, and takes no number.
- Renewal is one script per second for all the players on it, each lease renewed while it is still the one
  taken. A crashed instance, or one stopped without letting go, keeps the players for ten seconds at
  most.
- A leaving player is saved and their lease deleted by a script that checks it is still this
  instance's, which frees them to play elsewhere at once.
- In a handover the instance saves the players, issues each a token, hands each lease to the next
  instance with a new number in one script, and then tells the clients. The next instance takes
  over a handed lease. Moves to and from the world's Campus Martius work the same way
  (`HeldPlayers::Move`), between `Ember-7777` and `Ember-7779`. The token comes before the lease moves, which
  keeps a player whose token Redis couldn't issue in place with their lease. Input a moved player sends
  before leaving belongs to the other instance and is dropped.

An instance that stops renewing for ten seconds, as a stopped process or a swapping machine does,
loses the leases, and another instance can take the player with a higher number. The first learns of
it at the next call to Redis, which is why the leases fence the saves. `PlayerCache::Save` writes the
players if each lease, instance and number, is still the one taken, which the writing script checks
first (`Redis::TransactionIf`), and writes none of the save otherwise. An instance that finds a lease
gone, while saving or renewing, drops that player unsaved, logs "couldn't save mordred, as their lease
isn't Ember-7777 2 any more", and saves the rest of the tick again without them. A trade whose save is
refused drops both players, who come back as Redis has them from before it
([decision 31](decisions/0031-a-character-is-leased-to-one-instance-at-a-time.md)).

```bash
docker compose exec redis redis-cli KEYS 'playing:*'
docker compose exec redis redis-cli GET playing:Ember:1
```

## Guilds

A guild changes for players other than the one acting, as when a leader leaves and someone else
leads. A world saving players into Redis could write back a stale guild, which is why guilds live in
MySQL alone, with each change a transaction.

| Table | Has |
|---|---|
| `guilds` | Each guild's id, world and name, with a unique key on the world and the name, which MySQL's default collation compares without case |
| `guild_members` | Each member, by their character's id, the primary key, so a character is in one guild at most, with their grade, where 0 is a member, 1 an officer and 2 the leader. A deleted character's row goes with it, and a guild's rows with the guild |

- Founding inserts the guild and the leader in one transaction, which stops a character already in a
  guild from taking a name.
- Changes lock the guild row first, `SELECT ... FOR UPDATE`, then the member's (`LockFor` in
  `server/storage/guilds.cc`), which serialises them in a fixed order that can't deadlock. A test runs a kick
  and a leave at once on two connections, and the second finds the player gone.
- The roster is read from MySQL at most once a tick per guild, and each world adds who's playing there
  and their level.
- Invitations are Redis keys `guild_invite:<character>` holding the guild id, set with
  `SET ... NX EX 60`, which allows one guild to ask a player at a time across instances and expires the
  key. Joining deletes it once the player has joined or can't, which keeps it for a retry after a
  passing MySQL failure, and saying no deletes it.
- The world server reads a player's guild on join and keeps the guilds of the players on it.
- Lock waits are capped at two seconds, against MySQL's default fifty, since the logins to a world wait
  behind them. The statement then fails as `Aborted` and the player is told to try again.
- MySQL ends a [deadlock](https://dev.mysql.com/doc/refman/8.4/en/innodb-deadlocks.html) by rolling one of the two
  back at once, and `Database` runs that statement or transaction again for up to half a second (`kRetriesFor`,
  `server/storage/database.cc`). Two new accounts that create a character at the same moment are the common case, since
  both lock the gap behind the last account in the index of `players`. Without the second try, one in four failed when
  200 pairs of accounts did so over two connections.

```bash
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM guilds'
docker compose exec redis redis-cli KEYS 'guild_invite:*'
```

## Friends

A friends list is in MySQL alone, as the guilds are.

| Table | Has |
|---|---|
| `friends` (V26) | A row per friend of a character, `player` and `friend`, which are the primary key together, and `added_at`. A deleted character's rows go with it on both sides |

`Friends` (`server/storage/friends.h`) reads a list with a join on `players`, for the names and the levels as the
saver wrote them last. A world server reads it at login and after each change.

## Aurei in a guild's bank

The aurei of a player are in their bag, which the world server holds in memory and saves through Redis, and
those of a guild are in the guild row in MySQL, `guilds.gold` (V25). Aurei that move between the two passes
through a table and through the bag.

| Where | Holds |
|---|---|
| `guild_gold` (V25) | A row per move, with a random id, the guild, the player, the aurei (above 0 into the bank, below 0 out of it), when it moved, and `settled_at`, which is NULL while a payout isn't in a saved bag |
| `Inventory.bank_moves` | The moves of this bag that MySQL may not have yet. It is a field of the bag message, which saves it with the aurei as a unit |

```
 deposit      bag in memory            Redis             saver, one MySQL transaction
              gold - 60, move 7 -----> bag ------------> guild_gold 7, guilds.gold + 60, players.gold

 withdrawal   MySQL transaction        bag in memory            Redis      saver, one transaction
              guilds.gold - 25,  ----> gold + 25, payout 9 ---> bag -----> guild_gold 9 settled,
              guild_gold 9, NULL                                           players.gold
```

- The saver adds a deposit to the guild in the transaction that writes the bag (`WriteDeposits` in
  `server/storage/players.cc`), after an `INSERT IGNORE` of the deposit id. A bag that is written again, as after a
  failed flush, finds the id and adds nothing.
- `Guilds::Withdraw` takes the aurei from the guild and adds a row that isn't settled. The world server reads
  those rows once players have joined, after a withdrawal and at ten-second intervals
  (`GuildService::SettleGold`), and `Bags::PayOut` puts the aurei in the bag unless the bag has a move with
  that id. The saver settles the row in the transaction that writes the bag.
- The sum of `players.gold`, `guilds.gold` and the payouts that aren't settled stays the same through each
  transaction. `GuildBankTest.AServerThatStopsLosesAndDoublesNoGold` stops a server after each step of a
  withdrawal and starts from what was saved.
- A bag drops the moves that MySQL has, which the world server asks about once a second while there are some.
  A bag holds up to 20 (`Inventory::kMostBankMoves`), and a deposit over that is refused.
- A payout can be read while the player leaves for another instance and comes back. The answer to that read
  applies to the players who have been here since it began.
- Deposits lock the guilds before the rows of the players, in the order of the ids, as the changes of a guild do.
- A bag that a player brings along with moves in it is saved again as they join, since a saver from before V25
  writes the aurei and leaves the moves.

[Decision 74](decisions/0074-gold-for-a-guilds-bank-travels-in-the-bag-until-mysql-has-it.md) has the
alternatives.

```bash
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM guild_gold ORDER BY moved_at'
```

## Guild wars

A war ([Guild wars](guilds.md#guild-wars)) changes two guilds and lives in MySQL as well, in
`guild_wars` (V14), with the world, the guild that asked (`challenger`), the one that accepted
(`challenged`), and the start and end. The rows go with either guild, an ended war stays on record,
and the kills are rows in `war_kills` (V15).

- An ask is the Redis key `war_ask:<world>:<guild>:<enemy>`, holding who asked, set with
  `SET ... NX EX 60` as an invitation is. The other leader asking back reads it and deletes it once the
  war has started or can't.
- Accepting is a transaction that locks both guild rows, lower id first, then the leader's, and checks
  that neither guild is at war, as a guild fights one war at a time. A test has two leaders accept each
  other's ask at once on two connections, and the second finds the first's war.
- The world server reads the world's unfinished wars at five-second intervals in the tick, with each side's
  name and score.
- Leaving, removing a member and disbanding check in their transaction, after locking the guild row,
  that it isn't at war (`NotAtWar` in `server/storage/guilds.cc`), and are refused while it is. Since accepting
  locks both rows, a war can't start between check and change. Deleting a character leaves the guild
  the same way and is refused too.

Scoring kills go into the stream `war_kills` in the tick's save script, with an id the world server
assigns (`RandomHex`), the war, the world, the killer, the victim and the killer's guild, whose side
it counts for. Per batch the saver reads the oldest kills, up to 500, inserts them into `war_kills`
with the millisecond Redis took them, in the batch's transaction, and removes them from the stream
once MySQL has them. A war's score is the count of the rows per killer's guild, served by a key on war
and guild. Scores trail the game by a few seconds, the saver's five-second flush plus the world's next
read. A kill whose save Redis rejects, as when it is unreachable, isn't counted.

The blows of a war stop with the first read after the end, up to five seconds late, and the saver writes the
last kills up to five seconds after that. `Guilds::LastWar` therefore leaves out a war that ended less than
ten seconds ago (`Guilds::kWarSettles`), and the world reads the final score of a guild when that time has
passed.

Kills reach MySQL at least once. A batch committed unbeknown to the saver, or whose kills it couldn't
remove from the stream, as when Redis hangs in between, is read again. Before episode 92 the saver
added kills to counts in `guild_wars`, `challenger_kills` and `challenged_kills`, which counted a
re-read batch twice. `tools/bench/chaos.sh war-replay` makes Redis hang at that point, and the scores
exceeded the kills the worlds counted three times out of three
([Reliability](reliability.md#a-wars-kills-counted-twice)). `INSERT IGNORE` now skips a kill whose id
is there or whose war has gone. The count columns are no longer written and stay because 0.91.0
servers read them until replaced. A kill from one of those during a deploy has no id and uses the
stream entry's.

A player scores for a war at most once per five minutes, since the world server remembers per war when
each victim last scored and hands the saver the scoring kills (`Scoring`, `server/world/wars.h`). That is
instance memory, and the next instance starts empty. `nanommo_war_kills_total` counts the kills each
world hands the saver, which the MySQL scores should add up to.

```bash
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM guild_wars'
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM war_kills'
docker compose exec redis redis-cli KEYS 'war_ask:*'
docker compose exec redis redis-cli XRANGE war_kills - +
```

## Deliveries from the shop

The shop on the website ([The website](website.md)) sells items for aurei, and those of a character are in
the bag message, which a world server holds while they play and saves over `players.gold`. A website
that took the aurei would see the world write them back, which is why the website adds a row to
`deliveries` (V22) with the price, and the world server takes the aurei as it hands the item over.

| Column | Holds |
|---|---|
| `player`, `item`, `count`, `price` | The character, the item by the id in `data/items.txtpb`, how many, and their price in aurei |
| `created_at` | When it was bought |
| `delivered_at` | When a world server claimed it, NULL while it waits |
| `refused_at` | When a world server refused it, as the aurei fell short of the price |

- A world server claims the deliveries of the players it holds as they join and at ten-second
  intervals, on a dedicated MySQL connection and thread (`Deliveries`,
  `server/storage/deliveries.h`), as the storyteller has separate threads, which keeps MySQL out of
  the tick. A claim is an `UPDATE` of the row `WHERE delivered_at IS NULL`, which one instance wins.
- The claimed rows come back to the tick's thread between ticks, where `Bags::Deliver` takes the
  price from a copy of the bag, puts the items in the copy and swaps it in once both worked. The aurei
  and the items then travel together in the bag message, into Redis at the next tick and into MySQL
  with the saver.
- A full bag returns the row to waiting, and the player hears so once per delivery. Aurei short of the
  price marks it refused, which the player hears and the website shows. A player who has left, or is
  being handed to the next instance, has theirs returned to waiting.
- A delivery goes out once at most. A world server that crashes between the claim and the next save,
  or loses the player's lease in between, loses the delivery without taking the aurei, while the row
  says delivered.

```bash
docker compose exec mysql mysql -unanommo -pnanommo nanommo -e 'SELECT * FROM deliveries'
```

## Migrations

[Flyway](https://github.com/flyway/flyway), from the official Docker image, runs the SQL migrations in
`db/` as the Compose service `flyway`. The login server, game server, saver, website and tests wait
for it and don't start if it fails.

- Files are named `V<version>__<description>.sql`, with two underscores, such as
  `V2__players_health.sql`. Flyway runs the versions a database hasn't run, in order, and records each
  in `flyway_schema_history` with a checksum. A file whose name it can't parse stops it.
- Don't change a migration once it has run somewhere, because Flyway compares checksums and refuses to
  go on. A change goes in a new file with the next version.
- Keep the previous servers working, as they run until replaced. Add nullable or defaulted columns,
  and drop or rename in a later version once code has stopped using them. `ALGORITHM=INSTANT` makes
  MySQL refuse a change it can't make in the table definition alone, instead of quietly rebuilding a
  possibly large table.
- On a server with real players, back the database up before running new migrations.

```bash
docker compose run --rm flyway info      # which versions have run
docker compose run --rm flyway migrate   # run the new ones
```

A MySQL volume from before the migrations has tables without history, and Flyway leaves it alone.
`docker compose down -v` starts from an empty one, losing the accounts, while Flyway's `baseline`
records version 1 without running it on a database you want to keep.

Flyway 13.10 warns that it is verified with MySQL up to 9.4, while we run 9.7. The migrations are plain
SQL, and CI runs them on a fresh database on each push. The URL turns TLS on, since
`caching_sha2_password`, MySQL's default authentication, takes a password over an encrypted connection
or with MySQL's RSA key, and it trusts MySQL's self-made certificate, which is fine on Compose's
network.
