# 71. MySQL and the logins run on a thread beside the tick

## Status

Accepted

## Context

A world runs on one thread ([0008](0008-one-thread-for-the-world.md)), and until 0.118.64 that thread also
waited for MySQL. A login read the player and the guild in four statements, a guild action was a
transaction, and the wars were read again at five-second intervals. The rosters, the reports, the bans and the
whispers to players who are offline went to MySQL as well.

MySQL usually answers in a fraction of a millisecond. With the replies 100 ms late, one login held a
world for 414 to 417 ms, which is eight ticks for all of the players there. With replies 2 ms late, the longest
gap while 100 players logged in at once was between 39 and 43 ms, against a tick of 50. The timeouts of
[the reliability work](../reliability.md) put a bound of 3 s on a statement, which a world can't afford
either.

## Decision

- **One thread runs the calls to MySQL and the logins.** `StorageThread` (`server/storage/storage_thread.h`)
  takes a function for the query and another for the answer, runs the first on that thread and posts the
  second to the `io_context`. It has a connection to MySQL and one to Redis that it alone uses, since
  neither client library shares a connection between threads.
- **Jobs run in the order they were asked for.** A player who founds a guild and logs out and in again
  finds the guild, because the login waits behind the change.
- **A login is three steps.** The thread redeems the token, the world checks that the player isn't in or
  on their way in, and the thread takes the lease and loads the player and their guild
  (`Server::HandleHello`, `Admit`, `Join`). The session reads no further messages until the player is in
  (`Session::Pause`), which keeps what a client sends early for the player it belongs to.
- **An answer looks the player up again.** They may have left while MySQL worked. A guild change then
  stands in MySQL and reaches the members who are here, and the lease of a login whose client is gone is
  released.
- **The tick keeps the calls to Redis.** The saves, the leases, the events and the chat log stay on the
  world's thread, with a timeout of 250 ms. `PlayerCache` (`server/storage/players.h`) is the part of
  `Players` the tick uses, and it has no connection to MySQL.

## Alternatives considered

- Redis on the thread as well. A trade is confirmed once both bags are saved
  ([0028](0028-a-trade-is-checked-against-the-bags-and-saved-as-one.md)), and what a player drops can be
  taken by others once the bag without it is saved. Each of those would become a state between two ticks,
  in the code that keeps items from being copied, to win a round trip of about 0.06 ms.
- Several threads. Two changes by one player could then run in either order, and the logins of a handover
  would finish sooner. A queue per player would keep the order, and can come if logins ever wait long.
- An asynchronous client for MySQL on the world's thread. Asio has one in Boost.MySQL, which would replace
  the client library, the prepared statements and the transactions built on them.

## Consequences

- With MySQL's replies 100 ms late, the longest gap during a login is 6 to 9 ms. With 2 ms and 100 logins
  at once it was 13 to 32 ms over five runs, and the logins were done in 1.3 s instead of 1.5.
- A slow MySQL makes a login or a guild action slow for the player who asked, and
  `nanommo_storage_duration_seconds` has the time, with the wait in the queue.
- The answer to a guild action can come a tick later than before, and the code around it is split in two
  functions.
- An instance that stops between taking a lease and letting the player in leaves the lease to run out,
  which takes ten seconds.
- This changes what [0021](0021-guilds-in-mysql-transactions.md) and
  [0041](0041-guilds-at-war-hurt-each-other-anywhere.md) say about the tick waiting for MySQL. The rest of
  both holds.
