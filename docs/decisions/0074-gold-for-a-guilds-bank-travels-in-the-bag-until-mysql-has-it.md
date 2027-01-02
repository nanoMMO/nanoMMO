# 74. Gold for a guild's bank travels in the bag until MySQL has it

## Status

Accepted

## Context

A guild gets a bank for gold ([#331](https://github.com/nanoMMO/nanoMMO/issues/331)). The gold of a player is in
their bag ([0027](0027-gold-in-the-bag.md)), which a world server holds in memory, saves into Redis after a tick
([0013](0013-save-players-through-redis.md)) and a saver writes into MySQL about five seconds later. A guild is
a row in MySQL that several servers change in transactions ([0021](0021-guilds-in-mysql-transactions.md)).

No transaction covers both. A server that takes gold from a bag and then adds it to the guild loses the gold when
it stops in between, and one that does it the other way round doubles it. The shop on the website has the same
problem, and accepts that a crash at the wrong moment loses a delivery
([Deliveries from the shop](../saving.md#deliveries-from-the-shop)). For the gold that a whole guild has put
together, that isn't good enough.

## Decision

- **Each move of gold has a random id of 64 bits**, and is a row in `guild_gold` (V25), which is the log of the
  bank as well.
- **The bag carries the moves that MySQL may not have**, in `Inventory.bank_moves`. The bag is saved as one
  message, which means that Redis has the gold and the move, or neither.
- **The saver finishes a move in the transaction that writes the bag.** It adds a deposit to the guild once per id,
  with an `INSERT IGNORE`, and marks a payout as settled.
- **A withdrawal is a transaction on the guild**, which takes the gold and adds a payout that isn't settled. The
  world server hands over the payouts that wait, unless the bag has a move with that id.
- **Gold that can't arrive goes back.** A deposit for a guild that has ended, or whose bank is full, becomes a
  payout to the player who made it.

## Alternatives considered

- A Redis stream for the deposits, as trades and war kills have. It works for gold on the way to MySQL. For a
  payout, a server that loads a player would have to look through the stream for what they were given and then
  into MySQL, in that order. With the moves in the bag, the bag alone answers that, and the lease
  that protects the bag protects them too ([0031](0031-a-character-is-leased-to-one-instance-at-a-time.md)).
- Claiming a payout in MySQL before the gold goes into the bag, as deliveries do. A crash between the two loses the
  gold.
- The gold of the guild in Redis, beside the bags, where one script could move it. Guilds are in MySQL because
  several instances change them, and the bank would need a lease or a second truth.
- Saving the bag straight into MySQL with the guild. Redis would then have an older bag than MySQL, and a player is
  loaded from Redis first.

## Consequences

- The sum of the gold in the bags, the banks and the payouts on their way is the same after each transaction in
  MySQL, which a query can check.
- A deposit takes up to about five seconds to reach the bank, and the page says that it is on the way.
- The world servers read the payouts that wait at ten-second intervals, and once a second while a player has a
  move to settle, on the storage thread ([0071](0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md)).
- Redis writes to disk once a second. When Redis crashes, a bag can go back by a second, as before, and
  the moves in it go back with it.
- A tax on the gold of members can use the same moves, with the ids and the saver as they are.
